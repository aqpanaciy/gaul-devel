# GAUL 0.1851 generator pilot

## Protocol fixed before the first run

Compare the built-in generator with explicitly seeded MT19937 through the
installed GAUL library. Use 30 paired seeds, in order, for each experiment:

```
0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29
```

Adjacent seeds exercise initialization. They are not assumed independent.
Reset before each experiment. All runs are sequential.

### Stream diagnostics

For each seed take 65,536 consecutive 32-bit words. Report Pearson chi-square
against 256 equally likely bins separately for the low and high byte,
lag-one Pearson correlation on whole words, fraction of odd words, and
the number of distinct first-256-bit sequences across seeds (one low bit
per word). Test the fraction of low bits equal to the XOR of the bits
25 and 56 words earlier, starting at word 57. These lags come from the
built-in generator's additive recurrence and are a targeted diagnostic.

Flag a seed for investigation if either chi-square is outside [160, 370],
absolute correlation exceeds 0.02, or either bit fraction falls outside
[0.49, 0.51]. Flag repeated low-bit sequences across seeds separately.
These are screening thresholds, not calibrated significance tests.

### Paired search experiments

Use the same small (1+1) search implementation for both generators. The
only difference is the source of raw words. Use the bounded and 53-bit
uniform mappings in [the MT contract](mt19937.md) for both streams.
Keep a candidate only if it improves the objective. Always evaluate
the initial solution and 255 proposals, even if the optimum is reached.

- OneMax: initialize 64 independent draws with bound 2, flip one bit
  selected with bound 64 per proposal. Maximize the bit count. Success
  means all 64 bits are set. This deliberately exercises low bits.
- Sphere: initialize eight coordinates uniformly in [-1, 1). Select one
  coordinate with bound 8 and resample it on each proposal. Minimize
  the sum of squares. Success means a final sum at most 0.01.

Record each final objective, success count, median and range. Time 31
replays after one warm-up per seed and task, including reseeding and
excluding allocation and file I/O. Report median microseconds per run.
Replays do not increase the sample size. Alternate generator order by
seed. Timing and success counts are descriptive. No speed or superiority
claim follows from this pilot. It does not replace a general PRNG test suite.

### CI decisions

Fail on missing results, invalid values, wrong evaluation budgets,
failed calls, nonrepeatable objectives, or snapshot incompatibility.
Keep diagnostic flags visible in reports without rejecting the historical
stream or changing its output. Retain all existing reference comparisons.

## Results on 2026-12-16

The Release runs on MSVC Win32, MSVC x64 and Ubuntu 26.04 GCC in WSL
matched in every CSV field except elapsed time. Each platform sampled
1,966,080 raw words per generator. Treat the three runs as portability
checks of the same experiment. The sample size is still 30 seeds.

| Stream metric across seeds | Built-in GAUL | MT19937 |
| --- | ---: | ---: |
| Low byte chi-square, min to max | 220.44 to 285.19 | 200.71 to 291.16 |
| High byte chi-square, min to max | 203.48 to 294.45 | 196.89 to 311.70 |
| Maximum absolute lag-one correlation | 0.01053 | 0.01294 |
| Odd fraction, median | 0.50048 | 0.49989 |
| XOR match fraction, median | 1.00000 | 0.49946 |
| Distinct low-bit prefixes | 2/30 | 30/30 |

The built-in stream triggered the XOR flag for every seed and produced
one low-bit prefix for even seeds and another for odd seeds. The other
screening criteria passed for both generators. In [random_util.c](../util/random_util.c),
initialization uses 3x + 257, so the parity of the initial array alternates.
The 57-word ring writes position 56 first and reads positions 0 and 31.
Once both inputs come from earlier outputs, addition modulo 2 gives the
exact XOR relation at lags 56 and 25. In particular, random_int(2)
exposes this bit directly. The original OneMax seeds via random_boolean(),
which tests the upper half of the range. The pilot deliberately samples
the low bit and uses its own small search loop.

| Task | GAUL median [min, max] | MT19937 median [min, max] | Successes GAUL / MT | Paired wins GAUL / ties / MT |
| --- | --- | --- | --- | --- |
| OneMax, higher is better | 64 [62, 64] | 64 [61, 64] | 18 / 16 | 10 / 12 / 8 |
| Sphere, lower is better | 0.011885 [0.002208, 0.057380] | 0.012058 [0.002934, 0.058697] | 12 / 10 | 16 / 0 / 14 |

| Median microseconds per search | GAUL OneMax | MT OneMax | GAUL Sphere | MT Sphere |
| --- | ---: | ---: | ---: | ---: |
| Win32 | 7.7 | 17.2 | 19.8 | 36.1 |
| Windows x64 | 6.4 | 12.0 | 15.5 | 23.45 |
| Ubuntu GCC | 9.2 | 10.5 | 17.05 | 15.2 |

These are whole-search times for one local machine, including the cost
of initializing 624 MT words. The pilot gives no clear advantage in
optimization success. Preserve the existing default for reproducibility.
Prefer explicit MT19937 for new experiments sensitive to low-bit patterns.

## Reproduce and inspect CI

Use the [installed client](../tests/consumer/prng_pilot.cpp) from a
fresh Release verification. On Windows replace the first command with
`ci\windows.cmd x64 Release` or `ci\windows.cmd x86 Release` and label
the output directory accordingly.

```sh
CC=gcc CXX=g++ python3 ci/verify.py Release
python3 ci/prng.py collect build/ci build/streams-gcc
python3 ci/prng.py exchange build gcc
```

For the last command place the three directories streams-x86, streams-x64
and streams-gcc under build. Run exchange once per platform using its own
reader. Use only bundles from the same trusted build. Each includes the
native reader and library, streams.bin, pilot.csv and summary.md.
The [CI workflow](../.github/workflows/ci.yml) runs all six directed
transfers. The file contains five consecutive 2512-byte records. Each
reader validates the header, CRC and byte identity, re-exports each
snapshot and compares the next 1000 words with the standard engine.
