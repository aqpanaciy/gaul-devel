# PSO starting order on unseen seeds

The previous hit advantage of starting with Simplex did not hold across
the suite. On fresh seeds the full combination reached 400/900 targets
with Simplex first and 404/900 with Hill first. In both 20D and 40D
Simplex first gained only one hit per 300 cases. Neither order reliably
improved hit counts over fixed alternation in those dimensions.

For an early stopping experiment, try Hill first. It reached the target
earlier in 84 of the 97 shared successes in 40D. Keep both orders and
the simpler controls when comparing final quality at a fixed budget.
The [larger budget study](pso-million.md) continues these comparisons
to 500,000 and one million calls in 20D and 40D.

## Target attainment

S starts with Simplex and H with Hill Climbing. Each column counts hits
out of 300. The last two columns compare the two full configurations.
The interval is a paired 95% bootstrap interval for S minus H in hits.

| Dimension | Full S | Full H | Fixed S | Fixed H | S only / H only | Difference [interval] |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 20D | 101 | 100 | 101 | 100 | 1 / 0 | +1 [0, 3] |
| 40D | 99 | 98 | 100 | 100 | 2 / 1 | +1 [-2, 5] |
| 10D | 200 | 206 | 176 | 172 | 14 / 20 | -6 [-16, 4] |

The 20D difference was a single Rastrigin hit. The 40D differences
were all on Ackley. Sparse disagreements cannot establish equivalence.
The apparent suite-wide advantage over fixed alternation comes from
10D. There the paired gain was 24 hits [16, 32] for S and 34 [23, 45]
for H. The rotated ellipsoid accounted for 26 and 24 extra hits
respectively. This reproduces the earlier 10D improvement on new seeds.

### Hits by function for the full combination

Each cell gives S / H out of 50 per order.

| Function | 20D | 40D | 10D |
| --- | ---: | ---: | ---: |
| Sphere | 50 / 50 | 50 / 50 | 50 / 50 |
| Rosenbrock | 0 / 0 | 0 / 0 | 41 / 41 |
| Rastrigin | 1 / 0 | 0 / 0 | 33 / 41 |
| Ackley | 50 / 50 | 49 / 48 | 50 / 50 |
| Rotated ellipsoid | 0 / 0 | 0 / 0 | 26 / 24 |
| Shifted rotated Rastrigin | 0 / 0 | 0 / 0 | 0 / 0 |

## First hit and final error

Among shared successes, count the policy that used fewer evaluations
to reach the target. For final error, compare all pairs after flooring
errors at 1e-6 to avoid rewarding extra precision after success.

| Dimension | Shared hits | Earlier S / H / tied | Lower final error S / H / tied |
| --- | ---: | ---: | ---: |
| 20D | 100 | 15 / 37 / 48 | 91 / 102 / 107 |
| 40D | 97 | 13 / 84 / 0 | 93 / 110 / 97 |
| 10D | 186 | 31 / 54 / 101 | 42 / 47 / 211 |

In 40D, H was earlier on all 50 Sphere cases and on 34 of the 47 shared
Ackley hits. Median calls on these paired subsets were 13,084.5 for S
versus 9,209.5 for H on Sphere and 113,650 versus 95,566 on Ackley.
Fixed alternation also favoured H in 40D by 82 earlier hits to 18.
The starting order alone can therefore explain much of this pattern.

The full combination often reduced residual error against matched
alternation even when the hit count did not improve. In 20D, S won
140 pairs and lost 49, while H won 148 and lost 45. In 40D the counts
were 141 / 60 for S and 145 / 57 for H. Results depend on the measure.
For example, H had lower error in 38 of 50 paired 40D Rosenbrock runs,
yet S had the lower median error across seeds (5.804 versus 11.64).
Neither order reached the target there.

## Protocol

Freeze the [joint study](pso-joint.md) settings before collecting results.
Use seeds 80 through 129. Previous archived PSO studies used seeds 0
through 79. This is a new sample of initial conditions for the same six
functions, dimensions and implementations. It does not test transfer to
other problems.

* Compare the full combination starting with Simplex (S) or Hill
  Climbing (H). Both use budget feedback, adaptive solver choice and
  Simplex Rebase. Only the initial order differs. The second local block
  tries the other solver, then feedback takes over.
* Match each order with its own control using fixed 20% allocation,
  strict alternation and a fresh Simplex each time. This comparison
  measures the combined effect of all three changes.
* Use the selected 20-particle profile with reflection, a global guide
  and partial restart on collapse. Keep blocks of 2,000 evaluations and
  spend 200,000 calls including initialisation per run. Each seed gives
  the same starting swarm across policies for a given dimension.
* Each dimension contributes 300 paired cases. The four policies cost
  3,600 runs or 720 million calls. The archive uses GCC 15.2 Release on
  Ubuntu under WSL. No time limit or elapsed-time comparison applies.

The primary outcome is the number of final errors at most 1e-6 in 20D
and 40D separately. Include 10D for comparison. Estimate uncertainty in
the paired hit difference by drawing 50 seeds with replacement 10,000
times with Python's Random(1852). Each draw keeps all six functions and
both policies together. Report the 2.5th and 97.5th percentiles in hits
per 300 cases. These intervals describe variation over seeds on this
suite. Very few discordant pairs make the estimates imprecise.

Secondary outcomes compare final errors with all hits treated as tied,
and compare the evaluations to first hit among cases where both policies
succeed. The latter excludes failures and cannot measure overall cost
to reach the target.

## Reproduction

Run in a fresh build and output directory from the repository root.

```sh
cmake -S tests/pso -B build/swarm -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/swarm --target pso_study
ctest --test-dir build/swarm -R '^pso_' --output-on-failure
python3 -B tests/pso/validation.py build/swarm/pso_study build/validation --jobs 10
python3 -B tests/pso/validation_report.py build/validation --summary build/validation/summary.csv
python3 -B tests/pso/validation_report.py docs/pso/validation
```

The last command checks the [runs](pso/validation/runs.csv.gz) and
regenerates the [summary](pso/validation/summary.csv) in memory. It checks
coverage, matching initial scores and the joint study invariants for
each trace, including solver decisions, Simplex starts, budgets, first
hit phase, bounds and final objective values. The smoke test replays
the two adaptive orders and cross-checks both fixed controls against
the earlier switching driver at the two seed limits.

In the summary, feedback and alternate identify the full and control
policies. The suffix identifies the starting solver. Positive differences,
wins and earlier hits favour the first policy. Median errors apply only
to individual functions. Intervals apply only to whole dimensions.

A separate GCC Release build reproduced all fields, including traces,
for the 144 runs at seeds 80 and 129 across all four policies, three
dimensions and six functions.
