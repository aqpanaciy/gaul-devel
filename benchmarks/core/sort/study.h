/* Adapted from GAUL-merge-study at e6358f3. */
#ifndef STUDY_H
#define STUDY_H
#include <gaul.h>
GAUL_BEGIN_DECLS
enum study_mode {
  INTEGRATED,
  REVERSE_OPT,
  INSERT_OPT,
  COUNT_OPT,
  REUSE,
  ALL_OPT,
  BLOCK4,
  BLOCK8,
  BLOCK16,
  BLOCK32,
  BLOCK64
};
typedef struct {
  size_t peak;
  unsigned int sorts, fallbacks, allocations, reversals, counted, hashed;
} study_stats;
GAULFUNC void study_reset(enum study_mode mode);
GAULFUNC void study_stats_read(study_stats *out);
GAULFUNC void study_finish(void);
GAULFUNC void study_fail(void);
typedef void (*sort_hook)(population *, int);
GAULFUNC void study_hook(sort_hook hook);
GAUL_END_DECLS
#endif
