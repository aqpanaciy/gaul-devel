# Joint PSO budget feedback, solver switching and Simplex Rebase

Keep the three mechanisms together as an experimental configuration with
2,000 evaluations per block. Starting with Simplex reached the most targets
(166/360). Starting with Hill Climbing gave the lowest mean capped rank
(4.215) and reached 164 targets. The two orders exchanged 20 hits in
paired cases. Neither order supports a universal default.
See the follow-up [validation on unseen seeds](pso-validation.md).

## Results

A hit means final error at most 1e-6. Rank the nine configurations within
each case and block size, treating all hits as tied and averaging tied
ranks. Lower is better. Local % is the mean share of the total calls.
The suffix h or s identifies the first solver, Hill or Simplex.

| Budget | Solver | State | Hits 400 | Rank | Local % | Hits 2,000 | Rank | Local % |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| fixed | alternate-h | fresh | 138 | 5.696 | 20.00 | 154 | 5.942 | 20.00 |
| fixed | alternate-h | rebase | 133 | 5.671 | 20.00 | 155 | 5.914 | 20.00 |
| fixed | feedback-h | fresh | 138 | 5.449 | 20.00 | 153 | 5.451 | 20.00 |
| fixed | feedback-h | rebase | 141 | 5.024 | 20.00 | 155 | 5.182 | 20.00 |
| feedback | alternate-h | fresh | 154 | 4.886 | 22.70 | 153 | 4.757 | 21.48 |
| feedback | alternate-h | rebase | 155 | 4.851 | 22.71 | 154 | 4.699 | 21.51 |
| feedback | feedback-h | fresh | 154 | 4.697 | 24.28 | 153 | 4.463 | 22.04 |
| feedback | feedback-h | rebase | 156 | 4.317 | 24.21 | 164 | 4.215 | 21.37 |
| feedback | feedback-s | rebase | 152 | 4.410 | 23.54 | 166 | 4.378 | 21.21 |

The previous best by hit count was fixed 20% alternation starting with
Simplex at 2,000 calls (157/360). Against those archived runs the full
Simplex-first configuration gained 13 hits and lost four. Hill-first
gained 14 and lost seven. With Hill first, increasing the block from 400
to 2,000 gained 14 hits and lost six, with 158 lower final errors, 160
higher and 42 ties. The preference for longer blocks depends on the goal.

### What changes when one mechanism is removed?

Each row compares the full Hill-first configuration against a control
that changes only the named rule. Counts favour the full configuration.

| Block | Control | Lower error | Higher error | Tied | New hits | Missed hits |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 400 | Fixed 20% | 174 | 137 | 49 | 16 | 1 |
| 400 | Alternate | 168 | 133 | 59 | 2 | 1 |
| 400 | Fresh | 99 | 42 | 219 | 3 | 1 |
| 2,000 | Fixed 20% | 178 | 89 | 93 | 13 | 4 |
| 2,000 | Alternate | 156 | 89 | 115 | 12 | 2 |
| 2,000 | Fresh | 51 | 5 | 304 | 11 | 0 |

At 400 calls the strongest change in hits came from budget feedback,
including 14 extra Rosenbrock hits. At 2,000 calls, adding Rebase to
the two adaptive rules yielded 11 extra hits, all on the 10D rotated
ellipsoid. Rebase added just one hit with both rules fixed, two with
only adaptive solver choice and one with only adaptive allocation.
These effects overlap and cannot be added.

| Full configuration | Sphere | Rosenbrock | Rastrigin | Ackley | Rotated ellipsoid | Shifted rotated Rastrigin |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 400 Hill first | 60 | 18 | 18 | 60 | 0 | 0 |
| 400 Simplex first | 60 | 17 | 15 | 60 | 0 | 0 |
| 2,000 Hill first | 60 | 18 | 17 | 58 | 11 | 0 |
| 2,000 Simplex first | 60 | 19 | 19 | 59 | 9 | 0 |

