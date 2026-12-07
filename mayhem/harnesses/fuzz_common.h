/* Shared helpers for the libpostal libFuzzer harnesses (mayhem layer, not upstream code). */
#ifndef LIBPOSTAL_FUZZ_COMMON_H
#define LIBPOSTAL_FUZZ_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "src/libpostal.h"
#include "src/utf8proc/utf8proc.h"

#ifndef FUZZ_DATADIR
#error "FUZZ_DATADIR must point at the generated libpostal base data"
#endif

/* Languages that have address-dictionary / numex data in the generated base data. The classifier
 * model is not loaded, so every call passes languages explicitly (num_languages == 0 would make
 * libpostal call the absent classifier on every input). */
static char *fuzz_languages[] = {"en", "fr", "de", "es", "it", "pt", "nl", "ru", "ja", "zh", "ar", "el", "he", "pl", "tr", "sv"};
#define FUZZ_NUM_LANGUAGES (sizeof(fuzz_languages) / sizeof(fuzz_languages[0]))

typedef struct {
    const uint8_t *data;
    size_t size;
} fuzz_input_t;

static inline uint8_t fuzz_u8(fuzz_input_t *in) {
    if (in->size == 0) return 0;
    uint8_t b = in->data[0];
    in->data++;
    in->size--;
    return b;
}

static inline uint64_t fuzz_u64(fuzz_input_t *in) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v = (v << 8) | fuzz_u8(in);
    return v;
}

/* Remaining bytes as a fresh NUL-terminated heap string (the API takes char *). */
static inline char *fuzz_rest_string(fuzz_input_t *in) {
    char *s = malloc(in->size + 1);
    if (s == NULL) abort();
    memcpy(s, in->data, in->size);
    s[in->size] = '\0';
    in->data += in->size;
    in->size = 0;
    return s;
}

/* Precondition from libpostal's own contract: its strings are UTF-8 (README.md: the tokenizer
 * "implements the TR-29 spec for UTF8 word segmentation", normalization is "UTF8 normalization";
 * every binding encodes to UTF-8 before calling the C API). Raw invalid UTF-8 makes two upstream
 * loops spin forever (normalize_string_languages: get_string_script returns len 0 on an invalid
 * lead byte, src/normalize.c:217; tokenize_add_tokens -> scan_token, src/scanner.re:238), so every
 * such input burns the whole per-exec timeout, and transliterate() returns NULL on it, which the
 * STEP_TRANSFORM branch passes to strlen() (src/transliterate.c:1040). Harnesses that call this reject
 * those inputs with -1; fuzz_dedupe_fuzzy (plain token comparison) stays unfiltered so the raw-bytes
 * behaviour is still fuzzed.
 * Invalid code points produced *inside* libpostal (e.g. from HTML escapes like "&#xD800;", the
 * 95e97c0585 class) remain reachable: this only checks the caller-supplied bytes. */
static inline bool fuzz_is_utf8(const char *s) {
    const utf8proc_uint8_t *p = (const utf8proc_uint8_t *)s;
    utf8proc_ssize_t len = (utf8proc_ssize_t)strlen(s);
    while (len > 0) {
        utf8proc_int32_t cp;
        utf8proc_ssize_t n = utf8proc_iterate(p, len, &cp);
        if (n <= 0) return false;
        p += n;
        len -= n;
    }
    return true;
}

/* fuzz_rest_string, or NULL (caller returns -1) when the bytes are not valid UTF-8. */
static inline char *fuzz_rest_utf8(fuzz_input_t *in) {
    char *s = fuzz_rest_string(in);
    if (!fuzz_is_utf8(s)) {
        free(s);
        return NULL;
    }
    return s;
}

/* Pick 1..4 languages; writes into out (capacity 4), returns the count. */
static inline size_t fuzz_pick_languages(fuzz_input_t *in, char **out) {
    uint8_t b = fuzz_u8(in);
    size_t n = 1 + (b & 0x3);
    for (size_t i = 0; i < n; i++) out[i] = fuzz_languages[fuzz_u8(in) % FUZZ_NUM_LANGUAGES];
    return n;
}

/* Split s in place on the separator byte '|' into at most max parts. */
static inline size_t fuzz_split(char *s, char **parts, size_t max) {
    size_t n = 0;
    char *p = s;
    while (n < max) {
        parts[n++] = p;
        char *sep = strchr(p, '|');
        if (sep == NULL) break;
        *sep = '\0';
        p = sep + 1;
    }
    return n;
}

static inline void fuzz_setup_once(void) {
    if (!libpostal_setup_datadir(FUZZ_DATADIR)) {
        fprintf(stderr, "libpostal_setup_datadir(%s) failed\n", FUZZ_DATADIR);
        abort();
    }
}

#endif
