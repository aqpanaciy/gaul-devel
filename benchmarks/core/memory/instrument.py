"""Count actual loop iterations in the private entity study."""
import sys
from pathlib import Path

source = Path(sys.argv[1]).read_text(encoding="latin1")


def inject(anchor, replacement, expected=1):
    global source
    if source.count(anchor) != expected:
        raise ValueError(f"Review K3 instrumentation at {anchor}")
    source = source.replace(anchor, replacement)


for key, limit in (("id", "max_size"), ("rank", "size")):
    loop = f"while ({key} < pop->{limit})"
    inject(loop, f"meter.{key}_calls++;\n  {loop}", 2)
    test = f"if (pop->entity_{'i' if key == 'rank' else ''}array[{key}] == "
    inject(test, f"meter.{key}_slots++;\n    {test}", 2)
loop = "while (pop->entity_array[pop->free_index]!=NULL)"
inject(loop, "meter.free_calls++;\n  while (++meter.free_slots, pop->entity_array[pop->free_index]!=NULL)")
shift = "pop->entity_iarray[i] = pop->entity_iarray[i+1];"
inject(shift, "{ meter.copies++; " + shift + " }", 2)
inject("for (i=ga_get_entity_rank(pop, dying);", "meter.sentinels++;\n  for (i=ga_get_entity_rank(pop, dying);")
inject("new_max_size = (pop->max_size * 3)/2 + 1;",
       "meter.growths++;\n    new_max_size = (pop->max_size * 3)/2 + 1;")
Path(sys.argv[2]).write_text(source, encoding="latin1")
