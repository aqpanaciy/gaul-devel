/* SPDX-License-Identifier: GPL-2.0-or-later */
/* MT19937 (Matsumoto and Nishimura), single-word initialization from 2002.
 * See docs/mt19937.md for the stream definition and reference vectors. */
#include "gaul/mt19937.h"
#include <stdlib.h>
#include <string.h>

enum { MT_WORDS = 624, MT_OFFSET = 397 };

struct ga_mt19937 {
  uint32_t words[MT_WORDS];
  unsigned int index;
};

GAULFUNC int ga_mt19937_seed(ga_mt19937 *rng, uint32_t seed)
{
  unsigned int i;
  if (!rng) return 0;
  rng->words[0] = seed;
  for (i = 1; i < MT_WORDS; ++i) {
    uint32_t prev = rng->words[i - 1];
    rng->words[i] = 1812433253u * (prev ^ (prev >> 30)) + i;
  }
  rng->index = MT_WORDS;
  return 1;
}

GAULFUNC ga_mt19937 *ga_mt19937_create(uint32_t seed)
{
  ga_mt19937 *rng = malloc(sizeof *rng);
  if (rng) ga_mt19937_seed(rng, seed);
  return rng;
}

GAULFUNC void ga_mt19937_destroy(ga_mt19937 *rng)
{
  free(rng);
}

static void twist(ga_mt19937 *rng)
{
  unsigned int i;
  uint32_t *w = rng->words;
  /* The recurrence uses already updated words when the offset wraps. */
  for (i = 0; i < MT_WORDS; ++i) {
    uint32_t pair = (w[i] & 0x80000000u) |
                    (w[(i + 1) % MT_WORDS] & 0x7fffffffu);
    w[i] = w[(i + MT_OFFSET) % MT_WORDS] ^ (pair >> 1);
    if (pair & 1u) w[i] ^= 0x9908b0dfu;
  }
  rng->index = 0;
}

static uint32_t next_word(ga_mt19937 *rng)
{
  uint32_t x;
  if (rng->index == MT_WORDS) twist(rng);
  x = rng->words[rng->index++];
  x ^= x >> 11;
  x ^= (x << 7) & 0x9d2c5680u;
  x ^= (x << 15) & 0xefc60000u;
  return x ^ (x >> 18);
}

GAULFUNC int ga_mt19937_next(ga_mt19937 *rng, uint32_t *out)
{
  if (!rng || !out) return 0;
  *out = next_word(rng);
  return 1;
}

GAULFUNC int ga_mt19937_bounded(ga_mt19937 *rng, uint32_t bound, uint32_t *out)
{
  uint32_t threshold, x;
  if (!rng || !out || !bound) return 0;
  /* Retain an exact multiple of bound possible inputs. */
  threshold = (uint32_t)((UINT64_C(1) << 32) % bound);
  do {
    x = next_word(rng);
  } while (x < threshold);
  *out = x % bound;
  return 1;
}

GAULFUNC int ga_mt19937_uniform(ga_mt19937 *rng, double *out)
{
  uint32_t hi, lo;
  if (!rng || !out) return 0;
  hi = next_word(rng) >> 5;
  lo = next_word(rng) >> 6;
  *out = (hi * 67108864.0 + lo) / 9007199254740992.0;
  return 1;
}

/* GAUR, little-endian format version 1, algorithm 1 (MT19937). */
static const unsigned char header[] = {'G', 'A', 'U', 'R', 1, 0, 1, 0};
enum {
  INDEX_OFFSET = sizeof header,
  WORDS_OFFSET = INDEX_OFFSET + 4,
  CRC_OFFSET = WORDS_OFFSET + 4 * MT_WORDS,
  SNAPSHOT_SIZE = CRC_OFFSET + 4
};

static void put32(unsigned char *dst, uint32_t word)
{
  unsigned int i;
  for (i = 0; i < 4; ++i) dst[i] = (unsigned char)(word >> (8 * i));
}

static uint32_t get32(const unsigned char *src)
{
  return (uint32_t)src[0] | ((uint32_t)src[1] << 8) |
         ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
}

static uint32_t snapshot_crc(const unsigned char *bytes)
{
  uint32_t crc = UINT32_MAX;
  unsigned int i, bit;
  for (i = 0; i < CRC_OFFSET; ++i) {
    crc ^= bytes[i];
    for (bit = 0; bit < 8; ++bit)
      crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
  }
  return ~crc;
}

GAULFUNC size_t ga_mt19937_state_size(void)
{
  return SNAPSHOT_SIZE;
}

GAULFUNC int ga_mt19937_export(const ga_mt19937 *rng, void *dst, size_t size)
{
  unsigned char *bytes = dst;
  unsigned int i;
  if (!rng || !dst || size < SNAPSHOT_SIZE) return 0;
  memcpy(bytes, header, sizeof header);
  put32(bytes + INDEX_OFFSET, rng->index);
  for (i = 0; i < MT_WORDS; ++i)
    put32(bytes + WORDS_OFFSET + 4 * i, rng->words[i]);
  put32(bytes + CRC_OFFSET, snapshot_crc(bytes));
  return 1;
}

GAULFUNC int ga_mt19937_import(ga_mt19937 *rng, const void *src, size_t size)
{
  const unsigned char *bytes = src;
  ga_mt19937 candidate;
  uint32_t nonzero = 0;
  unsigned int i;
  if (!rng || !src || size != SNAPSHOT_SIZE) return 0;
  if (memcmp(bytes, header, sizeof header) != 0 ||
      get32(bytes + CRC_OFFSET) != snapshot_crc(bytes)) return 0;
  candidate.index = get32(bytes + INDEX_OFFSET);
  if (candidate.index > MT_WORDS) return 0;
  for (i = 0; i < MT_WORDS; ++i) {
    candidate.words[i] = get32(bytes + WORDS_OFFSET + 4 * i);
    nonzero |= candidate.words[i];
  }
  if (!nonzero) return 0;
  *rng = candidate;
  return 1;
}
