"""Load the pinned TSPLIB95 coordinate instances and their optimal tours."""
import argparse
import csv
import gzip
import hashlib
import math
from pathlib import Path
from urllib.request import urlopen

from compare import require
from instances import cost

BASE = "https://comopt.ifi.uni-heidelberg.de/software/TSPLIB95/tsp/"


def data(root, filename, digest, fetch):
    path = root / filename
    if fetch and not path.exists():
        with urlopen(BASE + filename, timeout=30) as response:
            raw = response.read()
    else:
        raw = path.read_bytes()
    decoded = gzip.decompress(raw)
    require(hashlib.sha256(decoded).hexdigest() == digest, f"checksum mismatch for {filename}")
    if fetch and not path.exists():
        with path.open("xb") as f:
            f.write(raw)
    return decoded.decode("ascii")


def section(text, marker):
    header, body = text.strip().split(marker)
    fields = {}
    for line in header.strip().splitlines():
        key, value = line.split(":", 1)
        fields[key.strip()] = value.strip()
    require(body.endswith("EOF"), "missing EOF")
    return fields, body[:-3].strip()


def distance(a, b, weight):
    dx, dy = a[0] - b[0], a[1] - b[1]
    squared = dx * dx + dy * dy
    if weight == "ATT":
        return math.ceil(math.sqrt(squared / 10))
    require(weight == "EUC_2D", "unsupported weight type")
    return int(math.sqrt(squared) + 0.5)


def parse(ref, problem, solution):
    name, n, weight = ref["name"], int(ref["n"]), ref["weight"]
    header, body = section(problem, "NODE_COORD_SECTION")
    require(header["TYPE"] == "TSP" and header["NAME"] == name and
            int(header["DIMENSION"]) == n and header["EDGE_WEIGHT_TYPE"] == weight
            and 4 <= n <= 100, "unexpected instance")
    points = {}
    for line in body.splitlines():
        city, x, y = line.split()
        require(int(city) not in points, "duplicate city")
        points[int(city)] = float(x), float(y)
    require(set(points) == set(range(1, n + 1)), "invalid city IDs")
    coords = [points[i + 1] for i in range(n)]
    graph = [[distance(a, b, weight) for b in coords] for a in coords]
    header, body = section(solution, "TOUR_SECTION")
    # rd100 omits DIMENSION in its tour file.
    require(header["TYPE"] == "TOUR" and header["NAME"] == name + ".opt.tour"
            and int(header.get("DIMENSION", n)) == n, "unexpected solution")
    path = list(map(int, body.split()))
    require(path.pop() == -1, "tour terminator")
    path = [v - 1 for v in path]
    require(cost(graph, path) == int(ref["optimum"]), f"incorrect reference for {name}")
    return graph, path


def cases(root, fetch=False):
    with Path(__file__).with_name("tsplib.csv").open(encoding="ascii") as f:
        manifest = list(csv.DictReader(f))
    require(len({r["name"] for r in manifest}) == len(manifest) == 10, "missing instances")
    graphs, refs = [], []
    for index, ref in enumerate(manifest):
        name = ref["name"]
        problem = data(root, name + ".tsp.gz", ref["tsp_sha256"], fetch)
        solution = data(root, name + ".opt.tour.gz", ref["tour_sha256"], fetch)
        graph, path = parse(ref, problem, solution)
        graphs.append((name, len(graph), index, graph))
        refs.append(dict(family=name, n=len(graph), instance=index,
                         optimum=int(ref["optimum"]), tour=" ".join(map(str, path))))
    return graphs, refs


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--fetch", action="store_true", help="download missing files")
    args = parser.parse_args()
    if args.fetch:
        args.directory.mkdir(parents=True, exist_ok=True)
    for row in cases(args.directory, args.fetch)[1]:
        print(row["family"], row["n"], row["optimum"])
