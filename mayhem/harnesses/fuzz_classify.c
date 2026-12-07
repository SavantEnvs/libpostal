/* libFuzzer harness: libpostal_classify_language, libpostal_place_languages and
 * libpostal_expand_address with no languages given (so expansion asks the classifier), over a
 * fuzzed string. Needs the upstream v1.0.0 language-classifier model (baked into the image). */
#include "fuzz_common.h"

#ifndef FUZZ_CLASSIFIER_DATADIR
#error "FUZZ_CLASSIFIER_DATADIR must point at the dir holding language_classifier/"
#endif

#define MAX_INPUT 256

int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc; (void)argv;
    fuzz_setup_once();
    if (!libpostal_setup_language_classifier_datadir(FUZZ_CLASSIFIER_DATADIR)) {
        fprintf(stderr, "libpostal_setup_language_classifier_datadir(%s) failed\n", FUZZ_CLASSIFIER_DATADIR);
        abort();
    }
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2 || size > MAX_INPUT) return -1;
    fuzz_input_t in = {data, size};
    uint8_t ctl = fuzz_u8(&in);
    /* libpostal's UTF-8 input contract (see fuzz_common.h): raw invalid UTF-8 makes
     * transliterate() return NULL and the STEP_TRANSFORM branch strlen() it
     * (src/transliterate.c:1040) on nearly every input, before the classifier runs. */
    char *input = fuzz_rest_utf8(&in);
    if (input == NULL) return -1;

    libpostal_language_classifier_response_t *resp = libpostal_classify_language(input);
    if (resp != NULL) libpostal_language_classifier_response_destroy(resp);

    if (ctl & 1) {
        char *labels[] = {"road", "city"};
        char *values[2] = {input, input};
        size_t nl = 0;
        char **langs = libpostal_place_languages(2, labels, values, &nl);
        /* The language strings are borrowed from the loaded model (language_classifier.c
         * classify_languages); the caller owns only the array. */
        free(langs);
    }
    if (ctl & 2) {
        libpostal_normalize_options_t opts = libpostal_get_default_options();
        size_t n = 0;
        char **expansions = libpostal_expand_address(input, opts, &n);
        if (expansions != NULL) libpostal_expansion_array_destroy(expansions, n);
    }
    free(input);
    return 0;
}
