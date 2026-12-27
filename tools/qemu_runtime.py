#!/usr/bin/env python3
"""Snapshot and replace the repository-local Windows runtime, with rollback.

Only bin/ and share/ are replaced. Backups, packages and transaction journals
must live in this checkout's ignored .build directory. No build or download is
performed. Every displaced tree is retained, including after rollback.
"""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import stat
import uuid


TREES = ("bin", "share")


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            sha.update(block)
    return sha.hexdigest()


def inventory(root):
    result = {}
    for name in TREES:
        tree = root / name
        if not tree.is_dir():
            raise RuntimeError(f"Missing runtime directory: {name}")
        for path in [tree, *tree.rglob("*")]:
            info = path.lstat()
            if path.is_symlink() or getattr(info, "st_file_attributes", 0) & 0x400:
                raise RuntimeError("Runtime links/reparse points are unsupported")
            if stat.S_ISREG(info.st_mode):
                result[path.relative_to(root).as_posix()] = digest(path)
            elif not stat.S_ISDIR(info.st_mode):
                raise RuntimeError("Runtime contains a non-regular file")
    return result


def write_json(path, value):
    with path.open("x", encoding="utf-8", newline="\n") as stream:
        json.dump(value, stream, indent=2, sort_keys=True)
        stream.write("\n")


def task_path(root, path):
    root = root.resolve(strict=True)
    path = path.resolve()
    if not path.is_relative_to(root / ".build") or path == root / ".build":
        raise RuntimeError("Runtime state must be below this checkout's .build/")
    return path


def snapshot(root, output):
    output = task_path(root, output)
    before = inventory(root)
    output.mkdir(parents=True, exist_ok=False)
    for name in TREES:
        shutil.copytree(root / name, output / name)
    if inventory(output) != before or inventory(root) != before:
        raise RuntimeError("Runtime changed during backup; no activation allowed")
    write_json(output / "snapshot.json", {"files": before})
    return before


def load_snapshot(root, backup):
    backup = task_path(root, backup)
    saved = json.loads((backup / "snapshot.json").read_text())["files"]
    if inventory(backup) != saved:
        raise RuntimeError("Backup hashes do not match; nothing was replaced")
    return backup, saved


def replace(root, source, journal, expected_current):
    """Stage first; reverse partial directory swaps if any rename fails."""
    expected = inventory(source)
    if inventory(root) != expected_current:
        raise RuntimeError("Installed files changed; nothing was replaced")
    journal.mkdir(exist_ok=False)
    stage, displaced = journal / "stage", journal / "displaced"
    stage.mkdir()
    displaced.mkdir()
    for name in TREES:
        shutil.copytree(source / name, stage / name)
    if inventory(stage) != expected or inventory(root) != expected_current:
        raise RuntimeError("Files changed while staging; nothing was replaced")
    moved = []
    try:
        for name in TREES:
            (root / name).rename(displaced / name)
            moved.append(name)
            (stage / name).rename(root / name)
        if inventory(root) != expected:
            raise RuntimeError("Activated runtime hashes do not match")
        write_json(journal / "result.json", {"files": expected})
    except BaseException:
        # Keep failed candidates as evidence instead of deleting any tree.
        for name in reversed(moved):
            if (root / name).exists():
                (root / name).rename(journal / ("failed-" + name))
            (displaced / name).rename(root / name)
        if inventory(root) != expected_current:
            raise RuntimeError(f"Recovery requires inspection of {journal}")
        raise
    return expected


def activate(root, backup, package):
    backup, old = load_snapshot(root, backup)
    package = task_path(root, package)
    if (backup / "installed.json").exists():
        raise RuntimeError("This backup already has an activation receipt")
    files = replace(root, package, backup / "activation", old)
    write_json(backup / "installed.json", {"files": files})
    return files


def restore(root, backup):
    backup, old = load_snapshot(root, backup)
    receipt = backup / "installed.json"
    if not receipt.exists():
        # A receipt-write failure after a successful swap must remain reversible.
        receipt = backup / "activation/result.json"
    installed = json.loads(receipt.read_text())["files"]
    files = replace(root, backup, backup / ("restore-" + uuid.uuid4().hex),
                    installed)
    if files != old:
        raise RuntimeError("Restored runtime differs from snapshot")
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("snapshot", "activate", "restore"))
    parser.add_argument("--root", type=Path,
                        default=Path(__file__).resolve().parents[1])
    parser.add_argument("--backup", type=Path, required=True)
    parser.add_argument("--package", type=Path)
    args = parser.parse_args()
    root = args.root.resolve(strict=True)
    if args.action == "snapshot":
        files = snapshot(root, args.backup)
    elif args.action == "activate":
        if args.package is None:
            parser.error("activate requires --package")
        files = activate(root, args.backup, args.package)
    else:
        files = restore(root, args.backup)
    print(json.dumps({"action": args.action, "filesVerified": len(files)}))


if __name__ == "__main__":
    main()
