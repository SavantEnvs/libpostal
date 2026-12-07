/* libFuzzer harness: libpostal_is_name_duplicate_fuzzy / libpostal_is_street_duplicate_fuzzy over two
 * fuzzed token lists. Lists are separated by '|', tokens by ' ' inside a list. */
#include "fuzz_common.h"

#define MAX_INPUT 512
#define MAX_TOKENS 8

static size_t split_tokens(char *s, char **toks) {
    size_t n = 0;
    char *save = NULL;
    for (char *t = strtok_r(s, " ", &save); t != NULL && n < MAX_TOKENS; t = strtok_r(NULL, " ", &save)) toks[n++] = t;
    return n;
}

/* Scores in (0, 1], normalized to sum 1 like upstream's TF-IDF weights. */
static void make_scores(fuzz_input_t *in, double *scores, size_t n) {
    double sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        scores[i] = (fuzz_u8(in) + 1) / 256.0;
        sum += scores[i];
    }
    for (size_t i = 0; i < n; i++) scores[i] /= sum;
}

int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc; (void)argv;
    fuzz_setup_once();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 4 + 2 * MAX_TOKENS || size > MAX_INPUT) return -1;
    fuzz_input_t in = {data, size};

    uint8_t ctl = fuzz_u8(&in);
    uint8_t t1 = fuzz_u8(&in), t2 = fuzz_u8(&in);
    uint8_t s1[MAX_TOKENS], s2[MAX_TOKENS];
    for (size_t i = 0; i < MAX_TOKENS; i++) s1[i] = fuzz_u8(&in);
    for (size_t i = 0; i < MAX_TOKENS; i++) s2[i] = fuzz_u8(&in);
    char *langs[4];
    size_t num_langs = fuzz_pick_languages(&in, langs);
    libpostal_fuzzy_duplicate_options_t opts = libpostal_get_default_fuzzy_duplicate_options_with_languages(num_langs, langs);
    opts.needs_review_threshold = t1 / 255.0;
    opts.likely_dupe_threshold = t2 / 255.0;

    char *input = fuzz_rest_string(&in);
    char *lists[2] = {input, ""};
    fuzz_split(input, lists, 2);
    char *tok1[MAX_TOKENS], *tok2[MAX_TOKENS];
    size_t n1 = split_tokens(lists[0], tok1);
    size_t n2 = split_tokens(lists[1], tok2);
    if (n1 == 0 || n2 == 0) { free(input); return 0; }

    double sc1[MAX_TOKENS], sc2[MAX_TOKENS];
    fuzz_input_t sin1 = {s1, MAX_TOKENS}, sin2 = {s2, MAX_TOKENS};
    make_scores(&sin1, sc1, n1);
    make_scores(&sin2, sc2, n2);

    if (ctl & 1)
        libpostal_is_street_duplicate_fuzzy(n1, tok1, sc1, n2, tok2, sc2, opts);
    else
        libpostal_is_name_duplicate_fuzzy(n1, tok1, sc1, n2, tok2, sc2, opts);
    free(input);
    return 0;
}
