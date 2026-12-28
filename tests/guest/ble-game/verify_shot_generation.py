"""Compare generated source modes with the retained pre-change engine.

Runs only the immutable Python source generator. No configure, compiler,
target program, SDK tool, emulator or resource encoder is invoked.
"""
from pathlib import Path
from hashlib import sha256
import argparse
import json
import subprocess
import sys

from prepare_shots import SOURCE, MODES


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def tree(folder):
    return {str(path.relative_to(folder)).replace("\\", "/"): digest(path)
            for path in folder.rglob("*") if path.is_file()}


def inputs(project):
    source = json.loads((project / "DIAGNOSTIC_SOURCE.json").read_text())
    if source["sourceCommit"] != SOURCE or len(source["originalPins"]) != 1081:
        raise ValueError("Exact narrowed source export required")
    expected = dict(source["originalPins"])
    expected.update({name: change["generatedSHA256"]
                     for name, change in source["changes"].items()})
    expected.update(source["addedFiles"])
    expected["tools/prepare_ble_game_diag_app.py"] = source["appProjectorSHA256"]
    actual = {name: digest(project / name) for name in expected}
    if actual != expected:
        raise ValueError("Exported source input drift")
    return actual


def verify(root, reference):
    task = Path(__file__).resolve().parents[3]
    root, reference = root.resolve(), reference.resolve()
    report = root / "source-comparison.json"
    if not root.is_relative_to((task / ".build").resolve()) or report.exists():
        raise ValueError("Fresh task-owned comparison report required")
    reference_before = tree(reference)
    if not reference_before or "shots.h" not in reference_before:
        raise ValueError("Complete retained engine reference required")
    records, generated = {}, {}
    for mode, size in MODES.items():
        project = root / mode / "project"
        source = json.loads((project / "DIAGNOSTIC_SOURCE.json").read_text())
        if source["shotStorage"] != mode:
            raise ValueError("Mode-bound source identity required")
        before = inputs(project)
        output = project / "build/shot-source-check/engine"
        if output.exists():
            raise ValueError("Fresh generated-source output required")
        command = [sys.executable, "-B", str(project / "tools/prepare_original_engine.py"),
                   "--output", str(output), "--packed-required", "--metadata-lookup-reuse",
                   "--shot-storage", mode]
        run = subprocess.run(command, cwd=project, capture_output=True, timeout=60)
        (root / (mode + ".stdout.log")).write_bytes(run.stdout)
        (root / (mode + ".stderr.log")).write_bytes(run.stderr)
        if run.returncode:
            raise ValueError("Source generator failed; retain first local logs")
        if inputs(project) != before:
            raise ValueError("Generator changed source inputs")
        generated[mode] = tree(output)
        records[mode] = dict(expectedXtensa32ShotBytes=size,
            headerSHA256=generated[mode].get("shots.h"),
            manifestSHA256=generated[mode].get("manifest.json"),
            generatedFiles=len(generated[mode]), inputFilesChecked=len(before),
            sourceInputsUnchanged=True, targetAbiMeasured=False)
    if generated["Original"] != reference_before or tree(reference) != reference_before:
        raise ValueError("Original generation differs from retained reference")
    for mode in ("Bitfields", "Compact16"):
        if generated[mode].keys() != generated["Original"].keys():
            raise ValueError("Candidate generated-file set changed")
        changed = sorted(name for name in generated[mode]
                         if generated[mode][name] != generated["Original"][name])
        if changed != ["manifest.json", "shots.h"]:
            raise ValueError("Candidate changed an undeclared generated source")
        records[mode]["changedGeneratedFiles"] = changed
    result = dict(scope="Pure generated-source comparison, not target/runtime equivalence",
        sourceCommit=SOURCE, originalEqualsRetainedGeneration=True,
        retainedReferenceUnchanged=True, modes=records,
        sourceGeneratorOnly=True, resourcesReencoded=False, compiled=False,
        configured=False, guestStarted=False, targetAbiMeasured=False,
        productionHandlerEquivalenceProven=False, gameplayPixelEquivalenceProven=False)
    report.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8", newline="\n")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--projects", type=Path, required=True)
    parser.add_argument("--reference-engine", type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(verify(args.projects, args.reference_engine)))
