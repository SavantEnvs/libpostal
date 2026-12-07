/* libFuzzer harness: libpostal_near_dupe_hashes_languages over fuzzed labelled address components,
 * plus libpostal_near_dupe_name_hashes on the first value. Values are separated by '|'. */
#include "fuzz_common.h"

#define MAX_INPUT 512
#define MAX_COMPONENTS 8

static char *labels_pool[] = {"house", "road", "house_number", "unit", "level", "po_box", "city", "suburb",
                              "city_district", "state_district", "island", "state", "country_region",
                              "postcode", "country", "name", "street", "near"};
#define NUM_LABELS (sizeof(labels_pool) / sizeof(labels_pool[0]))

int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc; (void)argv;
    fuzz_setup_once();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 4 + MAX_COMPONENTS || size > MAX_INPUT) return -1;
    fuzz_input_t in = {data, size};

    libpostal_near_dupe_hash_options_t opts = libpostal_get_near_dupe_hash_default_options();
    uint8_t f1 = fuzz_u8(&in), f2 = fuzz_u8(&in);
    opts.with_name = f1 & 1;
    opts.with_address = f1 & 2;
    opts.with_unit = f1 & 4;
    opts.with_city_or_equivalent = f1 & 8;
    opts.with_small_containing_boundaries = f1 & 16;
    opts.with_postal_code = f1 & 32;
    opts.with_latlon = f1 & 64;
    opts.name_and_address_keys = f2 & 1;
    opts.name_only_keys = f2 & 2;
    opts.address_only_keys = f2 & 4;
    if (opts.with_latlon) {
        opts.latitude = ((double)fuzz_u8(&in) - 128.0) * (90.0 / 128.0);
        opts.longitude = ((double)fuzz_u8(&in) - 128.0) * (180.0 / 128.0);
        opts.geohash_precision = fuzz_u8(&in) % 13;
    }
    char *labels[MAX_COMPONENTS];
    for (size_t i = 0; i < MAX_COMPONENTS; i++) labels[i] = labels_pool[fuzz_u8(&in) % NUM_LABELS];

    char *langs[4];
    size_t num_langs = fuzz_pick_languages(&in, langs);
    char *input = fuzz_rest_utf8(&in); /* UTF-8 precondition, see fuzz_common.h */
    if (input == NULL) return -1;
    char *values[MAX_COMPONENTS];
    size_t num_components = fuzz_split(input, values, MAX_COMPONENTS);

    size_t n = 0;
    char **hashes = libpostal_near_dupe_hashes_languages(num_components, labels, values, opts, num_langs, langs, &n);
    if (hashes != NULL) libpostal_expansion_array_destroy(hashes, n);

    libpostal_normalize_options_t nopts = libpostal_get_default_options();
    nopts.num_languages = num_langs;
    nopts.languages = langs;
    n = 0;
    hashes = libpostal_near_dupe_name_hashes(values[0], nopts, &n);
    if (hashes != NULL) libpostal_expansion_array_destroy(hashes, n);

    free(input);
    return 0;
}
