/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Private recurrence shared by the locked global generator and PSO. */
#ifndef GAUL_RANDOM_STREAM_H
#define GAUL_RANDOM_STREAM_H
#include "gaul/random_util.h"

/*
 * PRNG constants.  Don't mess with these values willie-nillie.
 */
#define RANDOM_MM_ALPHA	55
#define RANDOM_MM_BETA	24
#define RANDOM_LC_ALPHA	3
#define RANDOM_LC_BETA	257
#define RANDOM_LC_GAMMA	RANDOM_RAND_MAX

static void gaul_stream_seed(random_state *state, unsigned int seed)
{
  int i;
  state->v[0] = seed & RANDOM_RAND_MAX;
  for (i = 1; i < RANDOM_NUM_STATE_VALS; ++i)
    state->v[i] = (RANDOM_LC_ALPHA * state->v[i-1] + RANDOM_LC_BETA) & RANDOM_RAND_MAX;
  state->j = 0;
  state->k = RANDOM_MM_ALPHA - RANDOM_MM_BETA;
  state->x = RANDOM_MM_ALPHA;
}

static unsigned int gaul_stream_next(random_state *state)
{
  unsigned int val = (state->v[state->j] + state->v[state->k]) & RANDOM_RAND_MAX;
  state->x = (state->x + 1) % RANDOM_NUM_STATE_VALS;
  state->j = (state->j + 1) % RANDOM_NUM_STATE_VALS;
  state->k = (state->k + 1) % RANDOM_NUM_STATE_VALS;
  state->v[state->x] = val;
  return val;
}
#endif
