# GAUL 0.1852-0 candidate baseline

Use this series for the 0.1853 handoff. The measured source is
`c44955090d5f001613206cb5c8526f1191761594`. The measurement tools
accompany the results and are copied onto that revision for replay.
Keep the [original pilot](benchmark-baseline-0.1852.md) at `2783a1c`
separate. Recheck the diff against the measured SHA before tagging and
repeat affected measurements if the library, examples or build inputs change.

## Scope and reproducibility

The [configuration](benchmark/0.1852-0/config.json) uses the 43 primary
pilot configurations, one warm-up per configuration (185199), ten seeds
185200 through 185209 and at most 100000 calls each. Version
`release-1852-v1` records the [environment and input hashes](benchmark/0.1852-0/manifest.json),
including the new bounds header. Only Polynomial GA, MOGA and SA changed
their operators. All three now use built-in seeding and periodic repair
on [0,2]. The historical `_range` diagnostics are excluded. As before,
MOGA measures the first block and DE restarts each strategy independently.

Two fresh Linux GCC Release builds in WSL reproduced every deterministic
field of all 430 [runs](benchmark/0.1852-0/runs.csv). Both traces contained
34015 identical records, including scores and genomes. All 6454718 calls
in each series returned finite scores. There were 134 target hits,
276 native limits and 20 budget stops (Royal Road steady state and
Polynomial GA). See the [per-configuration statistics](benchmark/0.1852-0/summary.csv)
for Wilson intervals, ERT, diversity and dispersion. Timing includes
instrumentation as in the pilot. Summed measured time was 14.69 s and
16.47 s. These ten seeds establish no performance threshold.

The two manifests differ only in library SHA-256. Both binaries embed
absolute source paths. Rebuilding the second with GCC
`-fmacro-prefix-map=SECOND_SOURCE_ROOT=FIRST_SOURCE_ROOT` produced a
byte-identical installed library. The comparison excludes elapsed time
and checks every recorded champion independently.

## Comparison with step 8.1

All 400 runs outside the corrected examples retained their deterministic
fields and incumbent traces. The old 30 invalid runs contained 50990
nonfinite calls. The new 30 runs used the same 1461010 calls with zero
nonfinite results. Error is the lowest observed Polynomial cost.

| Example | Calls per seed | Hits at 1e-2 | Hits at 1e-4 | Hits at 1e-6 | Median error |
| --- | ---: | ---: | ---: | ---: | ---: |
| GA | 100000 | 10 | 2 | 0 | 4.362e-4 |
| MOGA | 36100 | 10 | 1 | 0 | 7.551e-4 |
| SA | 10001 | 10 | 3 | 0 | 1.848e-4 |

The old single-wrap diagnostics agreed with 29 of 30 corrected traces.
For GA seed 185209 a step left coordinate A at 2.0649187200393646 after
one wrap. The additional wrap produced 0.064918720039364608. Separate
temporary clients reproduced all 147 historical and 142 corrected records.
The 1e-2 hit moved from call 1330 to 1102. The 1e-4 hit stayed at 90545.
The final error changed from 3.1520622e-5 to 3.1546827e-5. This is a
bounds correction. The data do not establish an optimisation advantage.

## Controls

Both [OneMax trajectories](benchmark/0.1852-0/controls.csv) matched
v0.1851-0 over all 101 generations at seed 12345678. Both S-Lang 2.3.3
traces matched the 2001-point references. All 16 S-Lang build regressions
passed including both Simplex and both MOGA outputs. The two GCC default
builds and the S-Lang build each had five expected optional CTest skips.

All 12 [stdout hashes](benchmark/0.1852-0/stdout.json) matched across
Linux and repeated MSVC x86/x64 and MinGW-w64 x64 controls after LF
normalization. Windows used step 9.2 binaries from `82b0c3c`. The only
changes through `c449550` were documentation and replay probes. Printed
precision limits this check. Only the three corrected programs changed
stdout relative to the pilot. The full measurement series ran on Linux.

## Replay

Verify the ZIP against [archive.sha256](benchmark/0.1852-0/archive.sha256)
from its parent directory. Set REF to the absolute extracted path and
PILOT to the separate verified 8.1 extraction. Start in the repository
on Linux. Use a fresh directory per build and the tools from the ZIP.

```sh
(cd "$REF" && sha256sum -c SHA256SUMS)
(cd "$PILOT" && sha256sum -c SHA256SUMS)
tmp=$(mktemp -d)
git archive c44955090d5f001613206cb5c8526f1191761594 | tar -xf - -C "$tmp"
cp -R "$REF/tests/benchmark" "$tmp/tests/"
cd "$tmp"
CC=gcc CXX=g++ python3 ci/verify.py Release --out build/gcc
python3 -B tests/benchmark/pilot.py build/gcc/prefix build/series --release-1852
python3 -B tests/benchmark/summary.py build/series --reference "$REF"
cmp build/series/trace.csv "$REF/trace.csv"
python3 -B tests/benchmark/compare_release.py "$PILOT" build/series
python3 -B "$REF/evidence/drift_check.py" "$PILOT"
```

For a short replay add `--sample` and stop after summary validation.
This reproduced the first seed of all 43 configurations. The default
historical mode also reproduced the first seed of all 46 pilot cases
on the old source and library. Keep the two configurations separate.
The [suite specification](benchmark-suite.md) defines the next milestone.
