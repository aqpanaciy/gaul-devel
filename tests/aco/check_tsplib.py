"""Offline TSPLIB loader and 100-city runner checks."""
import sys

from compare import LOCAL, require, trial
from tsplib_cases import distance, parse


def line(n, weight, optimum):
    ref = dict(name="line", weight=weight, n=n, optimum=optimum)
    header = f"NAME: line\nTYPE: TSP\nDIMENSION: {n}\nEDGE_WEIGHT_TYPE: {weight}\n"
    body = "".join(f"{i} {i} 0\n" for i in range(n, 0, -1))
    problem = header + "NODE_COORD_SECTION\n" + body + "EOF"
    path = " ".join(str(i) for i in range(1, n + 1))
    solution = f"NAME: line.opt.tour\nTYPE: TOUR\nTOUR_SECTION\n{path}\n-1\nEOF"
    return ref, problem, solution


def check(exe):
    require(distance((0, 0), (2.5, 0), "EUC_2D") == 3, "half-up rounding")
    require(distance((0, 0), (3, 1), "ATT") == 1, "exact ATT distance")
    require(distance((0, 0), (3, 2), "ATT") == 2, "ATT rounding")
    ref, problem, solution = line(4, "ATT", 4)
    parse(ref, problem, solution)
    for invalid in [(ref, problem, solution.replace("1 2", "1 1")),
                    (ref, problem.replace("4 4 0", "3 4 0"), solution),
                    (dict(ref, optimum=5), problem, solution)]:
        try:
            parse(*invalid)
        except ValueError:
            continue
        raise ValueError("invalid instance accepted")
    graph, path = parse(*line(100, "EUC_2D", 198))
    require(path == list(range(100)) and graph[0][99] == 99, "city numbering")
    trial(exe, graph, 198, 1, LOCAL)


if __name__ == "__main__":
    check(sys.argv[1])
