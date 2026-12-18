/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BENCHMARK_BINARY_TASKS_H
#define BENCHMARK_BINARY_TASKS_H

typedef enum { INVALID_TASK, ONEMAX, LEADINGONES, ROYALROAD8, TRAP5 } binary_task;
binary_task binary_lookup(const char *name);
int binary_dimension(binary_task task, int n);
/* Score an exact-length string of ASCII bits. Small complete blocks are
 * valid fixtures even when they are outside the registered trial sizes. */
int binary_score(binary_task task, const char *bits, int n);

#endif
