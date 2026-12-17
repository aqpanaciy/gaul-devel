# Simplex block length and adaptive PSO allocation

The best tested length by mean rank did not increase monotonically with
dimension. All four screen choices retained the lowest mean rank among
the six fixed lengths on separate seeds. The 400-call choice is the
lower edge of the grid. Shorter lengths remain untested here.

The [continuation study](pso-continuation.md) extends the grid down to
50 calls in 20 and 40 dimensions and tests reuse of the live simplex.

## Block length at a fixed 20% share

Each cell is the mean rank of final error among the six lengths on
120 test cases per dimension. Lower is better. The chosen lengths
had screen ranks 2.95, 2.78, 3.11 and 2.40 respectively.

| Dimensions | 400 | 1,000 | 2,000 | 4,000 | 8,000 | 20,000 |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 5 | 3.99 | 3.31 | **3.09** | 3.23 | 3.49 | 3.89 |
| 10 | 4.20 | 4.10 | 3.70 | 3.11 | **2.77** | 3.13 |
| 20 | **2.71** | 3.33 | 3.87 | 3.68 | 4.12 | 3.28 |
| 40 | **2.33** | 2.52 | 3.73 | 4.43 | 3.68 | 4.33 |

Mean rank values strict improvements even below the target. For example,
at D = 10 the 20,000-call length hit 79 targets against 77 for 8,000,
but lost 41 strict comparisons and won 23 against it. At D = 20 every
fixed length hit 40 targets. At D = 40 the 1,000-call length hit 40
against 39 for 400. The grid cannot identify a universal optimum.

## Allocation on separate seeds

Counts are hits out of 120 per dimension. The reference uses 2,000 calls
at 20% everywhere. The last four rows use the screen choice per dimension.
PSO alone still uses reflection and the same partial restart rule.

| Schedule | D = 5 | D = 10 | D = 20 | D = 40 | Total / 480 |
| --- | ---: | ---: | ---: | ---: | ---: |
| PSO alone | 65 | 56 | 40 | 37 | 198 |
| Reference | 104 | 69 | 40 | 38 | 251 |
| Fixed 10% | 104 | 74 | 40 | 40 | 258 |
| Fixed 20% | 104 | 77 | 40 | 39 | 260 |
| Fixed 50% | 102 | 80 | 40 | 27 | 249 |
| Feedback | 104 | 86 | 40 | 40 | 270 |

Feedback used a mean of 18.58% of the budget for Simplex. Compared
with fixed 20% it added ten target hits without losing a previous hit.
The breakdown below compares strict errors against fixed 20%.

| Dimensions | Block | Mean local share | Wins | Losses | Ties |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 5 | 2,000 | 19.23% | 24 | 21 | 75 |
| 10 | 8,000 | 22.53% | 59 | 1 | 60 |
| 20 | 400 | 18.27% | 58 | 53 | 9 |
| 40 | 400 | 14.28% | 49 | 71 | 0 |

At D = 10 the rotated ellipsoid accounted for nine additional hits,
from 3/20 to 12/20. Its median error fell from 5.65e-4 to 1.68e-7.
Fixed 50% also hit 12/20 there but reached only 10/20 on Rastrigin,
where feedback matched the 16/20 of fixed 20%. Feedback allocated
36.8% to the ellipsoid and 12% to Rastrigin on average. The tenth
additional hit was on Ackley at D = 40.

At D = 40 feedback raised median Rosenbrock error from 18.10 to 23.47.
At both D = 20 and D = 40 feedback hit only Sphere and Ackley targets.
The strongest evidence for feedback here is specific to D = 10.
Retain a fixed schedule as a control, particularly for larger problems.
These results do not isolate the feedback rule from its realised share
or the frequency of local restarts.

## Protocol

