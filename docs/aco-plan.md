# Graph search and parallel ACO for 0.1854

Both extensions are part of [milestone 0.1854](../ROADMAP).
Estimates and performance targets remain provisional.
The [0.1852 solver](aco-api.md) remains the reference.
The 0.1853 benchmark work can supply reporting conventions without adding
new mandatory problems to that release.

## Scope and compatibility

Keep both existing functions, option and result layouts, stream consumption,
tie handling and error semantics. Archive the 2,160 synthetic and 600
TSPLIB replays from commit `ccbc326` as compatibility checks. Keep the
existing API sequential even when OpenMP is enabled.

Prototype a separate graph interface in the study project first.
Promote it after two different task types work through the same engine.
Limit the first version to single-objective minimization over simple
paths and cycles with additive nonnegative integer costs. Include
asymmetric TSP and a source-to-target path with forbidden vertices and
a hop limit. A shortest path without constraints also gives an exact
sanity check. Arbitrary state machines, multiple objectives, repeated
vertices, dynamic graphs and distributed colonies are later decisions.

## Work packages

Estimates are person-days for one developer. Numbers identify dependencies.

| ID | Deliverable and exit criterion | Depends on | Days |
| --- | --- | --- | ---: |
| G1 | Reproduce old results, freeze graph fixtures, record serial timings and peak memory. Write proposed ownership, error and budget contracts. | 0.1852 ACO | 2–3 |
| G2 | Validate dense and compressed sparse row (CSR) input. Canonicalize neighbour order and edge IDs. Equivalent inputs produce the same choices and costs. | G1 | 3–5 |
| G3 | Implement serial construction, termination, scoring and deposits. Test directed tours and constrained paths against exact small-instance oracles. | G2 | 4–6 |
| G4 | Exercise user callbacks, errors, local improvement and independent contexts. Review the experimental API with two C clients before freezing names. | G3 | 3–5 |
| P1 | Specify stream assignment and deterministic batch ordering. Implement a serial reference for the new mode, including partial batches and 2-opt quotas. | G3 | 3–4 |
| P2 | Add optional Linux OpenMP execution and bounded worker scratch space. Match P1 with 1, 2 and 4 workers. | G4, P1 | 4–6 |
| V1 | Run correctness, race, scaling and solution quality studies. Decide on each part separately. | G4, P2 | 3–5 |
| V2 | Publish accepted interfaces, C and C++ examples, build support, ABI inventory, tests and migration notes. | V1 | 2–4 |

Total 24–38 person-days. The graph prototype can be evaluated after G4.
If parallel execution fails its gates, keep it experimental and assess
the serial interface independently.

## Graph contract to prototype

* Borrow immutable input for a synchronous call. The caller supplies
  output storage and capacity. Report actual path length, cost, attempts,
  feasible count, first best attempt and local work. No implicit return
  edge for open paths. Specify invalid input, allocation failure, callback
  error, exhausted search and unavailable backend separately.
* Dense mode uses a flat square matrix with a zero diagonal and −1 for
  missing arcs. CSR uses n+1 offsets, destinations and costs. Validate
  dimensions and products, monotone offsets, final arc count, vertex
  ranges, duplicates, loops and negative costs before search. Require
  matching reverse arcs in undirected CSR. Zero is a valid cost.
* Traverse destinations in ascending order. Directed arcs have independent
  trails. Undirected reverse arcs share one trail and one deposit per
  traversal. No dense conversion of sparse inputs. For n vertices, m arcs,
  batch size b and w workers, target O(m + n + bn + wn) working storage
  in CSR mode. Include all private scratch and path buffers in measurements.
* Start with an immutable graph view, task descriptor, separate run
  options and result, and a synchronous solve operation. Test an
  admissibility callback for custom constraints and an optional heuristic
  callback with read-only prefix and user data. Define zero total weight,
  nonfinite values, dead ends and fatal callback errors. Callbacks must
  be deterministic and reentrant for parallel use. Reject unsupported
  combinations explicitly. Revalidate candidates before deposits.
* Keep the current symmetric 2-opt rule only for unconstrained symmetric
  cycles. Reversing a segment can change internal directed arcs or
  invalidate a path. Test these rejections before enabling new operators.

## Reproducible execution

The current solver has one construction stream, optional local stream
and shared scratch. Parallelizing its inner loop directly would race.
Give the new mode a documented, versioned stream schedule. Assign
construction and local MT19937 streams by logical ant slot and phase
from a master seed, independent of worker IDs. Keep each slot's stream
across batches. Fix batch size in scaling tests. Verify seed vectors,
stream separation and replay. No claim of identical trajectories between
the old stream schedule and the new one.

1. Freeze trails for the batch. Construct candidates into numbered slots
   with private visited sets, candidate lists and cumulative weights.
2. Count feasible paths in attempt order. Assign the remaining local
   budget by that order, then improve eligible tours in parallel.
3. After a barrier, process results and callback failures in slot order.
   Resolve ties by earliest attempt. Evaporate once and deposit in fixed
   order, including for the final partial batch. Avoid floating-point
   accumulation in completion order.
4. Record requested and actual worker counts. Cap workers at active
   slots. Keep configuration local to each call. Windows and builds
   without OpenMP retain serial execution. Requests for unavailable
   parallelism must be observable. Evaluate pthreads and MPI separately.

## Acceptance and release evidence

* Test symmetric and asymmetric graphs, disconnected graphs, ties, zero
  weights, invalid CSR, overflow, exhausted budgets, allocation failure
  and concurrent calls. Use exhaustive enumeration for tiny tours and
  paths and Dijkstra for unconstrained nonnegative paths. Check every
  reported route and cost independently. Exact optima bound the heuristic
  and do not imply that every trial must reach them.
* Reuse the [synthetic](tsp-local.md) and [external](tsp-tsplib.md)
  studies and add directed and sparse fixtures. Run seeds 0–29. Require
  identical routes, counters and batch trail digests against P1 on the
  same build for different schedules and worker counts. Include fewer
  ants than workers, an incomplete final batch and quotas crossing batches.
* Run ASan and UBSan, plus a race detector on a supported OpenMP runtime.
  Document tool limitations. Check CMake, regenerated Autotools, installed
  C/C++ clients and old binaries on the supported ABI matrix. Retain the
  existing OpenMP and pthreads build separation.
* Separately measure fixed work and equal wall time. Compare 1, 2 and 4
  physical cores on one host, rotating order after warm-up, with at least
  seven repetitions. Record throughput, median time, spread, memory,
  feasibility, gap, exact hits and time to target. Compare parallel speed
  to P1 at equal work. Report single-thread overhead against the existing
  solver separately. Proposed gate: at least 1.5× median speedup on four
  cores for two preselected large workloads, one dense and one sparse.
  Publish slowdowns and the crossover point. Keep timing gates out of CI.
* Start with 256- and 512-city dense graphs and sparse graphs with
  1,000 and 10,000 vertices and bounded degree. Pilot sizes and budgets
  before fixing the performance suite. Do not select instances based on
  observed speedups. Keep CI smoke tests small and offline.
