# K6 · Detecting core regressions

GAUL library revision `a94294d8415dcc02be593b7d67971f15d7691f15`.
The [private harness](../benchmarks/core/regression/README.md) compares
two independently configured builds with the same versioned controls.
This proof used the same GAUL source on both sides. The fault sites
exist only in generated study sources or existing study workers.
All completed proof bundles are available for [GCC](benchmark/0.1853/core/k6/gcc/result.json)
and [MSVC](benchmark/0.1853/core/k6/msvc/result.json).

## Reference and scope

[Reference v1](../benchmarks/core/regression/reference.json) pins the
input files by SHA-256. It uses three K1 seeds, 100 individuals, three
generations and one sequential process at a time for deterministic
checks. The timed workload has 500 individuals. The older data supply
different parts of the control.

| Source | Check |
|---|---|
| K1 | Final OneMax64 champion and fitness for the three seeds |
| K2 | Coverage of all six survival policies in the archived baseline and the K5 replay matrix |
| K3 | Exact reference counters and phase states, followed by candidate counter and state comparisons |
| K4 | Fixed clean OneMax workload of 3350 evaluations and final ranked population fingerprint |
| K5 | Exact ordered events, including ties, parent and offspring IDs, genomes, objectives and generator snapshots |

The K2 summary identifies policies. Historical timing is never used
as the denominator of a new timing comparison. The detector is a
focused core gate. It does not repeat the complete research matrices
or evaluate search quality. For distributions and quality comparisons
use the [statistics pilot](benchmark-statistics-0.1853.md).

The detector checks Release flags, compiler version, pointer width,
thread count, enabled GAUL features, seeds, schema and input hashes.
The Linux GCC profile includes pthreads and fork support at build time.
All runs use sequential evolution. The MSVC profile disables these
features. A Windows build presented as GCC returned `incompatible`
before comparison. Different toolchains never share operation budgets.

For each seed the control must reproduce the archived K3 counts exactly.
Increasing any tracked operation or payload metric is a regression
against this budget. A decrease is allowed when the recorded semantic
fields match. The detector reports the first affected field per seed.
A deliberate time-for-memory tradeoff needs explicit review. For
trajectories the control must first reproduce K5's stored digest.
Then compare candidate records directly and report the first difference.
No elapsed times enter the deterministic comparison.

## Fault demonstration

Each platform completed 18 clean trajectory pairs across the six
policies and three seeds, then repeated those 18 pairs after the fault
tests. Each clean pass also checked 14 counter phases on each seed.
All deterministic defects were found on all three seeds on both hosts.
A proof verdict of pass requires detecting the intended defects and
accepting the unchanged runs.

| Injected change | Observation on GCC and MSVC |
|---|---|
| One extra ID lookup at the first removal by rank | 100 → 101 searches |
| Repeat each pointer assignment of the first shift | 2475 → 2549 shifts, 592 extra logical bytes on x64 |
| Evaluate the first individual twice | 670 → 671 evaluations, first difference at record 101 |
| Exchange adjacent tied individuals after generation 1 | At seed 12345678, record 977, rank 2, expected ID 272 and observed ID 203. The champion is unchanged. |
| Add 256 dependent sine calls to each fitness evaluation | Same evaluation budget and final fingerprint, confirmed slowdown in both series |

K3 counts the real lookup and pointer writes. The duplicated assignments
use a volatile destination so the compiler cannot discard them. K5
executes an extra callback and uses its actual tie-swap action. K4
uses its clean worker with the additional result consumed by a volatile
sink. The detector never edits measured CSV values to simulate faults.

## Timing decision

One Xeon X5675 host, GCC 15.2 under WSL2 and MSVC 19.52 x64 under
Windows 10. Run separately after compilation. The environment was
shared with the host OS, without CPU isolation. Use a fresh matched
control on the same host. For each of the three seeds perform one
warm-up pair followed by four measured pairs, alternating which build
runs first. Compute the median of the 12 candidate/control ratios.
Votes count repeated measurements, not 12 independent seeds.

| Series | GCC ratio | MSVC ratio |
|---|---:|---:|
| Clean | 1.0001 | 1.0016 |
| Slow, initial | 3.2854 | 3.2974 |
| Slow, confirmation | 3.2819 | 3.3074 |
| Clean replay | 1.0012 | 1.0002 |

Each slow series had 12 of 12 votes. The
[GCC pairs](benchmark/0.1853/core/k6/gcc/timings.csv) and
[MSVC pairs](benchmark/0.1853/core/k6/msvc/timings.csv) retain the
warm-ups, order and all attempts. There were no false alarms in the
clean pilot. This small experiment cannot estimate a general false
alarm rate or the smallest detectable slowdown.

The following thresholds are provisional for demonstrating the detector
in 0.1853. They are separate from the K2 sorting criteria and are not
CI or release gates.

1. Below 1.05, accept the first series. At or above 1.05, retain the
   first series and run a second one with reversed starting order.
2. A series is slow when the median is at least 1.10 and at least
   nine of the twelve pairs reach 1.10. Require two slow series
   for a regression. Any other repeated result is inconclusive.
3. For an inconclusive result, preserve both attempts and repeat in
   a new directory on a dedicated idle machine after all builds finish.
   Record CPU, OS, compiler, flags and any workload interference.
   Do not select the faster run or average incompatible environments.

## Revising the reference

Before changing a budget or threshold, retain the failing report and
identify the source change, operator contract and affected profiles.
Reproduce the difference against the previous library. For deliberate
semantic changes, review the first differing events and historical data
compatibility explicitly. For timing, pilot separate clean and perturbed
series on the target machine and confirm on independent seeds. Specify
the rate of false positives and minimum useful effect before approval.

Publish a new reference version with reviewed inputs, file hashes,
configuration, rationale and reproduction commands. Keep earlier data
readable and rerun the unchanged control, all five faults and the clean
replay. Revisit the operating thresholds before using K6 for 0.1855.
No automatic baseline update is part of this harness.
