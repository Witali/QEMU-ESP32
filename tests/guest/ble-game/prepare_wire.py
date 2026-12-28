"""Export matched Original/SharedMapped wire-palette target source; never build.

Compact16 composition is deliberately absent. The selected firmware authority
does not contain that producer, and runtime repair is not established here.
"""
from pathlib import Path
from hashlib import sha256
import argparse
import json
import subprocess

from prepare import Projection, replacements, selected_file

BASE = "46d29306db6e813d2f7faadc73a61279c5829666"
SOURCE = "71baaa8fc8de25fbda7ad6988d18b9b0efef9269"
FOLLOWUP = "ac5ecf6a7796048681d1704f997a787e9e59715a"
REQUIRED = {
    "configs/graphics/palette-storage.cmake",
    "configs/graphics/game-wire-palette.cmake",
    "profiles/powermanga-hybrid/game_wire_palette.cmake",
    "tools/game_wire_palette.py", "tools/game_wire_palette_selection.py",
    "tools/palette_storage_selection.py", "tools/prepare_palette_hot_frame_hooks.py",
    "qemu/package.py", "vendor/powermanga/graphics/256_colors_palette.bin",
}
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
    "games/powermanga/hybrid/pm_game_wire_abi.c": "pm_game_wire_abi.c",
}


def git(firmware, *args):
    return subprocess.check_output(["git", *args], cwd=firmware)


def source_names(firmware):
    for revision in (BASE, SOURCE, FOLLOWUP):
        if git(firmware, "rev-parse", revision + "^{commit}").decode().strip() != revision:
            raise ValueError("Exact immutable source authority required")
    subprocess.run(["git", "merge-base", "--is-ancestor", BASE, SOURCE],
                   cwd=firmware, check=True)
    subprocess.run(["git", "merge-base", "--is-ancestor", SOURCE, FOLLOWUP],
                   cwd=firmware, check=True)
    baseline = git(firmware, "ls-tree", "-r", "--name-only", BASE).decode().splitlines()
    names = {name for name in baseline if selected_file(name)}
    if len(names) != 1079 or REQUIRED & names:
        raise ValueError("Exact old source-name domain plus nine additions required")
    names |= REQUIRED
    current = set(git(firmware, "ls-tree", "-r", "--name-only", SOURCE).decode().splitlines())
    if not names <= current:
        raise ValueError("Complete wire/palette source closure required")
    changed = set(git(firmware, "diff", "--name-only", SOURCE, FOLLOWUP).decode().splitlines())
    if names & changed:
        raise ValueError("Follow-up must not change the selected target source domain")
    return sorted(names)


