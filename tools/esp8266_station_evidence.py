# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure evidence checks for the current source-bound ESP8266 station fixture."""

import hashlib
import re

INITIAL_HOST1_COMPLETION = "esp8266.sar: approximate I2C complete 0x1280062"
MAX_LOG_CHARACTERS = 4 * 1024**2
# Exact selected LF source; compilation/collection is a separate gate.
SAR_SOURCE_SHA256 = "ed00e72c521a933090ff079fa39c0ab5ae3e6fd6748c783c20533133e05c6d02"


def require_initial_host1_completion(result, log, sar_source):
    """Require the actual initial command event and a typed post-stop counter.

    In the selected SAR source, block0x62 is admitted only on host1, and this
    line is emitted after that command completes. Callers must bind that
    source and the exact guest log. This is model evidence, not radio proof.

    The read-only QOM count belongs to the device lifetime at the later stop.
    A guest reset after the captured first panic may clear it; it is not an
    atomic counter snapshot from the first panic frame. Never replace its
    actual value or infer physical timing/reset behavior from these fields.
    """
    if result.get("experimentalRfI2cHost1Approx") is not True:
        raise RuntimeError("Explicit host1 approximation required")
    if type(sar_source) is not bytes or hashlib.sha256(sar_source).hexdigest() != SAR_SOURCE_SHA256:
        raise RuntimeError("Exact compiled SAR source authority required")
    count = result.get("modelRfI2cHost1Completions")
    if type(count) is not int or not 0 <= count <= 0xffffffff:
        raise RuntimeError("Typed post-stop host1 uint32 counter required")
    if type(log) is not str or len(log) > MAX_LOG_CHARACTERS:
        raise RuntimeError("Bounded textual model log required")
    lines = log.splitlines()
    events = [index for index, line in enumerate(lines) if line == INITIAL_HOST1_COMPLETION]
    if not events:
        raise RuntimeError("Actual initial host1 completion event required")
    rejected = []
    for index, line in enumerate(lines):
        match = re.fullmatch(r"Invalid (read|write) at addr (0x[0-9a-fA-F]+), size (\d+)(?:,.*)?", line)
        if match:
            rejected.append((index, dict(operation=match[1], address=hex(int(match[2], 16)),
                                         bytes=int(match[3]))))
    first = rejected[0][1] if rejected else None
    if result.get("firstInvalidAccess") != first:
        raise RuntimeError("Recorded first generic rejection differs from actual log")
    before = sum(index < rejected[0][0] for index in events) if rejected else None
    if rejected and not before:
        raise RuntimeError("Initial host1 completion must precede first generic rejection")
    return dict(initialCommandCompletionEvents=len(events), postStopCounter=count,
                firstGenericRejection=first, completionsBeforeFirstGenericRejection=before,
                counterScope="device lifetime at post-stop inspection",
                firstPanicCounterSnapshot=False, physicalBehaviorQualified=False)
