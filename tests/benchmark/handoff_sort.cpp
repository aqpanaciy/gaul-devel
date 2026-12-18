// Replay the ties65 fixture against the installed release, without study hooks.
#include <gaul.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using Clock = std::chrono::steady_clock;
    const int n = 1000;
    std::vector<entity> items(n);
    std::vector<entity *> ids(n), order(n);
    population pop{};
    pop.size = pop.stable_size = pop.max_size = n;
    pop.rank = ga_rank_fitness;
    pop.entity_array = ids.data();
    pop.entity_iarray = order.data();
    for (int i = 0; i < n; ++i) ids[i] = &items[i];

    for (unsigned s = 0; s < 5; ++s) {
        const unsigned seed = 12345678u + s * 104729u;
        unsigned state = seed;
        for (auto &item : items) {
            state = state * 1664525u + 1013904223u;
            item.fitness = (state >> 16) % 65;
        }
        auto expected = ids;
        std::stable_sort(expected.begin(), expected.end(),
                         [](entity *a, entity *b) { return a->fitness > b->fitness; });
        for (int round = -1; round < 6; ++round) {
            std::copy(ids.begin(), ids.end(), order.begin());
            if (!ga_population_sort(&pop) || order != expected) return 1;
            const auto start = Clock::now();
            for (int i = 0; i < 10; ++i) {
                std::copy(ids.begin(), ids.end(), order.begin());
                if (!ga_population_sort(&pop)) return 1;
            }
            const double ns = std::chrono::duration<double, std::nano>(
                Clock::now() - start).count() / 10;
            if (order != expected || pop.size != n || pop.entity_array != ids.data()
                || pop.entity_iarray != order.data()) return 1;
            for (int i = 0; i < n; ++i)
                if (ids[i] != &items[i]) return 1;
            if (round >= 0) std::printf("%u,%d,%.2f\n", seed, round, ns);
        }
    }
}
