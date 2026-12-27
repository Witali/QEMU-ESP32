"""Failure and rollback controls for the local runtime transaction."""

import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location(
    "qemu_runtime", Path(__file__).resolve().parents[1] / "tools/qemu_runtime.py")
runtime = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(runtime)


class RuntimeTransactionTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.backup = self.root / ".build/backup"
        self.package = self.root / ".build/package"
        for base, value in ((self.root, b"old"), (self.package, b"new")):
            for name in runtime.TREES:
                (base / name).mkdir(parents=True)
                (base / name / "fixture").write_bytes(value)
        self.old = runtime.inventory(self.root)
        runtime.snapshot(self.root, self.backup)

    def test_exact_restore_preserves_displaced_candidate(self):
        new = runtime.inventory(self.package)
        runtime.activate(self.root, self.backup, self.package)
        self.assertEqual(runtime.inventory(self.root), new)
        runtime.restore(self.root, self.backup)
        self.assertEqual(runtime.inventory(self.root), self.old)
        displaced = list(self.backup.glob("restore-*/displaced"))
        self.assertEqual(len(displaced), 1)
        self.assertEqual(runtime.inventory(displaced[0]), new)

    def test_tampered_backup_refuses_activation(self):
        (self.backup / "bin/fixture").write_bytes(b"tampered")
        with self.assertRaisesRegex(RuntimeError, "Backup hashes"):
            runtime.activate(self.root, self.backup, self.package)
        self.assertEqual(runtime.inventory(self.root), self.old)

    def test_later_user_changes_refuse_restore(self):
        runtime.activate(self.root, self.backup, self.package)
        (self.root / "bin/user-file").write_bytes(b"keep")
        changed = runtime.inventory(self.root)
        with self.assertRaisesRegex(RuntimeError, "Installed files changed"):
            runtime.restore(self.root, self.backup)
        self.assertEqual(runtime.inventory(self.root), changed)

    def test_second_tree_failure_restores_first(self):
        rename = Path.rename

        def fail_second(path, target):
            if path == self.backup / "activation/stage/share":
                raise OSError("simulated interrupted activation")
            return rename(path, target)

        with patch.object(Path, "rename", fail_second):
            with self.assertRaisesRegex(OSError, "simulated"):
                runtime.activate(self.root, self.backup, self.package)
        self.assertEqual(runtime.inventory(self.root), self.old)
        self.assertEqual(runtime.inventory(self.backup), self.old)

    def test_state_outside_checkout_is_rejected(self):
        with self.assertRaisesRegex(RuntimeError, "below this checkout"):
            runtime.snapshot(self.root, self.root.parent / "outside-backup")

    def test_final_receipt_failure_still_allows_restore(self):
        write_json = runtime.write_json

        def fail_final(path, value):
            if path.name == "installed.json":
                raise OSError("simulated receipt failure")
            return write_json(path, value)

        with patch.object(runtime, "write_json", fail_final):
            with self.assertRaisesRegex(OSError, "receipt failure"):
                runtime.activate(self.root, self.backup, self.package)
        runtime.restore(self.root, self.backup)
        self.assertEqual(runtime.inventory(self.root), self.old)


if __name__ == "__main__":
    unittest.main()
