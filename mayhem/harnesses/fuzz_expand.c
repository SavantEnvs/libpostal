/* libFuzzer harness: libpostal_expand_address / libpostal_expand_address_root over a fuzzed address
 * string with fuzzed normalize options and explicit languages. */
#include "fuzz_common.h"

/* Expansions are combinatorial in the number of ambiguous tokens; bound the input so one exec
 * stays in the millisecond range (libFuzzer -max_len equivalent). */
#define MAX_INPUT 256

int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc; (void)argv;
    fuzz_setup_once();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 5 || size > MAX_INPUT) return -1;
    fuzz_input_t in = {data, size};

    libpostal_normalize_options_t opts = libpostal_get_default_options();
    uint8_t flags1 = fuzz_u8(&in), flags2 = fuzz_u8(&in), flags3 = fuzz_u8(&in);
    opts.latin_ascii = flags1 & 1;
    opts.transliterate = flags1 & 2;
    opts.strip_accents = flags1 & 4;
    opts.decompose = flags1 & 8;
    opts.lowercase = flags1 & 16;
    opts.trim_string = flags1 & 32;
    opts.drop_parentheticals = flags1 & 64;
    opts.replace_numeric_hyphens = flags1 & 128;
    opts.delete_numeric_hyphens = flags2 & 1;
    opts.split_alpha_from_numeric = flags2 & 2;
    opts.replace_word_hyphens = flags2 & 4;
    opts.delete_word_hyphens = flags2 & 8;
    opts.delete_final_periods = flags2 & 16;
    opts.delete_acronym_periods = flags2 & 32;
    opts.drop_english_possessives = flags2 & 64;
    opts.delete_apostrophes = flags2 & 128;
    opts.expand_numex = flags3 & 1;
    opts.roman_numerals = flags3 & 2;
    bool root = flags3 & 4;
    if (flags3 & 8) opts.address_components = (uint16_t)((fuzz_u8(&in) << 8) | fuzz_u8(&in));

    char *langs[4];
    opts.num_languages = fuzz_pick_languages(&in, langs);
    opts.languages = langs;

    char *input = fuzz_rest_utf8(&in); /* UTF-8 precondition, see fuzz_common.h */
    if (input == NULL) return -1;
    size_t n = 0;
    char **expansions = root ? libpostal_expand_address_root(input, opts, &n)
                             : libpostal_expand_address(input, opts, &n);
    if (expansions != NULL) libpostal_expansion_array_destroy(expansions, n);
    free(input);
    return 0;
}
