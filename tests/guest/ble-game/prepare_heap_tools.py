"""Project only the pinned generated malloc-failure site for heap observation."""
from pathlib import Path
from hashlib import sha256
import argparse

PREIMAGE = "0b33cb314b2b2d98293e36bfd5231451748ba38afde976dc3f75e9e9b5adb8e2"
EDITS = (
    (b'#include "pm_engine_internal.h"\n',
     b'#include "pm_engine_internal.h"\n#include "pm_game_heap_failure.h"\n'),
    (b'  addr = (char *) malloc (memsize);\n  if (addr == NULL)\n    {\n',
     b'  addr = (char *) malloc (memsize);\n  if (addr == NULL)\n    {\n'
     b'      pm_game_heap_failure (memsize);\n'),
)


def project(raw):
    if sha256(raw).hexdigest() != PREIMAGE:
        raise ValueError("Exact generated tools.c preimage required")
    result = raw
    for before, after in EDITS:
        if result.count(before) != 1:
            raise ValueError("Unique malloc-failure seam required")
        result = result.replace(before, after, 1)
    restored = result
    for before, after in reversed(EDITS):
        if restored.count(after) != 1:
            raise ValueError("Unique diagnostic reversal required")
        restored = restored.replace(after, before, 1)
    if restored != raw:
        raise ValueError("Unrelated allocation code changed")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    source, output = args.input.resolve(), args.output.resolve()
    if source == output or source.name != "tools.c" or output.name != "tools.c":
        raise ValueError("Separate tools.c operand required")
    result = project(source.read_bytes())
    output.parent.mkdir(parents=True, exist_ok=True)
    # CMake may configure twice. Reuse only the exact same projection.
    if output.exists() and output.read_bytes() != result:
        raise ValueError("Existing unrelated diagnostic output")
    output.write_bytes(result)
