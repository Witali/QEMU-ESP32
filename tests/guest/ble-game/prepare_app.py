"""Project diagnostic observations after the immutable real BLE app overlay.

Source transformation only. It never builds, runs a guest or changes SDK code.
"""
from pathlib import Path
from hashlib import sha256
import argparse
import json

INPUT_SHA256 = "1862cccb9ba2eb5d05229bfa661be9a12acdd492dab2ce03bfeb2af4254c51fc"


def project(raw):
    if sha256(raw).hexdigest() != INPUT_SHA256:
        raise ValueError("Exact immutable full-game BLE source projection required")
    text = raw.decode("utf-8")
    edits = []

    def replace(before, after):
        nonlocal text
        if text.count(before) != 1:
            raise ValueError("Unique diagnostic app source seam required")
        text = text.replace(before, after)
        edits.append((before, after))

    include = '#include "pm_game_bluetooth.h"\n'
    replace(include, include + '#ifdef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC\n'
            '#include "pm_game_ble_diag.h"\n#endif\n')
    arm = '    pm_game_bluetooth_arm(); /* Discard pairing/loading key edges. */\n'
    replace(arm, arm + '#ifdef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC\n'
            '    pm_game_ble_diag_handoff();\n#endif\n')
    merge = '            input.buttons|=bluetooth.buttons;\n'
    replace(merge, '#ifdef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC\n'
            '            pm_game_ble_diag_input(bluetooth.buttons,bluetooth.keycode);\n'
            '#endif\n' + merge)
    stop = '                pm_game_bluetooth_stop();\n'
    replace(stop, '#ifdef PM_BLE_EXTERNAL_HCI_DIAGNOSTIC\n'
            '                pm_game_ble_diag_stop();\n#endif\n' + stop)
    restored = text
    for before, after in reversed(edits):
        if restored.count(after) != 1:
            raise ValueError("Unique diagnostic app reversal required")
        restored = restored.replace(after, before, 1)
    if restored.encode() != raw:
        raise ValueError("All unrelated game/audio/rendering bytes must reverse exactly")
    return text.encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.input.resolve() == args.output.resolve():
        raise ValueError("Keep the root BLE projection unchanged")
    raw = args.input.read_bytes()
    result = project(raw)
    metadata = dict(inputSHA256=sha256(raw).hexdigest(), outputSHA256=sha256(result).hexdigest(),
                    exactReversal=True, compiled=False, guestStarted=False)
    sidecar = args.output.with_suffix('.source.json')
    if args.output.exists() != sidecar.exists():
        raise ValueError("Complete owned diagnostic derivative required")
    if args.output.exists():
        old = json.loads(sidecar.read_text())
        if old != metadata or sha256(args.output.read_bytes()).hexdigest() != metadata['outputSHA256']:
            raise ValueError("Existing generated diagnostic source drifted")
        return
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(result)
    sidecar.write_text(json.dumps(metadata, indent=2) + '\n')


if __name__ == "__main__":
    main()
