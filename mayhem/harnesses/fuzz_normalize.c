/* libFuzzer harness: libpostal_tokenize, libpostal_normalize_string_languages and
 * libpostal_normalized_tokens_languages with fuzzed option bitmasks. */
#include "fuzz_common.h"

#define MAX_INPUT 4096

int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc; (void)argv;
    fuzz_setup_once();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 18 || size > MAX_INPUT) return -1;
    fuzz_input_t in = {data, size};

    uint64_t string_options = fuzz_u64(&in);
    uint64_t token_options = fuzz_u64(&in);
    uint8_t ctl = fuzz_u8(&in);
    bool whitespace = ctl & 1;
    char *langs[4];
    size_t num_langs = fuzz_pick_languages(&in, langs);
    char *input = fuzz_rest_utf8(&in); /* UTF-8 precondition, see fuzz_common.h */
    if (input == NULL) return -1;

    size_t n = 0;
    libpostal_token_t *tokens = libpostal_tokenize(input, whitespace, &n);
    free(tokens);

    char *normalized = (ctl & 2) ? libpostal_normalize_string(input, string_options)
                                 : libpostal_normalize_string_languages(input, string_options, num_langs, langs);
    free(normalized);

    n = 0;
    libpostal_normalized_token_t *ntokens =
        libpostal_normalized_tokens_languages(input, string_options, token_options, whitespace, num_langs, langs, &n);
    if (ntokens != NULL) {
        for (size_t i = 0; i < n; i++) free(ntokens[i].str);
        free(ntokens);
    }
    free(input);
    return 0;
}
