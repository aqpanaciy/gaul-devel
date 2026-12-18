/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BENCHMARK_REAL_H
#define BENCHMARK_REAL_H
int real_trial(const char *name, const char *algorithm, int n, unsigned budget,
               unsigned seed, int early, double weight, double cr, int timing,
               unsigned population_size, unsigned extra_cost);
void builtin_snapshot(unsigned calls);
double peak_bytes(void);
#endif
