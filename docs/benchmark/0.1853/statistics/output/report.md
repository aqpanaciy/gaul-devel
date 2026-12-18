# GAUL Benchmark Suite statistics

Profile pilot, 73 configurations, seeds 185200 through 185209, 100000 calls per trial.
Source f75a886f9cc1ba1449f918cc01581123f2e0bfbc, GNU 15.2.0 Release (-O3 -DNDEBUG), Linux-6.18.58.1-microsoft-standard-WSL2-x86_64-with-glibc2.43, x86_64.
Of 730 trials, 700 completed. Excluded outcomes resource (30).
Run IDs and failure reasons remain in the compact input. Only completed fixed-budget runs enter quality and worker timing estimates.

## Serial cost

Worker time including startup and event output sums to 249.47 s. Total CLI time including analysis and failed attempts is 516.03 s.

Projected seconds use per-cell CLI means on this machine. Extremes sum the observed cell minima and maxima and give scenarios only. Resource failures may make the projection optimistic for a corrected solver.

| Profile | Trials | Mean-based seconds | Min to max scenario |
| --- | ---: | ---: | ---: |
| regression | 410 | 420.0 | 372.2 to 523.8 |
| research | 7300 | 5160.3 | 4598.2 to 6739.9 |

## Target attainment

Binary targets are scores. Real targets are upper bounds on absolute error. Intervals use Wilson 95%. Hit costs use successful trials only. ERT charges misses at actual calls. A dash indicates missing data.

