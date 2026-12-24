# Mitchell and De Jong examples (0.1853 development)

Build from the source root with CMake and Ninja. Use a fresh directory.

```sh
cmake -S . -B build/classic -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/classic --target mitchell dejong
ctest --test-dir build/classic -R '^(mitchell|dejong)$' --output-on-failure
build/classic/mitchell
build/classic/dejong
```

From an extracted development package, run these commands at the root
containing bin, include, lib and share. On Windows use the matching
compiler environment and append .exe to the program names.

```sh
cmake -S share/doc/GAUL/examples -B demo -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build demo
demo/mitchell
demo/dejong
```

## Eight Boolean alleles

[Melanie Mitchell, An Introduction to Genetic Algorithms](https://mitpress.mit.edu/9780262631853/an-introduction-to-genetic-algorithms/)
(MIT Press, 1996), [section 1.6](https://www.cs.swarthmore.edu/~meeden/cs63/f11/mitchell-ch1.pdf),
illustrates a simple genetic algorithm on four eight-bit strings.
[mitchell.c](../examples/mitchell.c) stores each genome as one array
of eight GAUL boolean values. A set allele contributes one to fitness.
The four starting scores in label order are 2, 6, 1 and 3.

With built-in seed 185385 each generation selects two pairs by roulette
with replacement, using uniform sampling if all scores vanish. Each pair
crosses with probability 0.7 at one of seven internal cuts. Each child
then flips each allele independently with probability 0.001. The mating
callback handles both operations. GAUL's separate asexual phase is
disabled to keep exactly four children. They replace all parents.
The printed best is the current generation's leader and may regress.

Stop at fitness 8 or after 100 generations. Every starting chromosome
ends in zero, so reaching eight requires mutation. The fixed seed
illustrates a run of GAUL, independent of the book's worked random draws.

## Five real-valued objectives

The old examples/README mentioned dejong even after commit 7cdd15c
removed dejong.c, dejong.h and g_dejong.c. The new [dejong.c](../examples/dejong.c)
uses continuous coordinates and minimises the following explicit variants.
See the [De Jong suite overview](https://www.eolss.net/Sample-Chapters/C15/E6-44-40-12.pdf)
and [Simon Fraser University's F5 implementation](https://www.sfu.ca/~ssurjano/Code/dejong5m.html).
Bounds are symmetric and inclusive. Indices start at one.

| Function | Dimension | Bound ± | Loss | Control point and deterministic value |
|---|---:|---:|---|---|
| F1 Sphere | 3 | 5.12 | Σ xᵢ² | (1, −2, 3) → 14 |
| F2 Rosenbrock | 2 | 2.048 | 100(x₂ − x₁²)² + (1 − x₁)² | (−1, 2) → 104 |
| F3 Step | 5 | 5.12 | Σ floor(xᵢ) | (−1.25, −0.5, 0, 0.5, 1.25) → −2 |
| F4 Quartic | 30 | 1.28 | Σ i xᵢ⁴ plus one standard normal draw | (1, −0.5, 0, …, 0) → 1.125 before noise |
| F5 Shekel's foxholes | 2 | 65.536 | Reciprocal sum below | (−32, −32) → 0.9980038388186492 |

F3 omits the historical offset of 25. Its minimum is −30 throughout
the box where every coordinate is at least −5.12 and strictly below −5.
For F5 enumerate the 5 × 5 grid with both axes in {−32, −16, 0, 16, 32}
and the first coordinate varying fastest. For hole j at (a, b), add
1 / (j + (x₁ − a)⁶ + (x₂ − b)⁶) to 0.002. Take the reciprocal of the total.

Each run starts with built-in seed 185385, 64 double chromosomes and
100 generations. GAUL maximises the negative observed loss. Selection
uses binary tournaments. The crossover and mutation ratios are 0.8
and 0.2. One-point crossover exchanges segments and a mutation replaces
one coordinate uniformly inside its bounds. Parents compete with their
children. F4 rescores parents to avoid retaining lucky scores indefinitely.

F4 draws one sample per evaluation using a private MT19937 stream seeded
with 5489. For independent uniform u and v in [0,1), use
sqrt(−2 log(1 − u)) cos(2πv). The program prints three control samples
and reseeds before the search. Evaluation is sequential so the stream
advances in a reproducible order. The observed loss can be negative.
The loss column always reports the deterministic value at the selected point.

CTest runs each example twice, checks same-build replay, verifies the
controls and recomputes scores from the printed genomes or coordinates.
A single run need not reach an optimum. These demonstrations are separate
from the GAUL Benchmark Suite v1 results.
