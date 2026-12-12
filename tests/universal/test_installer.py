# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Tests for the universal installer and uninstaller (packaging/universal).

Each test runs against a throwaway HOME and XDG_CONFIG_HOME: the scripts
compute their paths at import, so they are loaded fresh after the
environment is set. Nothing outside the temporary tree is touched.
"""

import importlib.util
import os
import stat
import sys
import tempfile
import textwrap
import unittest
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parents[2] / "packaging" / "universal"


def load(name: str):
    spec = importlib.util.spec_from_file_location(f"appgrid_{name}", SCRIPTS / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class InstallerTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.home = Path(self.tmp.name)
        self.saved = {k: os.environ.get(k) for k in ("HOME", "XDG_CONFIG_HOME", "PATH")}
        os.environ["HOME"] = str(self.home)
        os.environ["XDG_CONFIG_HOME"] = str(self.home / "cfg")
        self.install = load("install")
        self.uninstall = load("uninstall")

    def tearDown(self):
        for key, value in self.saved.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value
        self.tmp.cleanup()

    # --- the allowlists a tampered MANIFEST must not get past ---

    def test_safe_rel_rejects_escape(self):
        self.assertEqual(self.install.safe_rel("share/appgrid/MANIFEST"),
                         (self.home / ".local/share/appgrid/MANIFEST").resolve())
        with self.assertRaises(SystemExit):
            self.install.safe_rel("../../etc/passwd")

    def test_safe_extra_takes_only_our_files(self):
        for module in (self.install, self.uninstall):
            env = self.home / "cfg/plasma-workspace/env/appgrid-user-local.sh"
            autostart = self.home / "cfg/autostart/dev.xarbit.appgrid.autostart.desktop"
            self.assertEqual(module.safe_extra(str(env)), env.resolve())
            self.assertEqual(module.safe_extra(str(autostart)), autostart.resolve())
            with self.assertRaises(SystemExit):
                module.safe_extra("/etc/passwd")
            with self.assertRaises(SystemExit):
                module.safe_extra(str(self.home / "cfg/autostart/other.desktop"))

    # --- the env script: a change asks for a new session ---

    def test_env_script_change_is_reported(self):
        path, changed = self.install.write_plasma_env()
        self.assertTrue(changed, "first install")
        self.assertIn(".local/bin", path.read_text())
        self.assertEqual(stat.S_IMODE(path.stat().st_mode), 0o600)
        _, changed = self.install.write_plasma_env()
        self.assertFalse(changed, "same script again")
        path.write_text("#!/bin/sh\nexport QT_PLUGIN_PATH=$HOME/.local/lib/qt6/plugins\n")
        _, changed = self.install.write_plasma_env()
        self.assertTrue(changed, "an older script without PATH")

    # --- autostart: installed, and left off once the user turned it off ---

    def test_autostart_respects_hidden(self):
        payload = self.home / "payload"
        (payload / "share/appgrid").mkdir(parents=True)
        entry = payload / "share/appgrid/dev.xarbit.appgrid.autostart.desktop"
        entry.write_text("[Desktop Entry]\nType=Application\nExec=appgrid --daemon\n")
        self.install.AUTOSTART_PAYLOAD = entry
        target = self.install.write_autostart()
        self.assertEqual(target.read_text(), entry.read_text())
        target.write_text(target.read_text() + "Hidden=true\n")
        self.install.write_autostart()
        self.assertIn("Hidden=true", target.read_text())

    # --- ldd: what counts as unresolved ---

    def test_ldd_failures_and_old_versions_are_unresolved(self):
        bindir = self.home / "fakebin"
        bindir.mkdir()
        fake = bindir / "ldd"
        fake.write_text(textwrap.dedent("""\
            #!/bin/sh
            case "$1" in
              *missing.so) echo "        libGone.so.1 => not found" ;;
              *old.so) echo "/x/old.so: /usr/lib/libQt6Core.so.6: version \\`Qt_6.12' not found (required by /x/old.so)" >&2
                       echo "        libQt6Core.so.6 => /usr/lib/libQt6Core.so.6" ;;
              *unreadable.so) echo "ldd: error: no read permission" >&2; exit 1 ;;
              *) echo "        libc.so.6 => /usr/lib/libc.so.6" ;;
            esac
            """))
        fake.chmod(0o755)
        os.environ["PATH"] = f"{bindir}:{os.environ['PATH']}"
        payload = self.home / "files"
        (payload / "lib").mkdir(parents=True)
        for name in ("fine.so", "missing.so", "old.so", "unreadable.so"):
            (payload / "lib" / name).write_text("x")
        self.install.PAYLOAD_DIR = payload
        missing = self.install.unresolved_dependencies()
        self.assertIn("libGone.so.1", missing)
        self.assertIn("libQt6Core.so.6 (needs Qt_6.12)", missing)
        self.assertTrue(any(m.startswith("unreadable.so (ldd failed") for m in missing), missing)
        self.assertFalse(any("fine" in m for m in missing))

    # --- versions ---

    def test_version_transitions(self):
        self.assertEqual(self.install.describe_transition("1.9.7", "1.9.8"), "1.9.7 -> 1.9.8")
        self.assertEqual(self.install.describe_transition("1.9.8", "1.9.8"), "1.9.8 -> 1.9.8 (reinstall)")
        self.assertEqual(self.install.describe_transition("2.0.0", "1.9.8"), "2.0.0 -> 1.9.8 (downgrade)")
        self.assertEqual(self.install.describe_transition("1.9.10", "1.9.9"), "1.9.10 -> 1.9.9 (downgrade)")


if __name__ == "__main__":
    unittest.main()
