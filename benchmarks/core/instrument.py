"""Generate one private translation unit. Fail if the measured code moves."""
from pathlib import Path
import sys


def replace(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"expected exactly one occurrence of {old}")
    return text.replace(old, new)


def instrument(source):
    text = source.read_text(encoding="latin1")
    meter = "((k1_meter *)pop->data)"
    if source.name == "ga_optim.c":
        start = text.index("GAULFUNC int ga_evolution(")
        end = text.index("return generation;", start)
        body = text[start:end]
        for i, call in enumerate(("gaul_population_fill(pop, pop->stable_size - pop->size);",
                                  "gaul_ensure_evaluations(pop);", "gaul_rank_evaluated(pop);",
                                  "gaul_crossover(pop);", "gaul_mutation(pop);",
                                  "gaul_adapt_and_evaluate(pop);", "gaul_survival(pop);")):
            body = replace(body, call, "{ double t = k1_ms(); " + call +
                           f" {meter}->phase[{i}] += k1_ms() - t; }}")
        text = text[:start] + body + text[end:]
    elif source.name == "ga_core.c":
        hit = "if (pop->entity_array[id] == e) return id;"
        text = replace(text, hit, "if (pop->entity_array[id] == e) { " +
                       f"{meter}->lookups++; {meter}->slots += id + 1; return id; }}")
        loop = "for (i=rank; i<pop->size; i++)"
        text = replace(text, loop, f"{meter}->removed++; {meter}->shifts += pop->size - rank; " + loop)
    else:
        raise ValueError(source)
    return '#include "meter.h"\n' + text


if __name__ == "__main__":
    Path(sys.argv[2]).write_bytes(instrument(Path(sys.argv[1])).encode("latin1"))