At 2,000 calls the Hill-first combination reached 85/120, 41/120 and
38/120 targets in 10D, 20D and 40D. Simplex first reached 85, 42 and
39. The previous Hill-first fixed alternation with Fresh reached 74,
40 and 40. Two 40D Ackley losses offset part of the Hill-first gain.
Confirm on new seeds before selecting a default, particularly in 20D
and 40D and on rotated functions.

### When did Simplex actually resume?

Count only blocks starting before target attainment. With Hill first
and all mechanisms enabled, 3,196 of 9,434 Simplex blocks resumed at
400 calls, including 1,738 after Hill. At 2,000 calls the corresponding
counts were 579 of 1,799, including 82 after Hill. On the 10D rotated
ellipsoid all 378 pre-hit resumptions followed another Simplex block
with just PSO in between. This result supports keeping the live solver
across swarm phases. It does not isolate a benefit from keeping it
across Hill calls.

## Experiment

Use the [switching study](pso-switching.md) profile, six functions and
seeds 60 through 79 at 10, 20 and 40 dimensions. Each of the 360 paired
cases receives exactly 200,000 objective calls per configuration. Continue
after reaching the target. Cross two block sizes with all eight combinations
of the following factors, then reverse the initial order for the full
combination. The 6,480 runs cost 1,296,000,000 evaluations. The archive
uses GCC 15.2 Release on Ubuntu under WSL. These are reused cases.
The experiment measures quality at equal evaluation counts. It provides
neither independent validation nor timing data.

* **Budget.** Spend k swarm blocks followed by one local block. Start
  with k = 4, including initialisation in the first swarm phase. Keep
  k fixed for a 20% share or compare the last two phases by log error
  reduction per call, flooring errors at 1e-30 before taking logs.
  Set k to 1 if local search gained more per call, 9 if less, 4 on a tie.
  The corresponding local shares are 50%, 10% and 20%. Assign any
  incomplete final cycle to PSO.
* **Solver.** Start with Hill Climbing, then try Simplex. Alternate or
  select the larger smoothed relative error reduction. The first reward
  for each method is its observed fractional reduction, zero at zero
  starting error. Give subsequent observations weight 0.5. Change methods
  on a tie within 1e-12 or after four consecutive uses. The reverse order
  starts with Simplex and then tries Hill.
* **Simplex state.** Fresh starts a new solver at each Simplex block.
  Rebase preserves the live GAUL call, including an unfinished iteration,
  while PSO and any intervening Hill blocks run. If either improves the
  incumbent strictly, start a new Simplex at that point on the next turn.
  Otherwise resume the suspended call. A failed Simplex block halves
  the radius for future starts from an initial 0.1 down to 1e-10. Hill
  retains its step sizes and directions separately. Each local improvement
  at block end updates the swarm elite and clears its velocity.

The sequential harness saves and restores the active iteration hook
context around a nested Hill call on a separate population. State lives
within one worker process. There is no serialised solver checkpoint.

## Reproduction

Run from the repository root with a new build and output directory.

```sh
cmake -S tests/pso -B build/swarm -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/swarm --target pso_study
ctest --test-dir build/swarm -R '^pso_' --output-on-failure
python3 -B tests/pso/joint.py build/swarm/pso_study build/joint --jobs 10
python3 -B tests/pso/joint_report.py build/joint --summary build/joint/summary.csv
python3 -B tests/pso/joint_report.py docs/pso/joint
```

The last command checks the [archive](pso/joint/runs.csv.gz) and regenerates
the [summary](pso/joint/summary.csv) in memory. Each trace record gives k,
solver, cumulative Simplex starts and best errors at cycle start, before
local search and after local search. The verifier reconstructs the choices,
checks the first hit phase, budgets, final points and Simplex starts, and
compares all reported fields outside the trace for 1,440 fixed-budget
Fresh controls with the previous switching archive.

Each summary row covers 20 seeds. The full_* counts compare the complete
Hill-first combination against the row's configuration. Wins and losses
use strict final errors, including differences below target. New and
missed hits count paired changes in target attainment. Counts of probes,
solver blocks, starts, resumes and switches include work after target
attainment. The across_hill count includes only resumed Simplex blocks
with at least one intervening Hill block. The before_hit
columns count Simplex blocks that begin before the first hit, including
the block that reaches the target.
