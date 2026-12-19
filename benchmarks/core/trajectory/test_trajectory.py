"""Exercise first-difference diagnostics against real, unmodified event streams."""
import sys
from pathlib import Path

from run import FIELDS, check, first, load


def test(archive):
    tests = [("daughter", "mother", "mother"), ("select_two", "father", "father"),
             ("release", "id", "id"), ("member", "rank", "rank"),
             ("mutate", "genome", "genome[0]"), ("evaluate", "fitness", "fitness"),
             ("evaluate", "vector", "vector[0]"), ("boundary", "rng", "rng[0]"),
             ("stop_one", "event", "event")]
    rows = load(archive / "zdt3-100-12345678.csv.gz")
    check(first(rows, rows) is None, "false positive")
    for event, field, expected in tests:
        i = next(i for i, r in enumerate(rows) if r[0] == "1" and r[1] == event)
        j = FIELDS.index(field)
        altered = rows.copy()
        altered[i] = rows[i].copy()
        value = altered[i][j]
        altered[i][j] = ("0" if value[0] != "0" else "1") + value[1:]
        altered.pop()  # A later difference must not obscure the first one.
        result = first(rows, altered)
        check(result["field"] == expected and result["record"] == i+1 and
              result["generation"] == "1" and result["id"] == rows[i][2], result)
    check(first(rows, rows[:-1])["field"] == "length", "missing final member")
    print("Nine altered fields, truncation and identical replay OK")


if __name__ == "__main__":
    test(Path(sys.argv[1]))
