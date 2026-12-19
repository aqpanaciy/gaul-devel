# GAUL Benchmark Suite statistics

Profile research, 73 configurations, seeds 185400 through 185499, 100000 calls per trial.
Source 0009630e4e49c4bc4c9d8e85d54db41b151484b9, GNU 15.2.0 Release (-O3 -DNDEBUG), Linux-6.18.58.1-microsoft-standard-WSL2-x86_64-with-glibc2.43, x86_64.
Of 7300 trials, 7000 completed. Excluded outcomes resource (300).
Run IDs and failure reasons remain in the compact input. Only completed fixed-budget runs enter quality and worker timing estimates.

## Concurrent quality trials

Up to 10 separate single-threaded workers ran at once. Timing samples are retained for diagnosis only. Elapsed times are excluded from paired comparisons.

## Target attainment

Binary targets are scores. Real targets are upper bounds on absolute error. Intervals use Wilson 95%. Hit costs use successful trials only. ERT charges misses at actual calls. A dash indicates missing data.

| Task | Size | Method | Target | Hits / valid | Rate [95%] | Median hit | ERT |
| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: |
| onemax | 32 | ga | 32 | 100 / 100 | 1.000 [0.963, 1.000] | 1292 | 1313.92 |
| onemax | 64 | ga | 64 | 100 / 100 | 1.000 [0.963, 1.000] | 2768 | 3062.8 |
| onemax | 128 | ga | 128 | 100 / 100 | 1.000 [0.963, 1.000] | 9599.5 | 9953.64 |
| onemax | 256 | ga | 256 | 100 / 100 | 1.000 [0.963, 1.000] | 27265 | 29328.5 |
| leadingones | 32 | ga | 32 | 100 / 100 | 1.000 [0.963, 1.000] | 6651.5 | 7139.54 |
| leadingones | 64 | ga | 64 | 100 / 100 | 1.000 [0.963, 1.000] | 46362.5 | 46000.5 |
| leadingones | 128 | ga | 128 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| leadingones | 256 | ga | 256 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| royalroad8 | 32 | ga | 32 | 59 / 100 | 0.590 [0.492, 0.681] | 1703 | 72574.5 |
| royalroad8 | 64 | ga | 64 | 4 / 100 | 0.040 [0.016, 0.098] | 2766.5 | 2.403e+06 |
| royalroad8 | 128 | ga | 128 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| royalroad8 | 256 | ga | 256 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| trap5 | 30 | ga | 30 | 34 / 100 | 0.340 [0.255, 0.437] | 1823 | 196006 |
| trap5 | 65 | ga | 65 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| trap5 | 130 | ga | 130 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| trap5 | 255 | ga | 255 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| sphere | 2 | ga | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 261 | 277.78 |
| sphere | 2 | ga | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 1065 | 978.09 |
| sphere | 2 | ga | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 1745.5 | 1719.45 |
| sphere | 2 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 253 | 428.26 |
| sphere | 2 | de | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 2099 | 1904.05 |
| sphere | 2 | de | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 3353.5 | 3296.69 |
| sphere | 2 | pso | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 231 | 267.66 |
| sphere | 2 | pso | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 1669 | 1547.24 |
| sphere | 2 | pso | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 3433 | 3339.34 |
| sphere | 5 | ga | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 1834.5 | 1789.73 |
| sphere | 5 | ga | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 3146.5 | 3112.97 |
| sphere | 5 | ga | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 4490 | 4449.87 |
| sphere | 5 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 6190.5 | 6060.6 |
| sphere | 5 | de | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 10546.5 | 10512.1 |
| sphere | 5 | de | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 15013.5 | 14980.5 |
| sphere | 5 | pso | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 1852 | 1797.45 |
| sphere | 5 | pso | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 4068.5 | 4032.03 |
| sphere | 5 | pso | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 6390 | 6418.79 |
| sphere | 10 | ga | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 3713 | 3688.85 |
| sphere | 10 | ga | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 5834.5 | 5814.14 |
| sphere | 10 | ga | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 7957.5 | 7960.25 |
| sphere | 10 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 28697.5 | 28441.8 |
| sphere | 10 | de | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 45314.5 | 45044.6 |
| sphere | 10 | de | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 61629.5 | 61482.9 |
| sphere | 10 | pso | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 3822.5 | 3849.67 |
| sphere | 10 | pso | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 7053.5 | 7086.35 |
| sphere | 10 | pso | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 10509.5 | 10498.8 |
| sphere | 20 | ga | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 6901.5 | 6882.27 |
| sphere | 20 | ga | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 10449.5 | 10410.8 |
| sphere | 20 | ga | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 14026.5 | 14041.3 |
| sphere | 20 | de | 1e-2 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| sphere | 20 | de | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| sphere | 20 | de | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| sphere | 20 | pso | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 7688.5 | 7742.71 |
| sphere | 20 | pso | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 13068.5 | 13083.5 |
| sphere | 20 | pso | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 18430 | 18463.7 |
| rosenbrock | 2 | ga | 1e-2 | 43 / 100 | 0.430 [0.337, 0.528] | 1056 | 133744 |
| rosenbrock | 2 | ga | 1e-4 | 5 / 100 | 0.050 [0.022, 0.112] | 2917 | 1.90283e+06 |
| rosenbrock | 2 | ga | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 2 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 3409 | 3201.87 |
| rosenbrock | 2 | de | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 5420.5 | 5490.02 |
| rosenbrock | 2 | de | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 7003.5 | 7030.58 |
| rosenbrock | 2 | pso | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 1550.5 | 1547.71 |
| rosenbrock | 2 | pso | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 4239.5 | 4216.63 |
| rosenbrock | 2 | pso | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 7916.5 | 7866.59 |
| rosenbrock | 5 | ga | 1e-2 | 1 / 100 | 0.010 [0.002, 0.054] | 4968 | 9.90497e+06 |
| rosenbrock | 5 | ga | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 5 | ga | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 5 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 20012.5 | 20139 |
| rosenbrock | 5 | de | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 26333.5 | 26426.5 |
| rosenbrock | 5 | de | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 33149.5 | 33153.7 |
| rosenbrock | 5 | pso | 1e-2 | 88 / 100 | 0.880 [0.802, 0.930] | 79114.5 | 89861.8 |
| rosenbrock | 5 | pso | 1e-4 | 1 / 100 | 0.010 [0.002, 0.054] | 88362 | 9.98836e+06 |
| rosenbrock | 5 | pso | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 10 | ga | 1e-2 | 1 / 100 | 0.010 [0.002, 0.054] | 29009 | 9.92901e+06 |
| rosenbrock | 10 | ga | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 10 | ga | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 10 | de | 1e-2 | 90 / 100 | 0.900 [0.826, 0.945] | 96037 | 106431 |
| rosenbrock | 10 | de | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 10 | de | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 10 | pso | 1e-2 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 10 | pso | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 10 | pso | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 20 | ga | 1e-2 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 20 | ga | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 20 | ga | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 20 | de | 1e-2 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 20 | de | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 20 | de | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 20 | pso | 1e-2 | 2 / 100 | 0.020 [0.006, 0.070] | 69464 | 4.96946e+06 |
| rosenbrock | 20 | pso | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rosenbrock | 20 | pso | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 2 | ga | 1e-2 | 99 / 100 | 0.990 [0.946, 0.998] | 1850 | 3463.51 |
| rastrigin | 2 | ga | 1e-4 | 97 / 100 | 0.970 [0.915, 0.990] | 2708 | 11947.4 |
| rastrigin | 2 | ga | 1e-6 | 84 / 100 | 0.840 [0.756, 0.899] | 3317 | 26278 |
| rastrigin | 2 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 5049.5 | 4664.77 |
| rastrigin | 2 | de | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 6676.5 | 6744.03 |
| rastrigin | 2 | de | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 7953.5 | 7965.36 |
| rastrigin | 2 | pso | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 1999.5 | 1921.55 |
| rastrigin | 2 | pso | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 3798.5 | 3839.18 |
| rastrigin | 2 | pso | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 5828 | 5752.28 |
| rastrigin | 5 | ga | 1e-2 | 79 / 100 | 0.790 [0.700, 0.858] | 5857 | 40056.8 |
| rastrigin | 5 | ga | 1e-4 | 60 / 100 | 0.600 [0.502, 0.691] | 6745.5 | 89679.4 |
| rastrigin | 5 | ga | 1e-6 | 43 / 100 | 0.430 [0.337, 0.528] | 7544 | 141885 |
| rastrigin | 5 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 70029.5 | 70942 |
| rastrigin | 5 | de | 1e-4 | 99 / 100 | 0.990 [0.946, 0.998] | 74343 | 76149.7 |
| rastrigin | 5 | de | 1e-6 | 97 / 100 | 0.970 [0.915, 0.990] | 78638 | 82023.4 |
| rastrigin | 5 | pso | 1e-2 | 82 / 100 | 0.820 [0.733, 0.883] | 11511 | 35671.5 |
| rastrigin | 5 | pso | 1e-4 | 82 / 100 | 0.820 [0.733, 0.883] | 14745.5 | 38528.1 |
| rastrigin | 5 | pso | 1e-6 | 82 / 100 | 0.820 [0.733, 0.883] | 17134.5 | 41084.7 |
| rastrigin | 10 | ga | 1e-2 | 29 / 100 | 0.290 [0.210, 0.385] | 14350 | 271819 |
| rastrigin | 10 | ga | 1e-4 | 13 / 100 | 0.130 [0.078, 0.210] | 11622 | 681095 |
| rastrigin | 10 | ga | 1e-6 | 12 / 100 | 0.120 [0.070, 0.198] | 13942.5 | 747300 |
| rastrigin | 10 | de | 1e-2 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 10 | de | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 10 | de | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 10 | pso | 1e-2 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 10 | pso | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 10 | pso | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 20 | ga | 1e-2 | 5 / 100 | 0.050 [0.022, 0.112] | 34486 | 1.93507e+06 |
| rastrigin | 20 | ga | 1e-4 | 2 / 100 | 0.020 [0.006, 0.070] | 62326.5 | 4.96233e+06 |
| rastrigin | 20 | ga | 1e-6 | 1 / 100 | 0.010 [0.002, 0.054] | 38477 | 9.93848e+06 |
| rastrigin | 20 | de | 1e-2 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 20 | de | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 20 | de | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 20 | pso | 1e-2 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 20 | pso | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| rastrigin | 20 | pso | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| ackley | 2 | ga | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 1922 | 1906.08 |
| ackley | 2 | ga | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 3175.5 | 3177.06 |
| ackley | 2 | ga | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 4474.5 | 4489.29 |
| ackley | 2 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 3829.5 | 3837.96 |
| ackley | 2 | de | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 6323 | 6320.17 |
| ackley | 2 | de | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 8966.5 | 8905 |
| ackley | 2 | pso | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 3835 | 3843.28 |
| ackley | 2 | pso | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 7634 | 7573.47 |
| ackley | 2 | pso | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 11583.5 | 11579.6 |
| ackley | 5 | ga | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 4500 | 4440.36 |
| ackley | 5 | ga | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 7038 | 7048.76 |
| ackley | 5 | ga | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 9638.5 | 9637.89 |
| ackley | 5 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 16212 | 16268.3 |
| ackley | 5 | de | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 25003 | 25024.4 |
| ackley | 5 | de | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 33984.5 | 33936.3 |
| ackley | 5 | pso | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 6638 | 6630.25 |
| ackley | 5 | pso | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 11748 | 11663.7 |
| ackley | 5 | pso | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 16791 | 16883.4 |
| ackley | 10 | ga | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 7725 | 7705.48 |
| ackley | 10 | ga | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 12069.5 | 12027.1 |
| ackley | 10 | ga | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 16314.5 | 16312 |
| ackley | 10 | de | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 64917.5 | 65014 |
| ackley | 10 | de | 1e-4 | 87 / 100 | 0.870 [0.790, 0.922] | 97265 | 112097 |
| ackley | 10 | de | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| ackley | 10 | pso | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 10393 | 10421 |
| ackley | 10 | pso | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 17345 | 17220.2 |
| ackley | 10 | pso | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 24305 | 24302.5 |
| ackley | 20 | ga | 1e-2 | 100 / 100 | 1.000 [0.963, 1.000] | 13032 | 13041.1 |
| ackley | 20 | ga | 1e-4 | 100 / 100 | 1.000 [0.963, 1.000] | 20077 | 20099.5 |
| ackley | 20 | ga | 1e-6 | 100 / 100 | 1.000 [0.963, 1.000] | 27277.5 | 27284.9 |
| ackley | 20 | de | 1e-2 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| ackley | 20 | de | 1e-4 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| ackley | 20 | de | 1e-6 | 0 / 100 | 0.000 [0.000, 0.037] | — | not reached |
| ackley | 20 | pso | 1e-2 | 98 / 100 | 0.980 [0.930, 0.994] | 17776.5 | 19995.5 |
| ackley | 20 | pso | 1e-4 | 98 / 100 | 0.980 [0.930, 0.994] | 28643 | 30835.1 |
| ackley | 20 | pso | 1e-6 | 98 / 100 | 0.980 [0.930, 0.994] | 39491 | 41643.7 |

