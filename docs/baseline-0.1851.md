# GAUL 0.1852 compatibility baseline

Captured 2026-12-16. The reference is [v0.1851-0](https://github.com/aqpanaciy/gaul-devel/releases/tag/v0.1851-0)
at `b811941f9a4fefac701f43ac999360fb4599ca48`. The clients and examples
come from that source archive throughout. MinGW-w64 first built later and has
a separate reference from [candidate run 49810234519](https://github.com/aqpanaciy/gaul-devel/actions/runs/49810234519)
at `19f28ffb88ef2fd484222c437056408f9c2a9587`.

## Release decisions

* Keep MSVC x86, MSVC x64 and MinGW-w64 x64 on Windows.
* Move public core prototypes to `src/gaul.h`. Keep one declaration for each
  specialized API and retain access through both the umbrella and previous
  headers, including C linkage for C++ clients.
* Adopt qsort only if ID order (including ties and the tail) and trajectories
  are preserved, median sorting time falls by at least 10% at **both** 1,000
  and 10,000 entities and full evolution time grows by at most 5%. Compare
  default and custom ranking separately. Timing belongs to step 5.

## Inputs

SHA-256 of the four [release packages](https://github.com/aqpanaciy/gaul-devel/actions/runs/49802450893)
verified against their sidecars, followed by the separate MinGW candidate.

```text
f4844ac9087184d450ff3d386b02882ae36470eb3b031bf94e0e5e9064284cab  gaul-0.1851-0-linux-x86_64.tar.gz
327d98e42f9009db0a5eae4c4517fc0dde4a0f30250f88044177f817ff193817  gaul-0.1851-0-source.tar.gz
e626d715d33ffd97fa68176c19acfa777bb6103225d96432f3ecf577e282278b  gaul-0.1851-0-win32.zip
1ae0653bf240b123abcd611eac2d189bf1b253b6f5f8d55d0ce80c0e93d9300f  gaul-0.1851-0-win64.zip

e61070635405cc83121952f480bca47226b125f4855577e27245b02602aeb2d7  gaul-0.1851-0-win64-mingw.zip
```

## Installed interfaces

All five installs passed all 41 consumer tests, including C and C++. Sizes
are in bytes. [layout.tsv](../tests/baseline/layout.tsv) records field
offsets, sizes and 36 enum constants. A dash denotes an absent field.

| Target | Library compiler | C ABI | Headers | Dynamic names | entity | population | lock offset |
|---|---|---|---:|---:|---:|---:|---:|
| msvc-x86 | MSVC 19.52.37029.0 | x86 cdecl | 32 | 546 | 24 | 344 | 336 |
| msvc-x64 | MSVC 19.52.37032.0 | Microsoft x64 | 32 | 546 | 32 | 480 | 472 |
| mingw-x64 | GCC 16.2.0 | Microsoft x64 | 32 | 543 | 32 | 472 | absent |
| cmake | GCC 13.3.0 | System V AMD64 | 31 | 547 | 32 | 512 | 472 |
| autotools | GCC 15.2.0 | System V AMD64 | 31 | 307 + 191 + 49 | 32 | 512 | 472 |

* MSVC clients used 19.52.37032.0 for both targets, Release `/O2 /Ob2 /DNDEBUG /MD`.
  MinGW used w64devkit 2.11.0. Both Windows toolchains define `WIN32` and
  `GAUL_CMAKE_CONFIG`. The DLL build also defines `BUILDING_DLL`.
  MinGW lacks the MSVC exports `dief`, `plog` and `usleep`. Keep separate ABI
  references even on x64 because the final population lock differs.
* Linux clients and the local CMake rebuild used Ubuntu 26.04.1 x86-64,
  GCC/G++ 15.2.0. GCC Release flags were `-O3 -DNDEBUG`, plus `-fPIC`
  for Linux shared libraries. Autotools used `-DHAVE_CONFIG_H -g -O2 -Wall`
  and `-fPIC -DPIC` for shared objects. Its exports are listed separately
  for libgaul, libgaul_util and libnn_util. Autotools installs
  `gaul/gaul_config_win.h` in place of CMake's `gaul/ga_search.h`. Review
  this difference during the public header inventory.
* The Autotools suite passed 13 tests and skipped disabled S-Lang. The
  separate CMake S-Lang 2.3.3 run passed both strict references.

## Saved populations and evolution

The original POPULATION 004 inputs were copies from the previous Windows
Release checks and Linux rollback rehearsal. Full input SHA-256 values were
`7a14eca66788bf6ef574c01616c59de3f51177922500a3d08194228dcbbf2367` on
Windows and `bc380540231c4b8b53923f2f68d11b118c0e77171f6a07b57bd002f5701fe186`
on Linux. The tag's `saveload -n 2` reproduces the respective data. With
seed 7, resuming for one generation gave 479.52 and another reload and
generation gave 487.96 everywhere. Repeating the first resume produced
identical bytes within each build. CMake and Autotools on Linux differed
only in the date format in the 64-byte version block. Check the magic
and compare the remaining payload per OS. Keep full-file hashes in each
capture's SHA256SUMS. Native population files are platform-specific.

OneMax used 100 entities, 64 bits, seed 12345678, generations 0 through
100. The built-in generator went from 43 to 64 and MT19937 from 41 to 64.
All platforms matched every best score and bit string within each stream.
The built-in example also ran without the observation hook to verify its
final result. S-Lang used 100 entities, initial seed 1 from random_init,
and generations 0 through 2000. Best scores went from 471.36 to 858.92
(current) and 869.88 (legacy SUS). The script's later explicit seed
23091975 applies to PRNG checks after evolution.

## Sorting

[sort.c](../tests/baseline/sort.c) identifies an entity by its original
zero-based index. It uses ascending unique scores for levels 0 and a fixed
32-bit sequence seeded with 12345678 otherwise. Duplicate fraction is
`(N - distinct scores) / N`. Both ranking paths gave identical permutations.
The default fast path compares fitness directly, with zero rank callbacks.
The custom comparator returns -1, 0 or 1. Its calls measure work in this
implementation and may change under a future algorithm.

| N | stable_size | Levels | Duplicate fraction | Custom calls |
|---:|---:|---:|---:|---:|
| 16 | 16 | 0 | 0% | 120 |
| 16 | 4 | 0 | 0% | 99 |
| 16 | 16 | 1 | 93.75% | 15 |
| 16 | 16 | 4 | 75% | 99 |
| 16 | 4 | 4 | 75% | 99 |
| 1000 | 1000 | 65 | 93.5% | 372240 |
| 10000 | 10000 | 65 | 99.35% | 37711554 |

For 16 ascending scores and stable_size 4, the array becomes
`15 14 13 12 11 4 5 6 7 8 9 10 3 2 1 0`. Fully sorting would change the
tail. With four levels it becomes `3 7 9 13 0 4 5 10 11 12 1 2 6 8 14 15`.
The [manifest](../tests/baseline/expected.tsv) hashes every permutation
separately from callback counts. Each key uses mode/N/stable_size/levels.

## Reproduction

Use Python 3.9+, CMake, Ninja, native C/C++ compilers and GNU binutils.
Run from the checkout containing these probes. Use fresh output directories
outside the source under test. Extract the source archive into a scratch
directory. Set SRC to its gaul-0.1851-0 directory, PREFIX to the extracted
binary directory containing include and lib, and OUT to a new directory.
Keep SRC pinned when testing a different PREFIX. The probes only instrument
copies of the examples and test. Pass `--population PATH` to capture.py
for a historical input. Omitting that option regenerates the fixture.

Windows PowerShell, in the matching x86 or x64 MSVC developer environment
with GNU objdump on PATH, or in w64devkit for MinGW. Set TARGET to
`msvc-x86`, `msvc-x64` or `mingw-x64`.

```powershell
$flags = @()
if ($TARGET -like 'msvc-*') { $flags += '--msvc' }
python -B tests/baseline/capture.py --source $SRC --prefix $PREFIX --out $OUT @flags
python -B tests/baseline/check.py $TARGET $OUT
```

On Linux use absolute paths for SRC, PREFIX and a new scratch directory D.
For a source rebuild instead of the extracted CMake package, set PREFIX
to a fresh installation directory and run the first three commands.
Run Autotools in a separate clean copy.

```sh
cmake -S "$SRC" -B "$D/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX"
cmake --build "$D/build" -j5
cmake --install "$D/build"
python3 -B tests/baseline/capture.py --source "$SRC" --prefix "$PREFIX" --out "$D/cmake"
python3 -B tests/baseline/check.py cmake "$D/cmake"

cp -r "$SRC" "$D/auto"
(cd "$D/auto" && autoreconf -fiv && ./configure --prefix="$D/install" &&
 make -j5 && make install && python3 tests/run_tests.py --bin-dir tests)
python3 -B tests/baseline/capture.py --autotools --source "$SRC" --prefix "$D/install" --out "$D/autotools"
python3 -B tests/baseline/check.py autotools "$D/autotools"

(cd "$SRC" && python3 ci/verify.py Release --backend slang)
python3 -B tests/baseline/slang.py "$SRC" "$D/slang"
python3 -B tests/baseline/check.py slang "$D/slang"
```

Inspect `consumer.xml`, `configure.log` and `build/compile_commands.json`
for toolchain details. The capture saves header paths, preprocessed C
declarations, native layouts, named PE exports or defined ELF dynamic
symbols, population files, full ID sequences and both OneMax traces.
Autotools clients link the three installed libraries via a temporary
CMake interface target. S-Lang captures best fitness via a hook while
checking standard output against the original logs.

Declaration fingerprints include header ordering and compiler spelling.
The layout generator handles the flat records and simple fields in this
tag. A changed fingerprint calls for a diff of the corresponding text
files and review of any new C syntax. It alone cannot establish an ABI
break. Export inventories cover shared libraries. Static archive internals
and performance measurements are outside this baseline.
