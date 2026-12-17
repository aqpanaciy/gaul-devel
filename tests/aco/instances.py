"""Deterministic symmetric TSP instances and independent exact reference tours."""
import csv
import math
import random
import sys
from pathlib import Path


def instances():
    for n in (10, 16, 32, 64):
        for index in range(3):
            rng = random.Random(1853000 + 10 * n + index)

            def draw(bound):
                return int(bound * rng.random())

            weights = [[0] * n for _ in range(n)]
            for i in range(n):
                for j in range(i):
                    weights[i][j] = weights[j][i] = 1 + draw(50)
            yield "random", n, index, weights

            # Preserve a shuffled cycle, then keep 60% of the other edges.
            order = list(range(n))
            for i in range(n - 1, 0, -1):
                j = draw(i + 1)
                order[i], order[j] = order[j], order[i]
            ring = {tuple(sorted((order[i-1], order[i]))) for i in range(n)}
            sparse = [row[:] for row in weights]
            for i in range(n):
                for j in range(i):
                    if (j, i) not in ring and draw(10) < 4:
                        sparse[i][j] = sparse[j][i] = -1
            yield "sparse", n, index, sparse

            points = []
            while len(points) < n:
                point = draw(50), draw(50)
                if point not in points:
                    points.append(point)
            metric = [[math.ceil(math.dist(u, v)) for v in points] for u in points]
            yield "metric", n, index, metric


def cost(g, path):
    if sorted(path) != list(range(len(g))):
        raise ValueError("not a permutation")
    edges = [g[path[i-1]][v] for i, v in enumerate(path)]
    if min(edges) < 0:
        raise ValueError("missing edge")
    return sum(edges)


def solve(g):
    # Solve the degree-two relaxation to integer optimality. Forbid each
    # disconnected cycle and repeat until the optimum itself is a tour.
    import numpy as np
    from scipy.optimize import Bounds, LinearConstraint, milp

    n = len(g)
    edges = [(i, j) for i in range(n) for j in range(i) if g[i][j] >= 0]
    c = [g[i][j] for i, j in edges]
    incidence = np.zeros((n, len(edges)))
    for k, (i, j) in enumerate(edges):
        incidence[i, k] = incidence[j, k] = 1
    constraints = [LinearConstraint(incidence, 2, 2)]
    while True:
        res = milp(c, integrality=1, bounds=Bounds(0, 1),
                   constraints=constraints, options={"mip_rel_gap": 0.0})
        if not res.success:
            raise RuntimeError(res.message)
        adj = [[] for _ in g]
        for (i, j), x in zip(edges, res.x):
            if x > 0.5:
                adj[i].append(j)
                adj[j].append(i)
        if any(len(row) != 2 for row in adj):
            raise ValueError("degree constraint violated")
        remaining = set(range(n))
        while remaining:
            v = min(remaining)
            cycle = []
            while v in remaining:
                remaining.remove(v)
                cycle.append(v)
                v = next((u for u in adj[v] if u in remaining), cycle[0])
            if len(cycle) == n:
                if cost(g, cycle) != round(res.fun) or res.mip_gap > 1e-9:
                    raise ValueError("unverified optimum")
                return cycle
            inside = set(cycle)
            cut = [int(i in inside and j in inside) for i, j in edges]
            constraints.append(LinearConstraint(cut, -np.inf, len(cycle) - 1))


if __name__ == "__main__":
    with Path(sys.argv[1]).open("x", encoding="ascii", newline="") as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(["family", "n", "instance", "optimum", "tour"])
        for family, n, index, matrix in instances():
            tour = solve(matrix)
            writer.writerow([family, n, index, cost(matrix, tour), " ".join(map(str, tour))])
            out.flush()