## Front quality

Medians at the final budget. The last completed population can precede the final archive. See distributions.csv for survivor calls, coverage, segment Spread, errors, diversity, sample SD and ranges.

| Task | Method | Valid / total | Set | HV | GD | IGD | Covered |
| --- | --- | ---: | --- | ---: | ---: | ---: | ---: |
| zdt1 | best_set | 100 / 100 | archive | 0.862649 | 1.65041e-06 | 0.011864 | 1 |
| zdt1 | best_set | 100 / 100 | survivors | 0.584999 | 1.65816e-07 | 0.208454 | 1 |
| zdt1 | pareto_set | 0 / 100 | archive | — | — | — | — |
| zdt1 | pareto_set | 0 / 100 | survivors | — | — | — | — |
| zdt1 | nsga2 | 100 / 100 | archive | 0.876478 | 0.00010391 | 0.000111769 | 1 |
| zdt1 | nsga2 | 100 / 100 | survivors | 0.870619 | 8.68438e-05 | 0.00476898 | 1 |
| zdt2 | best_set | 100 / 100 | archive | 0.431074 | 6.32088e-06 | 0.0706871 | 1 |
| zdt2 | best_set | 100 / 100 | survivors | 0.233704 | 1.44607e-06 | 0.313301 | 1 |
| zdt2 | pareto_set | 0 / 100 | archive | — | — | — | — |
| zdt2 | pareto_set | 0 / 100 | survivors | — | — | — | — |
| zdt2 | nsga2 | 100 / 100 | archive | 0.543141 | 0.000105048 | 0.000129633 | 1 |
| zdt2 | nsga2 | 100 / 100 | survivors | 0.537319 | 0.000103409 | 0.00485487 | 1 |
| zdt3 | best_set | 100 / 100 | archive | 1.14764 | 1.3308e-05 | 0.120013 | 3 |
| zdt3 | best_set | 100 / 100 | survivors | 0.519524 | 0.0017011 | 0.489319 | 1 |
| zdt3 | pareto_set | 0 / 100 | archive | — | — | — | — |
| zdt3 | pareto_set | 0 / 100 | survivors | — | — | — | — |
| zdt3 | nsga2 | 100 / 100 | archive | 1.33159 | 5.68569e-05 | 0.000124265 | 5 |
| zdt3 | nsga2 | 100 / 100 | survivors | 1.32875 | 5.13158e-05 | 0.00535717 | 5 |

