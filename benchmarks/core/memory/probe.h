#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint64_t id_calls, id_slots, rank_calls, rank_slots, free_calls, free_slots;
    uint64_t copies, sentinels, growths, allocs, reallocs, frees, requested, peak, live;
    int fail;
} stats;

#ifndef COUNTS
extern stats meter;
void *tracked_malloc(size_t);
void *tracked_calloc(size_t, size_t);
void *tracked_realloc(void *, size_t);
void tracked_free(void *);
#define malloc tracked_malloc
#define calloc tracked_calloc
#define realloc tracked_realloc
#define free tracked_free
#endif