Keep the [previous PSO and Simplex settings](pso-local.md). Every run
gets 200,000 objective evaluations, including the initial 20 particles.
The first swarm phase starts from that population. The swarm retains
its MT19937 stream, global guide, reflection, fixed inertia and collapse
restart. Each local block starts a fresh GAUL double simplex around the
incumbent. The radius starts at 0.1 and halves after an unsuccessful
block down to 1e-10. This couples the block length to both the number
of restarts and the rate of radius adaptation.

Use Sphere, Rosenbrock, Rastrigin, Ackley, rotated ellipsoid and shifted
rotated Rastrigin. At each of 5, 10, 20 and 40 dimensions, compare
400, 1,000, 2,000, 4,000, 8,000 and 20,000 calls per Simplex invocation.
A fixed 20% share gives 100, 40, 20, 10, 5 and 2 such invocations.
A block is the maximum number of scored points including initial vertices.

1. Screen the six lengths using seeds 30–39. Rank final errors within
   each function, dimension and seed, averaging tied ranks. Choose the
   lowest mean rank over 60 cases per dimension. Prefer the smaller
   block on a tie. These seeds include previous experiments.
2. On seeds 60–79 run all six fixed lengths again. Also test PSO alone
   with the same collapse restart and the selected length with feedback.
   Freeze selection before measuring these seeds.
3. On those same test cases add constant 10% and 50% controls at the
   selected length. These distinguish a change of share from feedback.
   The final fixed cycle is shortened proportionally if needed. At D = 10
   the 8,000-call controls at 10% and 50% end with a 4,000-call block.

### Feedback rule

Begin with four swarm blocks followed by one Simplex block. Record the
incumbent errors A at the start, B before refinement and C after refinement.
In the first cycle A is the initial population's best score and the swarm
cost includes initialisation. Let L(x) = ln(max(x, 1e-30)). For k swarm
blocks in this cycle compare (L(A) − L(B)) / k with L(B) − L(C).
All blocks have the same size, so this compares progress per evaluation.

* If Simplex made more progress, use one swarm block before refinement
  in the next cycle (50% local).
* If PSO made more progress, use nine swarm blocks (10% local).
* If equal, return to four swarm blocks (20% local).

Only start full adaptive cycles. Spend any remaining calls on the swarm.
The realised share can therefore differ from the requested cycle share.
The rule sees no future scores. It uses just the last cycle, and
improvements below the log floor do not affect its decision. Target
hits use error ≤ 1e-6 and do not terminate a run.

## Reproduction

Build the [standalone target](pso.md) and run from the repository root.
Use a fresh output directory. The archive used GCC Release on WSL2 with
independent workers. The comparisons concern evaluations, not wall time.

```sh
python3 -B tests/pso/allocation.py build/swarm/pso_study build/allocation --jobs 10
python3 -B tests/pso/allocation.py build/swarm/pso_study build/allocation --jobs 10 --holdout
python3 -B tests/pso/allocation.py build/swarm/pso_study build/allocation --jobs 8 --controls
python3 -B tests/pso/allocation_report.py build/allocation --summary build/allocation/summary.csv
python3 -B tests/pso/allocation_report.py docs/pso/allocation
```

The [screen](pso/allocation/screen.csv.gz), [holdout](pso/allocation/holdout.csv.gz)
and [additional controls](pso/allocation/controls.csv.gz) contain 1,440,
3,840 and 960 runs respectively. The verifier checks coverage, scores,
initialisation, budgets, first-hit phases and all feedback decisions.
The trace field stores k, A, B and C for each completed cycle. The
240 overlapping 400- and 2,000-call cases at D = 10 and 20 must match
the earlier Simplex archive. The final command verifies the archived
[summary](pso/allocation/summary.csv) without rerunning the solvers.

Each summary row covers 20 test seeds. The screen rank is the mean
over all six functions for that dimension and length. The fixed_rank
column compares the six fixed lengths and mean_rank uses all ten test
alternatives per case. Wins and losses compare strict errors
with the selected length at 20%. Ties are the remaining cases.
The same six functions recur throughout. Unseen seeds test repeatability
within these families and do not establish an optimum for other problems.
