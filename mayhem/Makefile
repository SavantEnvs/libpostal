# mayhem/Makefile — builds libpostal's library sources (src/Makefile.am libpostal_la_SOURCES +
# libscanner_la_SOURCES) into a static archive with the given flags, incrementally, out of tree.
# Driven by mayhem/build.sh; not an upstream file.
#   make -f mayhem/Makefile OBJDIR=... CFLAGS_EXTRA=... DATADIR=... lib
SRCROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
LIB_SRCS := strndup.c libpostal.c expand.c address_dictionary.c transliterate.c tokens.c trie.c \
  trie_search.c trie_utils.c string_utils.c file_utils.c utf8proc/utf8proc.c normalize.c numex.c \
  features.c unicode_scripts.c address_parser.c address_parser_io.c averaged_perceptron.c crf.c \
  crf_context.c sparse_matrix.c averaged_perceptron_tagger.c graph.c graph_builder.c \
  language_classifier.c language_features.c logistic_regression.c logistic.c minibatch.c \
  float_utils.c ngrams.c place.c near_dupe.c double_metaphone.c geohash/geohash.c dedupe.c \
  string_similarity.c acronyms.c soft_tfidf.c jaccard.c klib/drand48.c
SCANNER_SRCS := scanner.c
BUILDER_COMMON := file_utils.c string_utils.c trie.c trie_search.c utf8proc/utf8proc.c

OBJDIR ?= $(SRCROOT)/mayhem/out/obj
CFLAGS_EXTRA ?=
OPT ?= -O1
DATADIR ?= $(SRCROOT)/mayhem/out/data
CPPFLAGS_ALL := -std=gnu99 -I$(SRCROOT) -I$(OBJDIR)/cfg -DLIBPOSTAL_EXPORTS -DHAVE_STRNDUP \
  -DHAVE_DIRENT_H -DHAVE_SYS_TIME_H -DLIBPOSTAL_DATA_DIR='"$(DATADIR)"' -w

LIB_OBJS := $(addprefix $(OBJDIR)/,$(LIB_SRCS:.c=.o))
SCANNER_OBJS := $(addprefix $(OBJDIR)/,$(SCANNER_SRCS:.c=.o))

.PHONY: lib builders
lib: $(OBJDIR)/libpostal_all.a

$(OBJDIR)/cfg/config.h:
	mkdir -p $(dir $@) && : > $@

$(OBJDIR)/libpostal_all.a: $(LIB_OBJS) $(SCANNER_OBJS)
	rm -f $@ && ar rcs $@ $^

# The scanner is re2c output; upstream always builds it at -O0 (src/Makefile.am).
$(SCANNER_OBJS): $(OBJDIR)/%.o: $(SRCROOT)/src/%.c $(OBJDIR)/cfg/config.h
	mkdir -p $(dir $@) && $(CC) $(CPPFLAGS_ALL) -O0 $(CFLAGS_EXTRA) -c $< -o $@

$(OBJDIR)/%.o: $(SRCROOT)/src/%.c $(OBJDIR)/cfg/config.h
	mkdir -p $(dir $@) && $(CC) $(CPPFLAGS_ALL) $(OPT) $(CFLAGS_EXTRA) $(CFLAGS_FILE) -c $< -o $@

# Vendored utf8proc sizes its output by calling itself with (buffer=NULL, bufsize=0) and doing
# `buffer + wpos` (utf8proc.c:432), which UBSan's pointer-overflow check flags on every input
# ("applying zero offset to null pointer"). Relax only that check, only on that file.
$(OBJDIR)/utf8proc/utf8proc.o: CFLAGS_FILE := -fno-sanitize=pointer-overflow

# Upstream's offline data builders (src/Makefile.am build_trans_table etc.).
builders: $(OBJDIR)/build_trans_table $(OBJDIR)/build_numex_table $(OBJDIR)/build_address_dictionary
B_COMMON_OBJS := $(addprefix $(OBJDIR)/,$(BUILDER_COMMON:.c=.o))
$(OBJDIR)/build_trans_table: $(OBJDIR)/transliteration_table_builder.o $(OBJDIR)/transliterate.o $(B_COMMON_OBJS)
	$(CC) $(CFLAGS_EXTRA) $^ -lm -o $@
$(OBJDIR)/build_numex_table: $(OBJDIR)/numex_table_builder.o $(OBJDIR)/numex.o $(OBJDIR)/tokens.o $(B_COMMON_OBJS)
	$(CC) $(CFLAGS_EXTRA) $^ -lm -o $@
$(OBJDIR)/build_address_dictionary: $(OBJDIR)/address_dictionary_builder.o $(OBJDIR)/address_dictionary.o $(B_COMMON_OBJS)
	$(CC) $(CFLAGS_EXTRA) $^ -lm -o $@

# Compiler-generated header dependencies so a re-run after an edit rebuilds what changed.
CPPFLAGS_ALL += -MMD -MP
-include $(LIB_OBJS:.o=.d) $(SCANNER_OBJS:.o=.d)
