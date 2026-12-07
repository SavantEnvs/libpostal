#!/usr/bin/env bash
#
# mayhem/build.sh — build this repo's fuzz harness(es). EDIT per repo.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

OUT="$SRC/mayhem/out"
DATADIR="$OUT/data"
HARN="$SRC/mayhem/harnesses"
MK=(make -f "$SRC/mayhem/Makefile" -j"$MAYHEM_JOBS" DATADIR="$DATADIR")

# 0) Base data. libpostal's runtime data (transliteration tables, numex rules, address dictionary) is
#    generated offline from C tables in the repo by upstream's own builders (src/Makefile.am
#    build_trans_table / build_numex_table / build_address_dictionary) — no download, so the
#    air-gapped re-run regenerates it from the (possibly patched) source.
"${MK[@]}" OBJDIR="$OUT/tools" OPT=-O2 CFLAGS_EXTRA= CC="$CC" builders
mkdir -p "$DATADIR/transliteration" "$DATADIR/numex" "$DATADIR/address_expansions"
"$OUT/tools/build_trans_table" "$DATADIR/transliteration/transliteration.dat.tmp"
mv -f "$DATADIR/transliteration/transliteration.dat.tmp" "$DATADIR/transliteration/transliteration.dat"
"$OUT/tools/build_numex_table" "$DATADIR/numex/numex.dat.tmp"
mv -f "$DATADIR/numex/numex.dat.tmp" "$DATADIR/numex/numex.dat"
"$OUT/tools/build_address_dictionary" "$DATADIR/address_expansions/address_dictionary.dat.tmp"
mv -f "$DATADIR/address_expansions/address_dictionary.dat.tmp" "$DATADIR/address_expansions/address_dictionary.dat"

# The language-classifier model (upstream release v1.0.0) is baked into the image by mayhem/Dockerfile
# under /opt/toolchains/deps; link it into the data dir so the expansion test suite finds it too.
LC_DIR=/opt/toolchains/deps/libpostal-language-classifier-1.0.0
[ -f "$LC_DIR/language_classifier/language_classifier.dat" ] || { echo "missing $LC_DIR" >&2; exit 1; }
ln -sfn "$LC_DIR/language_classifier" "$DATADIR/language_classifier"

# 1) The library itself, instrumented (ASan+UBSan + libFuzzer coverage + DWARF 3).
FUZZ_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
"${MK[@]}" OBJDIR="$OUT/fuzz" OPT=-O1 CFLAGS_EXTRA="$FUZZ_CFLAGS" CC="$CC" lib
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"

# 2) Each harness twice: libFuzzer binary + run-once standalone reproducer.
for h in fuzz_expand fuzz_normalize fuzz_near_dupe fuzz_dedupe fuzz_dedupe_fuzzy fuzz_classify; do
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -I"$SRC" -DFUZZ_DATADIR="\"$DATADIR\"" -DFUZZ_CLASSIFIER_DATADIR="\"$LC_DIR\"" -c "$HARN/$h.c" -o "$OUT/$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/$h.o" "$OUT/lsan_off.o" \
    "$OUT/fuzz/libpostal_all.a" -lm -o "/mayhem/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/standalone_main.o" "$OUT/$h.o" "$OUT/lsan_off.o" \
    "$OUT/fuzz/libpostal_all.a" -lm -o "/mayhem/$h-standalone"
done

# 3) Upstream's test suites that need only the base data (test/*.c; the expansion and parser suites
#    need the downloaded language-classifier / parser models), with normal flags.
"${MK[@]}" OBJDIR="$OUT/test" OPT=-O2 CFLAGS_EXTRA="$COVERAGE_FLAGS" CC="$CC" lib
TESTOBJ="$OUT/test/tests"; mkdir -p "$TESTOBJ"
for t in test_expand test_transliterate test_numex test_trie test_string_utils test_crf_context; do
  $CC -std=gnu99 -O2 -w $COVERAGE_FLAGS -I"$SRC" -DHAVE_STRNDUP -DHAVE_DIRENT_H \
    -DLIBPOSTAL_DATA_DIR="\"$DATADIR\"" -c "$SRC/test/$t.c" -o "$TESTOBJ/$t.o"
done
$CC -std=gnu99 -O2 -w $COVERAGE_FLAGS -I"$SRC/test" -c "$SRC/mayhem/test_main.c" -o "$TESTOBJ/test_main.o"
$CC $COVERAGE_FLAGS "$TESTOBJ"/*.o "$OUT/test/libpostal_all.a" -lm -o "$OUT/test_libpostal"
echo "build.sh: done"
