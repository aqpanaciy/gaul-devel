/* Private controls for the isolated comparison build. */
#ifndef SORT_STUDY_H
#define SORT_STUDY_H
#include <gaul.h>

GAUL_BEGIN_DECLS
enum study_mode {
  SHUFFLE, GUARDED, MERGE, TIM, /* timed modes in CSV order */
  FORCE_FULL, FAIL_ALLOC, FAIL_MERGE, FAIL_TIM, AUTO_MODE
};
typedef struct {
  size_t peak;
  unsigned int sorts, fallbacks, allocations;
} study_stats;
GAULFUNC void study_reset(enum study_mode mode);
GAULFUNC void study_stats_read(study_stats *out);
GAUL_END_DECLS
#endif
