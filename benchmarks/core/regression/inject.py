"""Add opt-in fault sites to private copies. Leave the counter instrumentation intact."""
from pathlib import Path
import sys

source, dest = map(Path, sys.argv[1:])
text = source.read_text(encoding="latin1")


def replace(old, new):
    global text
    if text.count(old) != 1:
        raise ValueError(f"review K6 injection at {old}")
    text = text.replace(old, new)


if source.name == "ga_core.c":
    # The first removal in K3 is from the middle by rank. Repeat the
    # actual stores through a volatile pointer before the ordinary shift.
    loop = "for (i=rank; i<pop->size; i++)"
    body = "{ meter.copies++; pop->entity_iarray[i] = pop->entity_iarray[i+1]; }"
    replace(loop + "\n    " + body, """{
    static int tested;
    const char *fault = tested ? NULL : getenv("K6_FAULT");
    tested = 1;
    if (fault && !strcmp(fault, "lookup")) (void)ga_get_entity_id(pop, dying);
    for (i=rank; i<pop->size; i++) {
      if (fault && !strcmp(fault, "shift"))
        """ + body.replace("pop->entity_iarray[i] =", "((entity *volatile *)pop->entity_iarray)[i] =") +
            "\n      " + body + "\n    }\n  }")
elif source.name == "trajectory.c":
    anchor = "    ++calls;\n    if (binary) {"
    replace(anchor, """    ++calls;
    if (calls == 1 && getenv("K6_FAULT") && !strcmp(getenv("K6_FAULT"), "evaluation"))
        CHECK(evaluate(p,e));
    if (binary) {""")
else:
    raise ValueError(source)
dest.write_bytes(text.encode("latin1"))
