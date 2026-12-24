# GAUL - Genetic Algorithm Utility Library

[![Build and test](https://github.com/aqpanaciy/gaul-devel/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/aqpanaciy/gaul-devel/actions/workflows/ci.yml)
[![ASan and UBSan](https://github.com/aqpanaciy/gaul-devel/actions/workflows/sanitizers.yml/badge.svg?branch=master)](https://github.com/aqpanaciy/gaul-devel/actions/workflows/sanitizers.yml)
[![Autotools](https://github.com/aqpanaciy/gaul-devel/actions/workflows/autotools.yml/badge.svg?branch=master)](https://github.com/aqpanaciy/gaul-devel/actions/workflows/autotools.yml)

The Genetic Algorithm Utility Library (GAUL) is a flexible
programming library designed to aid in the development of applications
that require the use of genetic algorithms. It provides data structures
and functions for handling and manipulation of the data required for a
genetic algorithm. Additional stochastic algorithms are provided for
comparison to the genetic algorithms.

## In development for 0.1853

Run bounded Simplex or Hill Climbing independently or refine the best
point between PSO passes. See the [local search API](docs/pso-api.md)
and [hybrid example](examples/pso_hybrid.c) for evaluation accounting
and resuming a partial step. Optional [Elite and Jump restarts](docs/pso-full-restarts.md)
refresh the swarm around its best solution, with coordinate probes in Jump.
The [coupled-variable study](docs/pso-coupled.md) compares these choices
on rotated problems at a fixed evaluation budget.

The [Mitchell and De Jong examples](docs/classic-examples.md) demonstrate
Boolean chromosomes, real-valued search and a separate noise stream.
Track [online and offline performance](docs/public-api.md#online-and-offline-fitness-history)
by recording objective values in evaluation order.
Measure [population convergence](docs/public-api.md#population-convergence)
at genotype, chromosome and allele level from a generation hook.
Choose a [steady-state replacement operator](docs/public-api.md#steady-state-replacement)
to admit children by fitness or replace the last or a random resident.
Evolve [variable-length lists](docs/public-api.md#owned-list-chromosomes)
with application-defined values and codecs in [list_sequence](examples/list_sequence.c).
Fit an arithmetic expression with [ordered binary trees](docs/public-api.md#ordered-binary-tree-chromosomes)
in [tree_expression](examples/tree_expression.c).

## GAUL 0.1852-0

Include `<gaul.h>` from C or C++ for the public evolutionary API. See
[header compatibility](docs/public-api.md) for specialised headers,
legacy macros and the differences between Windows toolchains.

GAUL provides [ant colony optimisation](docs/aco-api.md)
for symmetric travelling salesman problems, with optional 2-opt search.
For bounded real vectors, use [sequential particle swarm optimisation](docs/pso-api.md).
Start with [Sphere](examples/pso_sphere.c) to minimise a function with
default settings, or [fit a line](examples/pso_fit.c) to pass data to a
callback, maximise a score and resume an interrupted swarm.

Default fitness ranking uses stable Merge Sort when a full sort preserves
the tail. Custom ranking callbacks keep the previous shuffle sort and
comparison order. Survival fixes can change selected individuals and
trajectories. The six elitism modes remain available. The experimental
survival callback stays outside the public API. Rebuild all MPI peers
together. See [LatestChanges](LatestChanges) for migration details.

The [binary packages](INSTALL) include two OneMax and two PSO examples.
Build them directly from the extracted package. MinGW-w64 x64 has a
separate archive from MSVC x86 and x64.

The optional [GAUL Benchmark Suite](https://github.com/aqpanaciy/gaul-devel/blob/master/benchmarks/README.md)
covers 11 binary, continuous and multiobjective tasks. Run
`python ci/verify.py Release --benchmarks --out build/suite` with Ninja
from a source checkout in a configured compiler environment. Choose a
fresh output directory. See the [specification](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/benchmark-suite.md)
and [0.1853 results and limitations](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/benchmark-acceptance-0.1853.md).
The [historical pilot](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/benchmark-baseline-0.1852.md)
predates the Polynomial bounds fix.

## Quick start from source

Use CMake 3.20+, a C99 and C++11 toolchain, and Python 3.9+. Run from
the source directory with a fresh build directory. On Windows use the
Visual Studio developer prompt or the MinGW-w64 x64 environment described
in [INSTALL](INSTALL). On Linux use GCC or Clang.

```sh
cmake -S . -B build/local -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/local --parallel
ctest --test-dir build/local --output-on-failure
cmake --install build/local --prefix ./build/installed
```

Link to `GAUL::gaul` via `find_package(GAUL CONFIG REQUIRED)`. See
[INSTALL](INSTALL) for Visual Studio generators, standalone clients,
clean builds, diagnostics and rollback. See [tests/README](tests/README)
for the example inputs, time limits and expected results.

## Continuous integration

GitHub Actions runs on branch pushes and pull requests.

| Platform | Configurations | Checks |
| --- | --- | --- |
| Windows MSVC x86 and x64 | Debug and Release | CMake, CTest, installed C and C++ clients, save and resume |
| Windows MinGW-w64 x64 | Debug and Release | Pinned w64devkit, CMake, CTest, installed clients, save and resume |
| Windows MSVC Win32 | Debug and Release | Legacy solution, regressions, OneMax, all three PSO and both all5s examples |
| Linux x86_64 GCC and Clang | Debug and Release | CMake, CTest, installed clients, save and resume, 240 PSO trajectories on GCC Release |
| Linux x86_64 Clang | Debug | AddressSanitizer and UndefinedBehaviorSanitizer |
| Linux x86_64 GCC | Autotools | Regeneration, build, regressions, OneMax and all three PSO examples |

The [Benchmark Suite](https://github.com/aqpanaciy/gaul-devel/actions/workflows/benchmarks.yml)
runs Smoke in the CMake Release and sanitizer jobs. Release candidates
also require Regression with a Windows replay of the Linux integer traces.
Research is available on manual dispatch. See the
[profile and portability guide](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/benchmark-portability-0.1853.md).

All 50 examples build. The default CMake configuration runs 41 on
Windows and 45 on Linux. Four require MPI and forked island evolution
is unfinished. Four more require POSIX threads or fork on Windows.
MPI, OpenMP and S-Lang are disabled in the default configuration. The regression
suite expects 14 passes and one S-Lang skip. With S-Lang enabled, all
16 tests must pass, including both MOGA trajectories and both S-Lang parent orders.
Each run compares its own golden file exactly after line-ending normalization.

### Built-in generator snapshots

Save the shared stream with `random_state saved = random_get_state();`
and resume it with `random_set_state(saved);`. A valid snapshot can also
initialize a fresh process with the same ABI. The binary getter now returns
a thread-local copy. Copy its bytes before calling it again or exiting the
thread. Check the length before restoring binary data. The native format
has no checksum. Invalid cursor indices leave the stream unchanged.

On Windows and in pthreads and OpenMP builds, each raw draw, seed, snapshot
and restore is synchronized. Pause other users of the stream around a
multi-call sequence when exact replay matters.

### Explicit MT19937 streams

The built-in generator remains the default. The [MT19937 API](docs/mt19937.md)
provides separate streams with portable binary snapshots. Run
`onemax_mt19937` for a sequential example using one stream throughout
seeding, selection, crossover and mutation.

The [generator pilot](docs/prng-pilot.md) compares both streams on 30
seeds. The built-in generator preserves its raw sequence, including a
predictable low bit exposed by `random_int(2)`. For new experiments that
sample bits directly, use `ga_mt19937_bounded(rng, 2, &bit)` in your own
callbacks. Creating a stream leaves existing GAUL operators unchanged.
An MT snapshot saves only the stream. Save the population and application
state separately. Neither generator is suitable for cryptography.
Release builds exchange portable snapshots in all 12 directions between
MSVC x86, MSVC x64, MinGW-w64 x64 and Linux GCC.

### Optional Linux backends

[Optional backend checks](https://github.com/aqpanaciy/gaul-devel/actions/workflows/optional.yml)
cover a serial build, pthreads, POSIX fork, OpenMP and S-Lang 2.3.3.
Separate MPICH and Open MPI jobs run `struggle_mpi` with two ranks.
See [INSTALL](INSTALL) for dependencies and limitations.
Choose one configuration per build directory. For example, with
`pkg-config` and `libslang2-dev` installed, run

```sh
python3 ci/verify.py Release --backend slang --out build/slang
```

### Release candidates

[Release candidates](https://github.com/aqpanaciy/gaul-devel/actions/workflows/release.yml)
are built manually or on version tags such as `v0.1852-0` after the checks
pass. The workflow uploads verified archives and SHA-256 files for review.
Use the `win64-mingw.zip` variant with MinGW-w64. The `win32.zip` and
`win64.zip` variants use MSVC. Keep their installation directories separate.
Publication is a separate step. Keep previous binaries and original
population files together. Native snapshots depend on the ABI and callback
IDs. Resume from a copy and restore application callbacks after loading.

## Library features

- Use Darwinian, Lamarckian or Baldwinian evolution with steady-state or
  generational replacement.
- Run multiple populations and exchange individuals between islands.
- Choose built-in chromosome types or define a custom representation.
  Each genome can contain multiple chromosomes.
- Customize crossover, mutation, selection, adaptation and replacement
  through callbacks.
- Compare genetic algorithms with hill climbing, tabu search, simulated
  annealing, simplex search, steepest ascent and deterministic crowding.

## License

Copyright (c) 2000-2009 Stewart A. Adcock and contributors.
Distributed under the [GNU General Public License](COPYING), version 2
or later. The MT19937 implementation is part of GAUL under the same terms.
