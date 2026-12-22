# Standalone search at 100000 calls

Strict hits out of 100 at absolute error at most 1e-6. Local solvers use ten starts or one start per trial. Each trial is one observation.

| Task | D | GA | DE | PSO Classic | Simplex ×10 | Hill ×10 | Simplex ×1 | Hill ×1 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| sphere | 2 | 100 | 100 | 100 | 100 | 100 | 100 | 100 |
| sphere | 5 | 100 | 100 | 100 | 100 | 100 | 100 | 100 |
| sphere | 10 | 100 | 100 | 100 | 100 | 100 | 93 | 100 |
| sphere | 20 | 100 | 0 | 100 | 0 | 100 | 1 | 100 |
| rosenbrock | 2 | 0 | 100 | 100 | 100 | 92 | 99 | 100 |
| rosenbrock | 5 | 0 | 100 | 0 | 100 | 2 | 60 | 72 |
| rosenbrock | 10 | 0 | 0 | 0 | 3 | 0 | 23 | 48 |
| rosenbrock | 20 | 0 | 0 | 0 | 0 | 0 | 0 | 8 |
| rastrigin | 2 | 84 | 100 | 100 | 29 | 26 | 7 | 5 |
| rastrigin | 5 | 43 | 97 | 82 | 4 | 3 | 0 | 0 |
| rastrigin | 10 | 12 | 0 | 0 | 0 | 0 | 0 | 0 |
| rastrigin | 20 | 1 | 0 | 0 | 0 | 0 | 0 | 0 |
| ackley | 2 | 100 | 100 | 100 | 12 | 8 | 2 | 1 |
| ackley | 5 | 100 | 100 | 100 | 1 | 1 | 0 | 0 |
| ackley | 10 | 100 | 0 | 100 | 0 | 0 | 0 | 0 |
| ackley | 20 | 100 | 0 | 98 | 0 | 0 | 0 | 0 |

See summary.csv for marginal Wilson intervals, median error intervals, evaluation counts to target and ERT. No paired or timing tests.
