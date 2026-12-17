"""Replay PSO geometry trials and compare with the coordinate Hill archive."""
import argparse
from itertools import product
from math import isclose
from pathlib import Path
from statistics import median

from compare import TARGET, require, write
from extended import read
from geometry_study import BLOCK, DIMS, SEEDS, ORDERS, SHAPES, run
from million import BUDGETS, run as coordinate
from million_report import check_trajectory, key, soft_share

BASE = "coordinate"


def prefix(row):
    # All decisions and scores up to the first Hill proposal must agree.
    before, marker, after = row["trace"].partition(":H:")
    require(marker, "missing Hill block")
    return before, after.split(":")[:3]


def check(rows, ref, shape):
    check_trajectory(rows, ref)
    require(prefix(rows[0]) == prefix(ref), "unpaired before first Hill move")
    attempts = accepted = 0
    for r in rows:
        d = int(r["dim"])
        require(r["shape"] == shape and d in DIMS, "geometry configuration")
        previous = attempts
        attempts += BLOCK*r["trace"].count(":H:")
        count = int(r["accepted"])
        require(attempts == int(r["attempts"]) and 0 <= count-accepted <= attempts-previous
                and count <= int(r["gains"]), "Hill accounting")
        accepted = count
        rank, off = float(r["effective_rank"]), float(r["off_diagonal"])
        require(1-1e-8 <= rank <= d+1e-8 and 0 <= off < 1, "covariance")
        require(1e-14 <= float(r["sigma"]) <= 1, "step size")
        if shape in ("diagonal", "isotropic"):
            require(off == 0, "unexpected rotation")
        if shape == "isotropic":
            require(rank == d, "isotropic rank")
        if shape == "scheduled":
            expected = max(1e-14, 0.1*10**(-attempts/20000))
            require(isclose(float(r["sigma"]), expected, rel_tol=1e-10), "scheduled step")
        if shape in ("direction", "full", "scheduled") and accepted:
            require(off > 0, "missing cross terms")


def load(folder, archive):
    data = {}
    for r in read(archive):
        f, d, s, v = key(r)
        if v in ORDERS:
            require(f == "ellipsoid", "control function")
            data.setdefault((d, s, v, BASE), []).append(r)
    for d in DIMS:
        for r in read(folder / f"runs{d}.csv.gz"):
            f, dim, s, v = key(r)
            require(f == "ellipsoid" and dim == d and r["shape"] in SHAPES, "archive")
            data.setdefault((d, s, v, r["shape"]), []).append(r)
    require(set(data) == set(product(DIMS, SEEDS, ORDERS, (BASE, *SHAPES))), "coverage")
    for d, s, v in product(DIMS, SEEDS, ORDERS):
        control = data[d, s, v, BASE]
        check_trajectory(control, control[0])
        for shape in SHAPES:
            check(data[d, s, v, shape], control[0], shape)
    return data


def hit_solver(rows):
    hit = int(rows[-1]["first_hit"])
    if not hit:
        return ""
    end = 0
    for row in rows:
        for event in row["trace"].split():
            blocks, solver, *_ = event.split(":")
            end += (int(blocks)+1)*BLOCK
            if hit <= end:
                return solver if hit > end-BLOCK else "swarm"
    return "swarm"


def aggregate(data):
    for d, order, shape in product(DIMS, ORDERS, (BASE, *SHAPES)):
        for i, n in enumerate(BUDGETS):
            rows = [data[d, s, order, shape][i] for s in SEEDS]
            scores = [float(r["error"]) for r in rows]
            hits = [int(r["first_hit"]) for r in rows if int(r["first_hit"])]
            phases = [hit_solver(data[d, s, order, shape][:i+1]) for s in SEEDS]
            require(phases.count("S")+phases.count("H") == sum(int(r["local_hits"]) for r in rows),
                    "first hit solver")
            result = dict(dim=d, method=order[1], shape=shape, evaluations=n,
                          hits=len(hits), median_hit=median(hits) if hits else "",
                          latest_hit=max(hits, default=""), hill_hits=phases.count("H"),
                          simplex_hits=phases.count("S"), swarm_hits=phases.count("swarm"),
                          median_error=median(scores), median_soft_share=round(median(map(soft_share, rows)), 8),
                          mean_local_share=sum(int(r["probes"]) for r in rows)/(n*len(rows)))
            for k in ("attempts", "accepted", "sigma", "effective_rank", "off_diagonal"):
                result["median_"+k] = median(float(r[k]) for r in rows) if shape != BASE else ""
            for other in (BASE, "diagonal", "direction", "full"):
                pairs = [(max(TARGET, x), max(TARGET, float(data[d, s, order, other][i]["error"])))
                         for s, x in zip(SEEDS, scores)]
                result["wins_vs_"+other] = sum(x < y for x, y in pairs)
                result["losses_vs_"+other] = sum(x > y for x, y in pairs)
            shared = [(int(r["first_hit"]), int(data[d, s, order, "full"][i]["first_hit"]))
                      for s, r in zip(SEEDS, rows)]
            shared = [(x, y) for x, y in shared if x and y]
            result.update(both_with_full=len(shared), earlier_than_full=sum(x < y for x, y in shared),
                          later_than_full=sum(x > y for x, y in shared))
            yield result


def smoke(exe):
    for i, shape in enumerate(SHAPES):
        d, v = DIMS[i%2], ORDERS[(i//2)%2]
        case = (d, 80, v, shape)
        rows = run(exe, case)
        ref = coordinate(exe, ("ellipsoid", d, 80, v))[0]
        check(rows, ref, shape)
        if shape == "full":
            require(rows == run(exe, case), "replay")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--archive", type=Path, default=Path("docs/pso/million/ellipsoid.csv.gz"))
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--smoke")
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        results = list(aggregate(load(args.folder, args.archive)))
        if args.summary:
            write(args.summary, results)
        else:
            require(read(args.folder / "summary.csv") ==
                    [{k: str(v) for k, v in r.items()} for r in results], "summary")
        print("D order shape hits_200k hits_500k hits_1M medians_200k_500k_1M wins losses")
        for d, v, shape in product(DIMS, ORDERS, (BASE, *SHAPES)):
            group = [r for r in results if (r["dim"], r["method"], r["shape"]) == (d, v[1], shape)]
            print(d, v[1], shape, *(r["hits"] for r in group),
                  *(format(r["median_error"], ".4g") for r in group),
                  group[-1]["wins_vs_coordinate"], group[-1]["losses_vs_coordinate"])
    else:
        parser.error("supply a folder or --smoke executable")
