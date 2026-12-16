/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GAUL_MT19937_H
#define GAUL_MT19937_H

#include "gaul/gaul_util.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Each handle owns one stream, independent of random_* and other handles.
 * The caller must serialize access to a shared handle. */
typedef struct ga_mt19937 ga_mt19937;

/* All seeds are valid. Creation returns NULL on allocation failure.
 * Release the handle in GAUL, including when using the Windows DLL. */
GAULFUNC ga_mt19937 *ga_mt19937_create(uint32_t seed);
GAULFUNC void ga_mt19937_destroy(ga_mt19937 *rng);

/* Return 1 on success. A NULL argument or zero bound returns 0 without
 * changing the stream or output. Reseeding restarts the stream. */
GAULFUNC int ga_mt19937_seed(ga_mt19937 *rng, uint32_t seed);
GAULFUNC int ga_mt19937_next(ga_mt19937 *rng, uint32_t *out);
/* Uniform integer in [0, bound). Even bound 1 consumes one word. */
GAULFUNC int ga_mt19937_bounded(ga_mt19937 *rng, uint32_t bound, uint32_t *out);
/* Uniform double in [0, 1) using 53 bits from two consecutive words. */
GAULFUNC int ga_mt19937_uniform(ga_mt19937 *rng, double *out);

/* Portable binary stream snapshot. Export accepts at least state_size()
 * bytes and writes exactly that many. Import requires the exact length.
 * Invalid snapshots leave the destination stream untouched. */
GAULFUNC size_t ga_mt19937_state_size(void);
GAULFUNC int ga_mt19937_export(const ga_mt19937 *rng, void *dst, size_t size);
GAULFUNC int ga_mt19937_import(ga_mt19937 *rng, const void *src, size_t size);

#ifdef __cplusplus
}
#endif
#endif
