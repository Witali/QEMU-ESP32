"""Export mode-bound full-game UART2 source projects without building them.

The source-name authority is the retained full-game source commit, not the
expanded research tree. Only two required shot-selector modules are added.
"""
from pathlib import Path
from hashlib import sha256
import argparse
import json
import subprocess

from prepare import Projection, replacements, selected_file

BASE = "46d29306db6e813d2f7faadc73a61279c5829666"
SOURCE = "df470c231c08dde29f78b3e00c85edd16de85251"
MODES = {"Original": 72, "Bitfields": 68, "Compact16": 64}
REQUIRED = {"tools/shot_storage.py", "tools/shot_storage_selection.py"}
SEAMS = {
    "CMakeLists.txt", "components/pm_bt_keyboard/CMakeLists.txt",
    "components/pm_bt_keyboard/controller/pm_ble_game.c",
    "profiles/powermanga-hybrid/bluetooth_keyboard.cmake",
    "games/powermanga/hybrid/pm_game_bluetooth.c",
    "configs/input/ble-compatible.defaults",
}
ADDED = {
    "components/pm_bt_keyboard/controller/pm_ble_game_diag.c": "pm_ble_game_diag.c",
    "components/pm_bt_keyboard/include/pm_ble_game_diag.h": "pm_ble_game_diag.h",
    "games/powermanga/hybrid/pm_game_ble_diag.c": "pm_game_ble_diag.c",
    "games/powermanga/hybrid/pm_game_ble_diag.h": "pm_game_ble_diag.h",
}


def git(firmware, *args):
    return subprocess.check_output(["git", *args], cwd=firmware)


def source_names(firmware):
    for revision in (BASE, SOURCE):
        actual = git(firmware, "rev-parse", revision + "^{commit}").decode().strip()
        if actual != revision:
            raise ValueError("Exact immutable source commit required")
    subprocess.run(["git", "merge-base", "--is-ancestor", BASE, SOURCE],
                   cwd=firmware, check=True)
    baseline = git(firmware, "ls-tree", "-r", "--name-only", BASE).decode().splitlines()
    names = {name for name in baseline if selected_file(name)}
    if len(names) != 1079 or REQUIRED & names:
        raise ValueError("Exact retained source-name authority required")
    current = git(firmware, "ls-tree", "-r", "--name-only", SOURCE).decode().splitlines()
    if not names.union(REQUIRED).issubset(current):
        raise ValueError("Complete selected source closure required")
    return sorted(names.union(REQUIRED))


def export(firmware, output, mode):
    here = Path(__file__).resolve().parent
    task = here.parents[2]
    output = output.resolve()
    if mode not in MODES or output.exists() or not output.is_relative_to((task / ".build").resolve()):
        raise ValueError("Named mode and fresh ignored task output required")
    names = source_names(firmware)
    originals, pins = {}, {}
    output.mkdir(parents=True)
    with subprocess.Popen(["git", "cat-file", "--batch"], cwd=firmware,
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL) as reader:
        for name in names:
            reader.stdin.write((SOURCE + ":" + name + "\n").encode())
            reader.stdin.flush()
            fields = reader.stdout.readline().split()
            if len(fields) != 3 or fields[1] != b"blob":
                raise ValueError("Selected source blob required")
            data = reader.stdout.read(int(fields[2]))
            if len(data) != int(fields[2]) or reader.stdout.read(1) != b"\n":
                raise ValueError("Complete immutable blob required")
            pins[name] = sha256(data).hexdigest()
            target = output / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
            if name in SEAMS:
                originals[name] = data
        reader.stdin.close()
        if reader.wait(timeout=10) != 0:
            raise ValueError("Immutable source reader failed")

    edits = replacements(originals)
    root = Projection(edits["CMakeLists.txt"])
    root.replace("project(powermanga_ble_game_uart2_diag)",
        'if(NOT PM_ENGINE_SHOT_STORAGE STREQUAL "' + mode + '")\n'
        '  message(FATAL_ERROR "Exact named diagnostic shot mode required")\n'
        'endif()\nproject(powermanga_ble_game_uart2_diag)')
    edits["CMakeLists.txt"] = root.finish()
    config_extra = (here / "templates/external-hci.defaults").read_bytes()
    config = originals["configs/input/ble-compatible.defaults"]
    edits["configs/input/ble-compatible.defaults"] = config + b"\n" + config_extra
    if edits["configs/input/ble-compatible.defaults"].removesuffix(b"\n" + config_extra) != config:
        raise ValueError("Exact diagnostic configuration reversal required")
    for name, data in edits.items():
        (output / name).write_bytes(data)
    for name, template in ADDED.items():
        target = output / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes((here / "templates" / template).read_bytes())
    app_tool = output / "tools/prepare_ble_game_diag_app.py"
    app_tool.write_bytes((here / "prepare_app.py").read_bytes())

    receipt = dict(
        scope="Source-only mode-bound full-game UART2 projection",
        sourceCommit=SOURCE, sourceNameAuthority=BASE,
        selectedSourceFiles=len(pins), originalPins=pins,
        requiredAdditionalSources=sorted(REQUIRED),
        shotStorage=mode, requiredBuildArguments=["-ShotStorage", mode],
        expectedXtensa32ShotBytes=MODES[mode], expectedAlignment=4,
        targetAbiMeasured=False, capacity=400, floatTypeUnchanged=True,
        changes={name: dict(originalSHA256=pins[name],
                  generatedSHA256=sha256(data).hexdigest(), exactReversal=True)
                 for name, data in edits.items()},
        modeGuardReversesToPriorDiagnosticProjection=True,
        addedFiles={name: sha256((output / name).read_bytes()).hexdigest() for name in ADDED},
        appProjectorSHA256=sha256(app_tool.read_bytes()).hexdigest(),
        CONFIG_PM_QEMU=False, realControllerDisabledHost=True,
        historicalResearchExported=False, privateDescriptorExported=False,
        resourcesReencoded=False, fullSoundRequired=True, securityPolicy="Compatible",
        sdkModified=False, compiled=False, guestStarted=False,
        gameplayPixelEquivalenceProven=False, productionHandlerEquivalenceProven=False)
    record = output / "DIAGNOSTIC_SOURCE.json"
    record.write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8", newline="\n")
    return dict(sourceCommit=SOURCE, shotStorage=mode, selectedSourceFiles=len(pins),
                sourceMapSHA256=sha256(record.read_bytes()).hexdigest(),
                compiled=False, guestStarted=False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--firmware", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--shot-storage", choices=tuple(MODES), required=True)
    args = parser.parse_args()
    print(json.dumps(export(args.firmware, args.output, args.shot_storage)))