| Task | Size | Method | Target | Hits / valid | Rate [95%] | Median hit | ERT |
| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: |
| onemax | 32 | ga | 32 | 10 / 10 | 1.000 [0.722, 1.000] | 1257 | 1248.1 |
| onemax | 64 | ga | 64 | 10 / 10 | 1.000 [0.722, 1.000] | 2852.5 | 2975.4 |
| onemax | 128 | ga | 128 | 10 / 10 | 1.000 [0.722, 1.000] | 8771.5 | 8726.6 |
| onemax | 256 | ga | 256 | 10 / 10 | 1.000 [0.722, 1.000] | 26600.5 | 27660.1 |
| leadingones | 32 | ga | 32 | 10 / 10 | 1.000 [0.722, 1.000] | 10544.5 | 9725.6 |
| leadingones | 64 | ga | 64 | 10 / 10 | 1.000 [0.722, 1.000] | 49398.5 | 46778.3 |
| leadingones | 128 | ga | 128 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| leadingones | 256 | ga | 256 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| royalroad8 | 32 | ga | 32 | 6 / 10 | 0.600 [0.313, 0.832] | 1529 | 68208.5 |
| royalroad8 | 64 | ga | 64 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| royalroad8 | 128 | ga | 128 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| royalroad8 | 256 | ga | 256 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| trap5 | 30 | ga | 30 | 2 / 10 | 0.200 [0.057, 0.510] | 1888 | 401888 |
| trap5 | 65 | ga | 65 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| trap5 | 130 | ga | 130 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| trap5 | 255 | ga | 255 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| sphere | 2 | ga | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 64.5 | 172.1 |
| sphere | 2 | ga | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 1048.5 | 995.4 |
| sphere | 2 | ga | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 1627.5 | 1636 |
| sphere | 2 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 64.5 | 319.8 |
| sphere | 2 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 1762 | 1600.1 |
| sphere | 2 | de | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 3359.5 | 3210.5 |
| sphere | 2 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 64.5 | 125.9 |
| sphere | 2 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 1650 | 1603 |
| sphere | 2 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 3187.5 | 3259.4 |
| sphere | 5 | ga | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 1850.5 | 1849.7 |
| sphere | 5 | ga | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 3126.5 | 3074 |
| sphere | 5 | ga | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 4491 | 4441.4 |
| sphere | 5 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 6135 | 6080.9 |
| sphere | 5 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 10293 | 10266.9 |
| sphere | 5 | de | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 14879 | 14926.7 |
| sphere | 5 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 1707.5 | 1613.8 |
| sphere | 5 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 4061 | 4088.1 |
| sphere | 5 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 6251 | 6296.4 |
| sphere | 10 | ga | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 3649.5 | 3653.3 |
| sphere | 10 | ga | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 5809 | 5725.5 |
| sphere | 10 | ga | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 7854.5 | 7914.8 |
| sphere | 10 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 27859.5 | 27851.1 |
| sphere | 10 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 45030.5 | 44842.4 |
| sphere | 10 | de | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 61167.5 | 61088.5 |
| sphere | 10 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 3792.5 | 3879.4 |
| sphere | 10 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 7420 | 7240.2 |
| sphere | 10 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 10693.5 | 10490.1 |
| sphere | 20 | ga | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 6910 | 6925.9 |
| sphere | 20 | ga | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 10603 | 10588 |
| sphere | 20 | ga | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 14198 | 14065.4 |
| sphere | 20 | de | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| sphere | 20 | de | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| sphere | 20 | de | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| sphere | 20 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 7973.5 | 7863.6 |
| sphere | 20 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 13252 | 13038.7 |
| sphere | 20 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 18078 | 18205.9 |
| rosenbrock | 2 | ga | 1e-2 | 2 / 10 | 0.200 [0.057, 0.510] | 1260.5 | 401260 |
| rosenbrock | 2 | ga | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 2 | ga | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 2 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 3497 | 3282.2 |
| rosenbrock | 2 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 5522.5 | 5651.7 |
| rosenbrock | 2 | de | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 7152 | 6944 |
| rosenbrock | 2 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 1813 | 1635.8 |
| rosenbrock | 2 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 4321 | 4245.9 |
| rosenbrock | 2 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 6634.5 | 7049 |
| rosenbrock | 5 | ga | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 5 | ga | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 5 | ga | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 5 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 19889 | 20082 |
| rosenbrock | 5 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 27469.5 | 26960.2 |
| rosenbrock | 5 | de | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 34056 | 33144.4 |
| rosenbrock | 5 | pso | 1e-2 | 9 / 10 | 0.900 [0.596, 0.982] | 83833 | 83307.6 |
| rosenbrock | 5 | pso | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 5 | pso | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 10 | ga | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 10 | ga | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 10 | ga | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 10 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 96412 | 95478.3 |
| rosenbrock | 10 | de | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 10 | de | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 10 | pso | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 10 | pso | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 10 | pso | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 20 | ga | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 20 | ga | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 20 | ga | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 20 | de | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 20 | de | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 20 | de | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 20 | pso | 1e-2 | 1 / 10 | 0.100 [0.018, 0.404] | 82199 | 982199 |
| rosenbrock | 20 | pso | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rosenbrock | 20 | pso | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 2 | ga | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 1276.5 | 1394.4 |
| rastrigin | 2 | ga | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 2659.5 | 13376.6 |
| rastrigin | 2 | ga | 1e-6 | 8 / 10 | 0.800 [0.490, 0.943] | 3102.5 | 28029.4 |
| rastrigin | 2 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 5305.5 | 4311 |
| rastrigin | 2 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 6954 | 6920.5 |
| rastrigin | 2 | de | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 8014 | 8119.1 |
| rastrigin | 2 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 1611.5 | 1551.4 |
| rastrigin | 2 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 3426.5 | 3672 |
| rastrigin | 2 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 5729.5 | 5774 |
| rastrigin | 5 | ga | 1e-2 | 9 / 10 | 0.900 [0.596, 0.982] | 25976 | 44727 |
| rastrigin | 5 | ga | 1e-4 | 4 / 10 | 0.400 [0.168, 0.687] | 17577.5 | 175942 |
| rastrigin | 5 | ga | 1e-6 | 1 / 10 | 0.100 [0.018, 0.404] | 8240 | 908240 |
| rastrigin | 5 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 72788.5 | 72482.1 |
| rastrigin | 5 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 77527 | 77015.2 |
| rastrigin | 5 | de | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 81357.5 | 81413.9 |
| rastrigin | 5 | pso | 1e-2 | 7 / 10 | 0.700 [0.397, 0.892] | 10657 | 56491.1 |
| rastrigin | 5 | pso | 1e-4 | 7 / 10 | 0.700 [0.397, 0.892] | 13142 | 59542.3 |
| rastrigin | 5 | pso | 1e-6 | 7 / 10 | 0.700 [0.397, 0.892] | 16481 | 62025.4 |
| rastrigin | 10 | ga | 1e-2 | 3 / 10 | 0.300 [0.108, 0.603] | 29921 | 281626 |
| rastrigin | 10 | ga | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 10 | ga | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 10 | de | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 10 | de | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 10 | de | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 10 | pso | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 10 | pso | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 10 | pso | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 20 | ga | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 20 | ga | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 20 | ga | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 20 | de | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 20 | de | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 20 | de | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 20 | pso | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 20 | pso | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| rastrigin | 20 | pso | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| ackley | 2 | ga | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 1838 | 1785.2 |
| ackley | 2 | ga | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 3127.5 | 3092.2 |
| ackley | 2 | ga | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 4453.5 | 4472.5 |
| ackley | 2 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 4015 | 3937.2 |
| ackley | 2 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 6450 | 6411.3 |
| ackley | 2 | de | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 9005 | 8828.9 |
| ackley | 2 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 3928 | 3806.3 |
| ackley | 2 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 7268 | 7306.8 |
| ackley | 2 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 11764.5 | 11645.6 |
| ackley | 5 | ga | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 4655 | 4613.9 |
| ackley | 5 | ga | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 7144 | 7116.7 |
| ackley | 5 | ga | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 9686.5 | 9695.4 |
| ackley | 5 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 15766.5 | 15785.3 |
| ackley | 5 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 24497.5 | 24556.2 |
| ackley | 5 | de | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 33308 | 33552 |
| ackley | 5 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 6804.5 | 6695.4 |
| ackley | 5 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 11417 | 11549.5 |
| ackley | 5 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 16830 | 17093.2 |
| ackley | 10 | ga | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 7634 | 7637.1 |
| ackley | 10 | ga | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 11682 | 11705.9 |
| ackley | 10 | ga | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 16198 | 16153.7 |
| ackley | 10 | de | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 64192.5 | 64607.9 |
| ackley | 10 | de | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 97101 | 97362 |
| ackley | 10 | de | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| ackley | 10 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 10261 | 10277.6 |
| ackley | 10 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 17051 | 17165.4 |
| ackley | 10 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 24384 | 24338.2 |
| ackley | 20 | ga | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 13000.5 | 12905.2 |
| ackley | 20 | ga | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 20064 | 19944.9 |
| ackley | 20 | ga | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 27150.5 | 27246.2 |
| ackley | 20 | de | 1e-2 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| ackley | 20 | de | 1e-4 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| ackley | 20 | de | 1e-6 | 0 / 10 | 0.000 [0.000, 0.278] | — | not reached |
| ackley | 20 | pso | 1e-2 | 10 / 10 | 1.000 [0.722, 1.000] | 18114.5 | 18128.7 |
| ackley | 20 | pso | 1e-4 | 10 / 10 | 1.000 [0.722, 1.000] | 28741.5 | 28800.5 |
| ackley | 20 | pso | 1e-6 | 10 / 10 | 1.000 [0.722, 1.000] | 40645.5 | 40302.3 |

