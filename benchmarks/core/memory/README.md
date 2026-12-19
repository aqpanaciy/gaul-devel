# K3 entity lifecycle and logging

Run from the repository root in a fresh build directory per compiler.
Use CMake 3.20+, Ninja and Python 3.9+. Only the private ON build instruments
GAUL. Never install it. For GCC on Linux:

```sh
for m in OFF ON; do
  CC=gcc cmake -S benchmarks/core/memory -B build/k3/$m -G Ninja -DCMAKE_BUILD_TYPE=Release -DCOUNTS=$m
  cmake --build build/k3/$m --parallel 4
done
python3 -B benchmarks/core/memory/run.py build/k3 results/gcc --revision "$(git rev-parse HEAD)"
for m in OFF ON; do
  valgrind --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all --error-exitcode=42 build/k3/$m/entities 1000 12345678 >/dev/null
done
```

In an x64 MSVC developer prompt:

```bat
for %m in (OFF ON) do cmake -S benchmarks/core/memory -B build/k3/%m -G Ninja -DCMAKE_BUILD_TYPE=Release -DCOUNTS=%m
for %m in (OFF ON) do cmake --build build/k3/%m
for /f %r in ('git rev-parse HEAD') do python -B benchmarks/core/memory/run.py build/k3 results/msvc --revision %r
```

Use `--cpu` to record the host model explicitly. Add `--sizes 100`
for a smoke run. Each size must be divisible by four
and between 100 and 10000. Use a new results directory. To compare two
complete handoffs, including checksums, keys, medians and final states:

```sh
python3 -B benchmarks/core/memory/verify.py results/gcc results/msvc
```

The worker writes CSV to stderr. Discard stdout to keep MSVC log output
out of the data. A direct single-case run uses `entities 1000 12345678`.
The ON worker also accepts fault numbers 0 through 3 as its only argument.
The first three intentionally exit with status 1. The last must succeed.

## gaul-core-k3-v1

- `manifest.json` identifies compilers, workers, workload and host.
- `runs.csv` records clean wall milliseconds and process high-water bytes
  (PeakWorkingSetSize or VmHWM) at phase boundaries. The end record only
  checks final state. The summary excludes it. Instrumented times are
  for estimating overhead only. Throughput and time per generation
  use the clean OneMax run and actual evaluation count.
- `trace.csv` gives size, capacity, chromosome destructor calls for integer
  fixtures, logging callbacks, evaluations and a 64-bit fingerprint in rank order.
  Integer fixtures mix IDs and tags. OneMax mixes fitness and genome.
- `counters.csv` counts ID, rank and free-index lookups and inspected
  slots, survivor shifts, extra sentinel copies, logical bytes assigned
  by the deletion loops and capacity increases. The private allocator
  records new blocks (including realloc from NULL), resizes, non-null
  frees, requested payload including full resize requests, absolute
  phase peak and live bytes at exit from the phase. It excludes prefix
  storage, allocator internals and memory allocated inside system calls.
  Resizing replaces the old payload in the ledger. No physical memory
  traffic is inferred. Each phase resets counters and inherits live bytes.
- `summary.csv` gives min, median, max and adjacent doubling ratios where
  available. `report.md` renders medians. `SHA256SUMS` covers all six files.

See the [study](../../../docs/benchmark-core-k3-0.1853.md) for phase
definitions and the distinction between equivalent and different work.
