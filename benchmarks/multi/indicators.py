"""Frozen ZDT references and exact two-dimensional minimization indicators."""
from collections import Counter
import gzip
import hashlib
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2] / "docs/benchmark/0.1853/zdt"
STARTS = (0, 18223, 40932, 61840, 82334)


def generate(task):
    best = math.inf
    for i in range(100001):
        x = i / 100000
        y = 1 - x*x if task == "zdt2" else 1 - math.sqrt(x)
        if task == "zdt3":
            y -= x * math.sin(10 * math.pi * x)
        if y < best:
            yield f"{x:.10f},{y:.10f}\n".encode("ascii")
            best = y


def freeze(path):
    path.mkdir(parents=True, exist_ok=False)
    sums = []
    for task in ("zdt1", "zdt2", "zdt3"):
        data = b"".join(generate(task))
        (path / (task + ".csv.gz")).write_bytes(gzip.compress(data, mtime=0))
        sums.append(f"{hashlib.sha256(data).hexdigest()}  {task}.csv\n")
    (path / "SHA256SUMS").write_bytes("".join(sums).encode())


def reference(task):
    data = gzip.decompress((ROOT / (task + ".csv.gz")).read_bytes())
    sha = hashlib.sha256(data).hexdigest()
    if f"{sha}  {task}.csv" not in (ROOT / "SHA256SUMS").read_text().splitlines():
        raise ValueError("invalid reference checksum")
    parts = [[]]
    last = -1
    for line in data.splitlines():
        x, y = map(float, line.split(b","))
        i = round(x * 100000)
        if i != last + 1:
            parts.append([])
        parts[-1].append((x, y))
        last = i
    return sha, parts


def front(points):
    """Retain multiplicities. Equal x or y can only survive at its best partner."""
    counts = Counter(points)
    best = math.inf
    result = {}
    for p in sorted(counts):
        if not all(map(math.isfinite, p)):
            raise ValueError("nonfinite objective")
        if p[1] < best:
            result[p] = counts[p]
            best = p[1]
    return result


def nearest(points, candidates):
    """Both fronts ascend in x and descend in y. Nearest indices never decrease.

    For two candidates the squared-distance difference is affine and
    changes sign at most once along the query front. Split at the middle
    query and restrict both recursive searches. Keep the leftmost tie.
    """
    def visit(lo, hi, left, right):
        if lo >= hi:
            return
        if left == right:
            x, y = candidates[left]
            for i in range(lo, hi):
                a, b = points[i]
                dx, dy = x-a, y-b
                yield math.sqrt(dx*dx + dy*dy), left
            return
        mid = (lo + hi) // 2
        a, b = points[mid]
        best = math.inf
        for j in range(left, right + 1):
            x, y = candidates[j]
            dx, dy = x-a, y-b
            d = dx*dx + dy*dy
            if d < best:
                best, index = d, j
        yield from visit(lo, mid, left, index)
        yield math.sqrt(best), index
        yield from visit(mid + 1, hi, index, right)

    return visit(0, len(points), 0, len(candidates)-1)


def spread(points, ref):
    if len(points) < 2:
        return None
    gaps = [math.dist(a, b) for a, b in zip(points, points[1:])]
    total = math.fsum(gaps)
    mean = total / len(gaps)
    ends = math.dist(points[0], ref[0]) + math.dist(points[-1], ref[-1])
    if ends + total:
        return (ends + math.fsum(abs(d-mean) for d in gaps)) / (ends + total)
    return None


def quality(points, parts):
    """Input is the ordered unique output of front()."""
    points = list(points)
    area, top = 0.0, 1.1
    for x, y in points:
        if x < 1.1 and y < top:
            area += (1.1-x)*(top-y)
            top = y
    result = dict(hv=area, gd=None, igd=None, covered=0, spread=None)
    groups = [[] for _ in parts]
    if points:
        ref = [p for part in parts for p in part]
        forward = list(nearest(points, ref))
        result["gd"] = math.fsum(d for d, _ in forward) / len(points)
        reverse = [d for d, _ in nearest(ref, points)]
        result["igd"] = math.fsum(reverse) / len(ref)
        start = j = 0
        for k, part in enumerate(parts):
            end = start + len(part)
            result["covered"] += int(min(reverse[start:end]) <= 0.01)
            while j < len(points) and forward[j][1] < end:
                groups[k].append(points[j])
                j += 1
            start = end
    for i, group in enumerate(groups):
        name = "spread" if len(parts) == 1 else f"spread_{i+1}"
        result[name] = spread(group, parts[i])
    return result


if __name__ == "__main__":
    import sys
    freeze(Path(sys.argv[1]))