## Paired effects

Median paired gains use 10000 bootstrap samples with seed 185301. Higher HV and lower errors, costs and IGD favor the alternative. Each pair has the same instance, seed and initial population hash. First-hit comparisons require both methods to succeed. A signal requires the whole percentile 95% interval beyond the practical threshold. Use 10% of baseline median cost, 10% of baseline median error with a floor of one bit or 1e-6 for real objectives, and 0.0001 for HV and IGD. Treat these as exploratory screens and confirm independently. See effects.csv for every pair including inconclusive comparisons.

| Task | Size | Baseline | Alternative | Metric | Pairs | Gain [95%] |
| --- | ---: | --- | --- | --- | ---: | ---: |
| sphere | 2 | ga | de | first_hit | 100 | -1630 [-1738.5, -1512] |
| sphere | 2 | ga | pso | first_hit | 100 | -1653 [-1777.5, -1549] |
| sphere | 5 | ga | de | first_hit | 100 | -10565 [-10750.5, -10400] |
| sphere | 5 | ga | pso | first_hit | 100 | -1889.5 [-2037.5, -1833] |
| sphere | 5 | de | pso | first_hit | 100 | 8532 [8393, 8732] |
| sphere | 10 | ga | de | first_hit | 100 | -53647.5 [-54043, -53284.5] |
| sphere | 10 | ga | pso | first_hit | 100 | -2494.5 [-2731, -2356] |
| sphere | 10 | de | pso | first_hit | 100 | 51182 [50661, 51530] |
| sphere | 20 | ga | de | error | 100 | -0.67292 [-0.715199, -0.640042] |
| sphere | 20 | ga | pso | first_hit | 100 | -4306.5 [-4680, -4102] |
| sphere | 20 | de | pso | error | 100 | 0.67292 [0.640042, 0.715199] |
| rosenbrock | 2 | ga | de | error | 100 | 0.0152694 [0.0077224, 0.0194362] |
| rosenbrock | 2 | ga | pso | error | 100 | 0.0152694 [0.0077224, 0.0194362] |
| rosenbrock | 5 | ga | de | error | 100 | 1.17257 [1.02091, 1.27769] |
| rosenbrock | 5 | ga | pso | error | 100 | 1.1126 [0.968285, 1.25026] |
| rosenbrock | 5 | de | pso | error | 100 | -0.00484363 [-0.00561381, -0.0042377] |
| rosenbrock | 10 | ga | de | error | 100 | 6.22895 [6.05877, 6.31823] |
| rosenbrock | 10 | ga | pso | error | 100 | 5.77974 [5.44437, 5.95552] |
| rosenbrock | 10 | de | pso | error | 100 | -0.298115 [-0.335742, -0.257819] |
| rosenbrock | 20 | ga | de | error | 100 | -465.039 [-512.289, -437.776] |
| rosenbrock | 20 | ga | pso | error | 100 | 7.27682 [6.45616, 10.2005] |
| rosenbrock | 20 | de | pso | error | 100 | 482.062 [458.794, 525.279] |
| rastrigin | 2 | ga | de | first_hit | 84 | -4777.5 [-4987.5, -4451.5] |
| rastrigin | 2 | ga | pso | first_hit | 84 | -2532 [-2706, -2259] |
| rastrigin | 2 | de | pso | first_hit | 100 | 2153 [2023, 2320.5] |
| rastrigin | 5 | ga | de | first_hit | 40 | -71755.5 [-73056.5, -69391] |
| rastrigin | 5 | ga | pso | first_hit | 35 | -8772 [-14178, -5986] |
| rastrigin | 5 | de | pso | first_hit | 80 | 61750 [58410, 64432.5] |
| rastrigin | 10 | ga | de | error | 100 | -30.0148 [-31.6031, -28.7747] |
| rastrigin | 10 | ga | pso | error | 100 | -2.98472 [-3.62849, -2.28464] |
| rastrigin | 10 | de | pso | error | 100 | 26.5682 [25.1707, 27.7666] |
| rastrigin | 20 | ga | de | error | 100 | -148.753 [-151.176, -146.245] |
| rastrigin | 20 | ga | pso | error | 100 | -18.9034 [-19.8992, -15.4217] |
| rastrigin | 20 | de | pso | error | 100 | 130.995 [126.094, 132.58] |
| ackley | 2 | ga | de | first_hit | 100 | -4453 [-4577.5, -4393] |
| ackley | 2 | ga | pso | first_hit | 100 | -7109 [-7255, -6958] |
| ackley | 2 | de | pso | first_hit | 100 | -2649 [-2907, -2462.5] |
| ackley | 5 | ga | de | first_hit | 100 | -24321.5 [-24501.5, -24071] |
| ackley | 5 | ga | pso | first_hit | 100 | -7323 [-7448.5, -7081] |
| ackley | 5 | de | pso | first_hit | 100 | 16976 [16765, 17280] |
| ackley | 10 | ga | de | error | 100 | -7.21045e-05 [-7.77732e-05, -6.66499e-05] |
| ackley | 10 | ga | pso | first_hit | 100 | -7909 [-8157.5, -7707.5] |
| ackley | 10 | de | pso | error | 100 | 7.21045e-05 [6.66499e-05, 7.77732e-05] |
| ackley | 20 | ga | de | error | 100 | -6.77019 [-6.91882, -6.62464] |
| ackley | 20 | ga | pso | first_hit | 98 | -12258.5 [-12499, -11937] |
| ackley | 20 | de | pso | error | 100 | 6.77019 [6.62464, 6.91882] |
| zdt1 | 30 | best_set | nsga2 | archive_igd | 100 | 0.0117488 [0.0108518, 0.0134258] |
| zdt1 | 30 | best_set | nsga2 | archive_hv | 100 | 0.0138318 [0.0131285, 0.0157704] |
| zdt1 | 30 | best_set | nsga2 | survivors_igd | 100 | 0.203643 [0.203564, 0.203705] |
| zdt1 | 30 | best_set | nsga2 | survivors_hv | 100 | 0.285636 [0.285583, 0.285733] |
| zdt2 | 30 | best_set | nsga2 | archive_igd | 100 | 0.0705403 [0.0550424, 0.11994] |
| zdt2 | 30 | best_set | nsga2 | archive_hv | 100 | 0.112046 [0.0869696, 0.166108] |
| zdt2 | 30 | best_set | nsga2 | survivors_igd | 100 | 0.308576 [0.277793, 0.339199] |
| zdt2 | 30 | best_set | nsga2 | survivors_hv | 100 | 0.303716 [0.278561, 0.325325] |
| zdt3 | 30 | best_set | nsga2 | archive_igd | 100 | 0.119894 [0.108025, 0.126395] |
| zdt3 | 30 | best_set | nsga2 | archive_hv | 100 | 0.183991 [0.160234, 0.196674] |
| zdt3 | 30 | best_set | nsga2 | survivors_igd | 100 | 0.483983 [0.470337, 0.497652] |
| zdt3 | 30 | best_set | nsga2 | survivors_hv | 100 | 0.809183 [0.789921, 0.828481] |

## Replay

From the repository root, use a fresh destination and the saved input directory.

```sh
python3 -B benchmarks/report.py INPUT OUTPUT
```
