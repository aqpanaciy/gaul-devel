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

- OneMax: initialize with 64 consecutive draws with bound 2, flip one bit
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
screening criteria passed for both generators. In `util/random_util.c`,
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

## Step 8.6 repeat on 2026-12-16

The archived step 5 bundles (`01c48d0`) and the builds after steps 8.1–8.5
(`4e62245`) used the same pilot source and protocol. All 60 rows per platform
matched across versions and platforms in every field except elapsed time.
All six directed MT snapshot transfers passed. In particular, the OneMax
success counts stayed at 18/30 for GAUL and 16/30 for MT19937. Sphere
stayed at 12/30 and 10/30. The pilot consumes raw words directly. It
bypasses GAUL's shuffle, distribution helpers and population operators,
so those results cannot establish that full evolution trajectories match.

### Starting conditions and low bits

The following additional diagnostics use the same samples. Each search
resets its stream, so the first 64 low bits give the complete OneMax start.
The first 25 GAUL words were odd for every seed. Until the ring first
reads a generated word, its inputs are 31 positions apart in the initial
alternating parity pattern. Their sum is always odd.

| Observation over seeds 0–29 | GAUL | MT19937 |
| --- | ---: | ---: |
| Distinct OneMax starts | 2 | 30 |
| Initial ones, median [min, max] | 41.5 [41, 42] | 32 [23, 41] |
| Median gain in ones per seed | 22 | 31.5 |
| Distinct sequences of 255 OneMax flip indices | 30 | 30 |
| Distinct sequences of 255 Sphere coordinate indices | 8 | 30 |
| Low-bit XOR matches out of 1,964,400 | 1,964,400 | 982,221 |

The GAUL starts already contain more ones. The two extra OneMax successes
therefore give little evidence of a search advantage. Gains also depend
on the initial distance to 64. The original population-based OneMax uses
`random_boolean()` and does not draw this initial low-bit pattern.

For k = 1, 2, 3, 4, 5, 6 and 8, masking every word to its k low bits
gave 2, 4, 8, 16, 30, 30 and 30 distinct GAUL streams respectively.
MT19937 gave 30 at every width. Both GAUL seeding and addition preserve
congruence modulo 2^k. Seeds equal modulo 8 consequently share the same
Sphere index schedule. They can still produce different coordinate values
because those use high bits. Keep the compatibility default and prefer
explicit MT19937 when sampling low bits across seeds.

### Timing

Median microseconds per search, step 5 → step 8.6, on the same host.

| Platform | GAUL OneMax | MT OneMax | GAUL Sphere | MT Sphere |
| --- | ---: | ---: | ---: | ---: |
| Win32 | 7.7 → 13.2 | 17.2 → 17.2 | 19.8 → 33.2 | 36.1 → 36.1 |
| Windows x64 | 6.4 → 11.3 | 12.0 → 12.0 | 15.5 → 27.2 | 23.45 → 23.4 |
| Ubuntu GCC | 9.2 → 9.3 | 10.5 → 10.5 | 17.05 → 17.35 | 15.2 → 15.3 |

An additional five paired runs on each Windows architecture alternated
the order of builds immediately before and after step 8.5 (`fa40a8b`
and `4e62245`). The median of run medians for GAUL rose from 7.5 to
13.2 µs and 19.7 to 33.2 µs on Win32, and from 6.4 to 11.25 µs and 15.4
to 27.6 µs on x64, for OneMax and Sphere respectively. MT medians were
unchanged. This local increase coincides with synchronization on every
Windows raw draw. Linux already used a pthread mutex. These measurements
do not isolate the cost of each individual code change.

### Verify the repeat

Use the collection commands below for each revision and retain both
bundles. Run the following with the comparison script from step 8.6.
Without `--raw` it validates both CSVs and compares measurements by seed
and generator, ignoring only timing, and checks snapshot bytes.

```sh
python3 ci/compare_prng.py build/before/streams-gcc build/after/streams-gcc --raw
```

Use `--raw` only with trusted libraries matching the Python architecture.
On Windows x64 and Linux GCC, all 1,966,080 words per generator matched
between revisions. SHA-256 over 32-bit little-endian words in seed order:

```text
GAUL    7d38fe28f178f8c813bbf45d136640e107870b65109dba1495028377a0201f8f
MT19937 f90e07e6226314b9289c0f0a1891ba82498bf9f2fcc8b0ff6bee3c3f018de2ae
```

## Reproduce and inspect CI

Use the client built from `tests/consumer/prng_pilot.cpp` in a
fresh Release verification. For MSVC replace the first command with
`ci\windows.cmd x64 Release` or `ci\windows.cmd x86 Release`. For MinGW-w64
run `python ci/verify.py Release` in the w64devkit environment. Use the
matching platform name for collection and exchange.

```sh
CC=gcc CXX=g++ python3 ci/verify.py Release
python3 ci/prng.py collect build/ci build/streams-gcc
python3 ci/prng.py exchange build gcc
```

For the last command place the four directories streams-x86, streams-x64,
streams-mingw and streams-gcc under build. Run exchange once per platform using its own
reader. Use only bundles from the same trusted build. Each includes the
native reader and library, streams.bin, pilot.csv and summary.md.
The [CI workflow](https://github.com/aqpanaciy/gaul-devel/actions/workflows/ci.yml) runs all 12 directed
transfers. The file contains five consecutive 2512-byte records. Each
reader validates the header, CRC and byte identity, re-exports each
snapshot and compares the next 1000 words with the standard engine.