## Front quality

Medians at the final budget. The last completed population can precede the final archive. See distributions.csv for survivor calls, coverage, segment Spread, errors, diversity, sample SD and ranges.

| Task | Method | Valid / total | Set | HV | GD | IGD | Covered |
| --- | --- | ---: | --- | ---: | ---: | ---: | ---: |
| zdt1 | best_set | 10 / 10 | archive | 0.86114 | 1.85865e-06 | 0.0129228 | 1 |
| zdt1 | best_set | 10 / 10 | survivors | 0.585 | 1.17896e-08 | 0.208456 | 1 |
| zdt1 | pareto_set | 0 / 10 | archive | — | — | — | — |
| zdt1 | pareto_set | 0 / 10 | survivors | — | — | — | — |
| zdt1 | nsga2 | 10 / 10 | archive | 0.876507 | 8.6696e-05 | 9.45634e-05 | 1 |
| zdt1 | nsga2 | 10 / 10 | survivors | 0.870439 | 6.54945e-05 | 0.00490739 | 1 |
| zdt2 | best_set | 10 / 10 | archive | 0.472915 | 9.76784e-06 | 0.0461667 | 1 |
| zdt2 | best_set | 10 / 10 | survivors | 0.219888 | 1.18915e-06 | 0.343923 | 1 |
| zdt2 | pareto_set | 0 / 10 | archive | — | — | — | — |
| zdt2 | pareto_set | 0 / 10 | survivors | — | — | — | — |
| zdt2 | nsga2 | 10 / 10 | archive | 0.543129 | 0.000113063 | 0.000134538 | 1 |
| zdt2 | nsga2 | 10 / 10 | survivors | 0.537329 | 9.94695e-05 | 0.00485525 | 1 |
| zdt3 | best_set | 10 / 10 | archive | 1.12872 | 1.61286e-05 | 0.135908 | 3 |
| zdt3 | best_set | 10 / 10 | survivors | 0.547813 | 0.00159227 | 0.469176 | 2 |
| zdt3 | pareto_set | 0 / 10 | archive | — | — | — | — |
| zdt3 | pareto_set | 0 / 10 | survivors | — | — | — | — |
| zdt3 | nsga2 | 10 / 10 | archive | 1.33159 | 6.16346e-05 | 0.000131502 | 5 |
| zdt3 | nsga2 | 10 / 10 | survivors | 1.32876 | 5.20949e-05 | 0.00535636 | 5 |