def export(firmware, output, mode):
    here = Path(__file__).resolve().parent
    task = here.parents[2]
    output = output.resolve()
    if mode not in ("Converted", "Flash") or output.exists() or not output.is_relative_to((task / ".build").resolve()):
        raise ValueError("Fresh ignored task output and explicit wire mode required")
    names = source_names(firmware)
    output.mkdir(parents=True)
    pins, originals = {}, {}
    with subprocess.Popen(["git", "cat-file", "--batch"], cwd=firmware,
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL) as reader:
        for name in names:
            reader.stdin.write((SOURCE + ":" + name + "\n").encode())
            reader.stdin.flush()
            fields = reader.stdout.readline().split()
            if len(fields) != 3 or fields[1] != b"blob":
                raise ValueError("Immutable regular source blob required")
            size = int(fields[2]); raw = reader.stdout.read(size)
            if len(raw) != size or reader.stdout.read(1) != b"\n":
                raise ValueError("Complete immutable source blob required")
            pins[name] = sha256(raw).hexdigest()
            path = output / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(raw)
            if name in SEAMS:
                originals[name] = raw
        reader.stdin.close()
        if reader.wait(timeout=10) != 0:
            raise ValueError("Source reader did not close naturally")
    edits = replacements(originals)
    root = Projection(edits["CMakeLists.txt"])
    root.replace("project(powermanga_ble_game_uart2_diag)",
        'if(NOT PM_ENGINE_PALETTE_STORAGE STREQUAL "SharedMapped" OR\n'
        '   NOT PM_ENGINE_GAME_WIRE_PALETTE STREQUAL "' + mode + '")\n'
        '  message(FATAL_ERROR "Exact matched wire-palette selection required")\n'
        'endif()\n'
        'if(DEFINED PM_ENGINE_SHOT_STORAGE AND NOT PM_ENGINE_SHOT_STORAGE STREQUAL "Original")\n'
        '  message(FATAL_ERROR "This firmware source is Original; no Compact16 composition")\n'
        'endif()\nproject(powermanga_ble_game_wire_uart2_diag)')
    edits["CMakeLists.txt"] = root.finish()
    wiring = Projection(edits["profiles/powermanga-hybrid/bluetooth_keyboard.cmake"])
    before = '    target_sources(${COMPONENT_LIB} PRIVATE "${PROJECT_DIR}/games/powermanga/hybrid/pm_game_ble_diag.c")\n'
    wiring.replace(before, before +
        '    target_sources(${COMPONENT_LIB} PRIVATE "${PROJECT_DIR}/games/powermanga/hybrid/pm_game_wire_abi.c")\n'
        '    target_compile_definitions(${COMPONENT_LIB} PRIVATE PM_GAME_WIRE_PALETTE_TARGET_ABI=1)\n')
    edits["profiles/powermanga-hybrid/bluetooth_keyboard.cmake"] = wiring.finish()
    config_extra = (here / "templates/external-hci.defaults").read_bytes()
    edits["configs/input/ble-compatible.defaults"] = originals["configs/input/ble-compatible.defaults"] + b"\n" + config_extra
    for name, raw in edits.items():
        (output / name).write_bytes(raw)
    for name, template in ADDED.items():
        path = output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes((here / "templates" / template).read_bytes())
    app_tool = output / "tools/prepare_ble_game_diag_app.py"
    app_tool.write_bytes((here / "prepare_app.py").read_bytes())
    receipt = dict(scope="Source-only matched Original/SharedMapped wire-palette export",
        sourceCommit=SOURCE, sourceNameAuthority=BASE,
        ownerFollowupCommit=FOLLOWUP, followupChangesNoSelectedSource=True,
        originalPins=pins, selectedSourceFiles=len(pins), requiredAdditionalSources=sorted(REQUIRED),
        gameWirePalette=mode, paletteStorage="SharedMapped", sourceProvidedShotStorage="Original",
        compact16Composed=False, expectedTargetShotBytes=72, expectedAlignment=4,
        targetAbiMeasured=False, compilerGuardUnitAdded=True,
        changes={name: dict(originalSHA256=pins[name],
                 generatedSHA256=sha256(raw).hexdigest(), exactReversal=True)
                 for name, raw in edits.items()},
        addedFiles={name: sha256((output / name).read_bytes()).hexdigest() for name in ADDED},
        appProjectorSHA256=sha256(app_tool.read_bytes()).hexdigest(),
        qemuPackageIncludedAsSourceIdentityOnly=True, legacyLauncherExecuted=False,
        heapObserverIncluded=False, originalEnginePopulationPreserved=28,
        historicalResearchExported=False, privateDescriptorExported=False,
        resourcesReencoded=False, fullSoundRequired=True, securityPolicy="Compatible",
        CONFIG_PM_QEMU=False, realControllerDisabledHost=True,
        sdkModified=False, compiled=False, guestStarted=False, repairAccepted=False)
    record = output / "DIAGNOSTIC_SOURCE.json"
    record.write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8", newline="\n")
    return dict(sourceMapSHA256=sha256(record.read_bytes()).hexdigest(),
                sourceCommit=SOURCE, selectedSourceFiles=len(pins),
                gameWirePalette=mode, shotStorage="Original", compiled=False, guestStarted=False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--firmware", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--wire-palette", choices=("Converted", "Flash"), required=True)
    args = parser.parse_args()
    print(json.dumps(export(args.firmware, args.output, args.wire_palette)))
