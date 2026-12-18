# GAUL 0.1852-0 compatibility review

Step 9.2 tested library commit `82b0c3c4a1671606655b58af740ab57d0089b85f`
against `v0.1851-0` (`b811941f9a4fefac701f43ac999360fb4599ca48`).
The [baseline](baseline-0.1851.md) identifies the inputs and SHA-256 values.
The four release archives and the separate MinGW-w64 archive matched.
MinGW-w64 used candidate `19f28ff` because the previous release shipped
no MinGW binaries. Autotools used fresh builds from both source trees.

## API and ABI

| Release build | Dynamic names before and after | entity / population bytes | Candidate checks passed |
| --- | --- | --- | ---: |
| MSVC x86 | 546 to 554 | 24 / 344 | 51 |
| MSVC x64 | 546 to 554 | 32 / 480 | 51 |
| MinGW-w64 x64 | 543 to 551 | 32 / 472 | 51 |
| Linux GCC x86_64 CMake | 547 to 555 | 32 / 512 | 51 |
| Linux GCC x86_64 Autotools | 307 to 315, 191 and 49 unchanged | 32 / 512 | 53 |

The [interface checks](public-api.md#reproducing-the-checks) found the
expected two ACO and six PSO additions. No previously exported name was
lost. Existing record sizes, field offsets and enum values matched within
each ABI. The comparison allows the reviewed declaration moves, MPI guard,
MSVC typedef correction and additional Autotools search header. Code using
internal helpers or search macros through indirect includes should review
[header ownership](public-api.md#header-ownership).

All 41 original consumer tests passed when built against each installation.
Old executables were built once against their own reference and then run
with each library. The C++ consumer, PRNG checks, OneMax clients and data
probes passed with the replacement. The original C smoke client deliberately
rejects a different minor version. It returned 0 with 0.1851-0 and 1 with
0.1852-0 on every target. Applications with this policy need a rebuild or
an explicit review of their version policy.

Use the current capture tools and the tag's source for both captures.
Run the old binaries with `replay.py --release-1852` as shown in the
[replay instructions](public-api.md#reproducing-the-checks). The option
checks the exact version pair, output and exit status, then exercises
the skipped Gray decode separately. On MSVC x64, default replay passed
with a second copy of the old library and rejected the upgrade. Release
mode rejected the old library supplied as the candidate.

## Historical outputs and data

- Both OneMax streams matched all 101 generations, scores and genomes
  for seed 12345678, including the unchanged executables. All 14 ranking
  permutations, duplicate counts and custom comparison counts matched.
- GCC Release with S-Lang 2.3.3 passed 16 regressions. Both Simplex
  outputs, both S-Lang logs and legacy MOGA matched the tag after CRLF
  normalization only. Both 2001-point S-Lang traces matched their hashes.
  Corrected MOGA matched the additional best-set reference. The first
  intentional difference from the legacy run is at generation 7.
  See [survival corrections](survival.md#release-checks-for-step-9).
- The old writers and replacement readers agreed on POPULATION 004,
  ENTITY 001, native random_state continuation and portable MT19937
  snapshots. Copies of the archived populations resumed to 479.52 and
  then 487.96. Repeated first resumes were byte-identical per build.
  Cross-version comparisons check the magic and payload separately from
  the 64-byte version and build metadata. Keep native data within its ABI.
- The [survival study](survival.md#replay) passed 19/19 checks with MPICH,
  19/19 with Open MPI 5.0.10 and 17/17 with OpenMP. Both MPI entry points
  used three ranks, including empty islands and migration. Ubuntu's
  packaged Open MPI raised SIGILL on the WSL host without AVX and linked
  libpsm2. The successful run used the local Westmere build without that
  dependency. Rebuild all MPI peers together.

These checks cover the tested interfaces and fixtures. Survival fixes
and the Polynomial bounds change can alter other trajectories. Repeat
affected checks if library code changes. Package acceptance and rollback
remain separate release steps.
