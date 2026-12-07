/* libFuzzer harness: the exact-match libpostal_is_*_duplicate family and
 * libpostal_is_toponym_duplicate. The two values are separated by '|'. */
#include "fuzz_common.h"

#define MAX_INPUT 512

static char *toponym_labels[] = {"suburb", "city_district", "city", "island", "state_district", "state",
                                 "country_region", "country", "world_region"};
#define NUM_TOPONYM_LABELS (sizeof(toponym_labels) / sizeof(toponym_labels[0]))

int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc; (void)argv;
    fuzz_setup_once();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 6 || size > MAX_INPUT) return -1;
    fuzz_input_t in = {data, size};

    uint8_t which = fuzz_u8(&in);
    char *lab[4];
    for (size_t i = 0; i < 4; i++) lab[i] = toponym_labels[fuzz_u8(&in) % NUM_TOPONYM_LABELS];
    char *langs[4];
    size_t num_langs = fuzz_pick_languages(&in, langs);
    libpostal_duplicate_options_t opts = libpostal_get_duplicate_options_with_languages(num_langs, langs);

    char *input = fuzz_rest_utf8(&in); /* UTF-8 precondition, see fuzz_common.h */
    if (input == NULL) return -1;
    char *parts[4] = {"", "", "", ""};
    size_t np = fuzz_split(input, parts, 4);
    char *v1 = parts[0];
    char *v2 = np > 1 ? parts[1] : parts[0];

    switch (which % 8) {
    case 0: libpostal_is_name_duplicate(v1, v2, opts); break;
    case 1: libpostal_is_street_duplicate(v1, v2, opts); break;
    case 2: libpostal_is_house_number_duplicate(v1, v2, opts); break;
    case 3: libpostal_is_po_box_duplicate(v1, v2, opts); break;
    case 4: libpostal_is_unit_duplicate(v1, v2, opts); break;
    case 5: libpostal_is_floor_duplicate(v1, v2, opts); break;
    case 6: libpostal_is_postal_code_duplicate(v1, v2, opts); break;
    case 7: {
        /* components 1: parts[0..1], components 2: parts[2..3] */
        size_t n1 = np >= 2 ? 2 : 1;
        size_t n2 = np >= 4 ? 2 : 1;
        char *vals1[2] = {parts[0], parts[1]};
        char *vals2[2] = {np > 2 ? parts[2] : parts[0], parts[3]};
        libpostal_is_toponym_duplicate(n1, lab, vals1, n2, lab + 2, vals2, opts);
        break;
    }
    }
    free(input);
    return 0;
}