## Paired effects

Median paired gains use 10000 bootstrap samples with seed 185301. Higher HV and lower errors, costs and IGD favor the alternative. Each pair has the same instance, seed and initial population hash. First-hit comparisons require both methods to succeed. A signal requires the whole percentile 95% interval beyond the practical threshold. Use 10% of baseline median cost, 10% of baseline median error with a floor of one bit or 1e-6 for real objectives, and 0.0001 for HV and IGD. Treat these as exploratory screens and confirm independently. See effects.csv for every pair including inconclusive comparisons.

| Task | Size | Baseline | Alternative | Metric | Pairs | Gain [95%] |
| --- | ---: | --- | --- | --- | ---: | ---: |
| sphere | 2 | ga | de | first_hit | 10 | -1798.5 [-2000, -1292] |
| sphere | 2 | ga | pso | seconds | 10 | 0.0649461 [0.0634569, 0.0674514] |
| sphere | 2 | ga | pso | first_hit | 10 | -1560 [-2102.5, -1024] |
| sphere | 2 | de | pso | seconds | 10 | 0.0769151 [0.0754228, 0.0790537] |
| sphere | 5 | ga | de | seconds | 10 | -0.0186618 [-0.0218648, -0.0170792] |
| sphere | 5 | ga | de | first_hit | 10 | -10352 [-10942, -9990.5] |
| sphere | 5 | ga | pso | seconds | 10 | 0.0590644 [0.0496747, 0.0598497] |
| sphere | 5 | ga | pso | first_hit | 10 | -1931.5 [-2260.5, -1496.5] |
| sphere | 5 | de | pso | seconds | 10 | 0.0772361 [0.0745019, 0.0812349] |
| sphere | 5 | de | pso | first_hit | 10 | 8726 [8310, 8985.5] |
| sphere | 10 | ga | de | seconds | 10 | -0.0254883 [-0.0306973, -0.0140698] |
| sphere | 10 | ga | de | first_hit | 10 | -53207.5 [-54290, -51673] |
| sphere | 10 | ga | pso | seconds | 10 | 0.0511714 [0.0497618, 0.0632337] |
| sphere | 10 | ga | pso | first_hit | 10 | -2743 [-3138, -1883.5] |
| sphere | 10 | de | pso | seconds | 10 | 0.0774951 [0.07402, 0.080587] |
| sphere | 10 | de | pso | first_hit | 10 | 50709.5 [49578, 51490.5] |
| sphere | 20 | ga | de | seconds | 10 | -0.0416795 [-0.0457547, -0.0366011] |
| sphere | 20 | ga | de | error | 10 | -0.623893 [-0.877972, -0.478499] |
| sphere | 20 | ga | pso | seconds | 10 | 0.033652 [0.0241971, 0.0395576] |
| sphere | 20 | ga | pso | first_hit | 10 | -4448 [-5173, -2955] |
| sphere | 20 | de | pso | seconds | 10 | 0.0751634 [0.0682433, 0.076125] |
| sphere | 20 | de | pso | error | 10 | 0.623893 [0.478499, 0.877972] |
| rosenbrock | 2 | ga | de | error | 10 | 0.0209159 [0.00946011, 0.0442879] |
| rosenbrock | 2 | ga | pso | seconds | 10 | 0.0613855 [0.0593103, 0.0625899] |
| rosenbrock | 2 | ga | pso | error | 10 | 0.0209159 [0.00946011, 0.0442879] |
| rosenbrock | 2 | de | pso | seconds | 10 | 0.0720959 [0.0702044, 0.0734512] |
| rosenbrock | 5 | ga | de | seconds | 10 | -0.01873 [-0.0223616, -0.0176258] |
| rosenbrock | 5 | ga | de | error | 10 | 1.33484 [0.876853, 2.05107] |
| rosenbrock | 5 | ga | pso | seconds | 10 | 0.0571417 [0.043787, 0.0581532] |
| rosenbrock | 5 | ga | pso | error | 10 | 1.32937 [0.850337, 2.04811] |
| rosenbrock | 5 | de | pso | seconds | 10 | 0.0758787 [0.0747343, 0.0802537] |
| rosenbrock | 5 | de | pso | error | 10 | -0.00619195 [-0.00743764, -0.00296281] |
| rosenbrock | 10 | ga | de | seconds | 10 | -0.0268133 [-0.0290653, -0.0239946] |
| rosenbrock | 10 | ga | de | error | 10 | 6.59991 [5.33927, 7.1513] |
| rosenbrock | 10 | ga | pso | seconds | 10 | 0.049286 [0.0435513, 0.0509916] |
| rosenbrock | 10 | ga | pso | error | 10 | 6.29551 [4.96999, 6.8281] |
| rosenbrock | 10 | de | pso | seconds | 10 | 0.0751107 [0.0717341, 0.0782352] |
| rosenbrock | 10 | de | pso | error | 10 | -0.301456 [-0.331468, -0.229206] |
| rosenbrock | 20 | ga | de | seconds | 10 | -0.0407935 [-0.0430661, -0.0180097] |
| rosenbrock | 20 | ga | de | error | 10 | -549.658 [-603.773, -360.789] |
| rosenbrock | 20 | ga | pso | seconds | 10 | 0.0343601 [0.031019, 0.0554351] |
| rosenbrock | 20 | ga | pso | error | 10 | 7.49075 [3.85615, 36.8358] |
| rosenbrock | 20 | de | pso | seconds | 10 | 0.073545 [0.0717137, 0.0790759] |
| rosenbrock | 20 | de | pso | error | 10 | 556.09 [368.679, 636.846] |
| rastrigin | 2 | ga | de | first_hit | 8 | -5298 [-5851, -3798] |
| rastrigin | 2 | ga | pso | seconds | 10 | 0.0642741 [0.0629308, 0.0728237] |
| rastrigin | 2 | ga | pso | first_hit | 8 | -2736 [-3652, -1747] |
| rastrigin | 2 | de | pso | seconds | 10 | 0.0768413 [0.0752942, 0.0823773] |
| rastrigin | 2 | de | pso | first_hit | 10 | 2299 [1557, 3213] |
| rastrigin | 5 | ga | de | seconds | 10 | -0.0276432 [-0.0291876, -0.0240496] |
| rastrigin | 5 | ga | de | error | 10 | 0.000233098 [4.10546e-05, 0.00107574] |
| rastrigin | 5 | ga | pso | seconds | 10 | 0.0559443 [0.0535379, 0.0605053] |
| rastrigin | 5 | de | pso | seconds | 10 | 0.0838694 [0.0827405, 0.0870186] |
| rastrigin | 5 | de | pso | first_hit | 7 | 60783 [51752, 73801] |
| rastrigin | 10 | ga | de | seconds | 10 | -0.047771 [-0.0501833, -0.04193] |
| rastrigin | 10 | ga | de | error | 10 | -29.2463 [-34.9841, -24.4855] |
| rastrigin | 10 | ga | pso | seconds | 10 | 0.0448969 [0.0441196, 0.0478762] |
| rastrigin | 10 | ga | pso | error | 10 | -1.9897 [-3.65095, -0.994912] |
| rastrigin | 10 | de | pso | seconds | 10 | 0.0929924 [0.0905213, 0.0941633] |
| rastrigin | 10 | de | pso | error | 10 | 27.3717 [22.0974, 31.9931] |
| rastrigin | 20 | ga | de | seconds | 10 | -0.0787181 [-0.0890438, -0.0666698] |
| rastrigin | 20 | ga | de | error | 10 | -145.068 [-155.983, -134.985] |
| rastrigin | 20 | ga | pso | error | 10 | -19.4774 [-25.8689, -14.7263] |
| rastrigin | 20 | de | pso | seconds | 10 | 0.0982913 [0.096536, 0.107168] |
| rastrigin | 20 | de | pso | error | 10 | 120.003 [111.579, 141.06] |
| ackley | 2 | ga | de | seconds | 10 | -0.0168941 [-0.0204741, -0.0140264] |
| ackley | 2 | ga | de | first_hit | 10 | -4506.5 [-4785, -3938] |
| ackley | 2 | ga | pso | seconds | 10 | 0.0577042 [0.0541169, 0.0631844] |
| ackley | 2 | ga | pso | first_hit | 10 | -7224.5 [-7914, -6784.5] |
| ackley | 2 | de | pso | seconds | 10 | 0.0755113 [0.0749031, 0.0769651] |
| ackley | 2 | de | pso | first_hit | 10 | -2888.5 [-3518, -2333] |
| ackley | 5 | ga | de | seconds | 10 | -0.0292503 [-0.0343724, -0.0275856] |
| ackley | 5 | ga | de | first_hit | 10 | -23567 [-24608, -23408.5] |
| ackley | 5 | ga | pso | seconds | 10 | 0.0506466 [0.0493449, 0.0517631] |
| ackley | 5 | ga | pso | first_hit | 10 | -7082.5 [-8111.5, -6773] |
| ackley | 5 | de | pso | seconds | 10 | 0.0790329 [0.0777521, 0.0851718] |
| ackley | 5 | de | pso | first_hit | 10 | 16429 [16054, 17218] |
| ackley | 10 | ga | de | seconds | 10 | -0.0501727 [-0.0621198, -0.0474545] |
| ackley | 10 | ga | de | error | 10 | -6.63856e-05 [-7.97758e-05, -5.64372e-05] |
| ackley | 10 | ga | pso | seconds | 10 | 0.0426013 [0.0412639, 0.0460459] |
| ackley | 10 | ga | pso | first_hit | 10 | -7958.5 [-8756, -7682.5] |
| ackley | 10 | de | pso | seconds | 10 | 0.0927828 [0.0898144, 0.10834] |
| ackley | 10 | de | pso | error | 10 | 6.63856e-05 [5.64372e-05, 7.97758e-05] |
| ackley | 20 | ga | de | seconds | 10 | -0.0964202 [-0.104815, -0.095386] |
| ackley | 20 | ga | de | error | 10 | -6.73405 [-6.96756, -6.16872] |
| ackley | 20 | ga | pso | seconds | 10 | 0.0222781 [0.0178425, 0.0241104] |
| ackley | 20 | ga | pso | first_hit | 10 | -13317.5 [-14301.5, -11829] |
| ackley | 20 | de | pso | seconds | 10 | 0.118992 [0.116727, 0.134579] |
| ackley | 20 | de | pso | error | 10 | 6.73405 [6.16872, 6.96756] |
| zdt1 | 30 | best_set | nsga2 | seconds | 10 | -0.0745613 [-0.0852168, -0.0707961] |
| zdt1 | 30 | best_set | nsga2 | archive_igd | 10 | 0.0128376 [0.0112277, 0.0160556] |
| zdt1 | 30 | best_set | nsga2 | archive_hv | 10 | 0.0153855 [0.0134548, 0.0199309] |
| zdt1 | 30 | best_set | nsga2 | survivors_igd | 10 | 0.203543 [0.203382, 0.203657] |
| zdt1 | 30 | best_set | nsga2 | survivors_hv | 10 | 0.285449 [0.285404, 0.285756] |
| zdt2 | 30 | best_set | nsga2 | seconds | 10 | -0.0682213 [-0.0788767, -0.0585196] |
| zdt2 | 30 | best_set | nsga2 | archive_igd | 10 | 0.0460191 [0.0357644, 0.160253] |
| zdt2 | 30 | best_set | nsga2 | archive_hv | 10 | 0.0701946 [0.0577346, 0.1896] |
| zdt2 | 30 | best_set | nsga2 | survivors_igd | 10 | 0.339068 [0.307572, 0.350166] |
| zdt2 | 30 | best_set | nsga2 | survivors_hv | 10 | 0.317022 [0.294392, 0.327365] |
| zdt3 | 30 | best_set | nsga2 | seconds | 10 | -0.0771911 [-0.0852627, -0.0634296] |
| zdt3 | 30 | best_set | nsga2 | archive_igd | 10 | 0.135777 [0.100978, 0.157747] |
| zdt3 | 30 | best_set | nsga2 | archive_hv | 10 | 0.20284 [0.167878, 0.29506] |
| zdt3 | 30 | best_set | nsga2 | survivors_igd | 10 | 0.463524 [0.460981, 0.580713] |
| zdt3 | 30 | best_set | nsga2 | survivors_hv | 10 | 0.78077 [0.777077, 0.861649] |

## Replay

From the repository root, use a fresh destination and the saved input directory.

```sh
python3 -B benchmarks/report.py INPUT OUTPUT
```
