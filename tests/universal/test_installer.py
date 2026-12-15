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

    # An upgrade cut short must leave a MANIFEST naming the old and the new
    # files, so uninstall finds them all (port of main 680a5fd).
    def test_manifest_names_old_and_new_before_the_copy(self):
        existing = ("1.0", {"bin/old-tool"}, {str(self.install.PLASMA_ENV_FILE)})
        self.install.write_manifest_before_copy(
            existing, {"lib/qt6/plugins/plasma/applets/dev.xarbit.appgrid.so"},
            {str(self.install.PLASMA_ENV_FILE)}, "1.9.9")
        _, rel, extras = self.install.read_existing_manifest()
        self.assertEqual(rel, {"bin/old-tool", "lib/qt6/plugins/plasma/applets/dev.xarbit.appgrid.so"})
        self.assertEqual(extras, {str(self.install.PLASMA_ENV_FILE)})

    # Until the upgrade's copy is done the old files are what is on disk:
    # the MANIFEST says the old version (port of main 24f16ff).
    def test_the_manifest_before_the_copy_says_the_old_version(self):
        self.install.write_manifest_before_copy(("1.9.7", {"bin/x"}, set()), {"bin/x"}, set(), "1.9.9")
        self.assertEqual(self.install.USER_MANIFEST.read_text().splitlines()[0], "# version: 1.9.7")
        self.install.write_manifest_before_copy(None, {"bin/x"}, set(), "1.9.9")
        self.assertEqual(self.install.USER_MANIFEST.read_text().splitlines()[0], "# version: 1.9.9")

    # A write cut short leaves the MANIFEST as it was, never a short one
    # that names only part of what is installed (port of main 24f16ff).
    def test_a_failed_manifest_write_keeps_the_old_one(self):
        self.install.write_manifest([Path("bin/a"), Path("bin/b")], [], "1.9.7")
        before = self.install.USER_MANIFEST.read_text()
        real_replace = self.install.os.replace

        def fail(*_args):
            raise OSError("disk full")
        self.install.os.replace = fail
        try:
            with self.assertRaises(OSError):
                self.install.write_manifest([Path("bin/a")], [], "1.9.9")
        finally:
            self.install.os.replace = real_replace
        self.assertEqual(self.install.USER_MANIFEST.read_text(), before)

    # An uninstall after a MANIFEST write cut short takes the staged copy
    # too, and with it the bookkeeping dir (port of main 24f16ff).
    def test_uninstall_takes_a_staged_manifest(self):
        import subprocess
        plugin = self.install.USER_PREFIX / "lib/qt6/plugins/plasma/applets/dev.xarbit.appgrid.so"
        plugin.parent.mkdir(parents=True)
        plugin.write_text("")
        self.install.write_manifest([Path("lib/qt6/plugins/plasma/applets/dev.xarbit.appgrid.so")], [], "1.9.9")
        self.install.USER_MANIFEST.with_name("MANIFEST.new").write_text("# version: 1.9.9\n")
        empty = self.home / "nopath"
        empty.mkdir()
        env = dict(os.environ, HOME=str(self.home), PATH=str(empty),
                   XDG_CONFIG_HOME=str(self.home / "cfg"), XDG_DATA_HOME=str(self.home / ".local/share"),
                   XDG_CACHE_HOME=str(self.home / "cache"), XDG_STATE_HOME=str(self.home / "state"))
        result = subprocess.run([sys.executable, str(SCRIPTS / "uninstall.py"), "--yes"],
                                cwd=self.home, env=env, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        self.assertFalse(plugin.exists())
        self.assertFalse(self.install.USER_MANIFEST.parent.exists())

    # With XDG_DATA_HOME elsewhere, the session still finds the data in
    # ~/.local/share (the applet's icon, the metainfo): the env script adds
    # it to XDG_DATA_DIRS, last, and keeps the defaults when the list was
    # unset (port of main ecd3e08).
    def test_the_env_script_adds_the_data_dir_when_needed(self):
        import subprocess
        script = self.home / "env.sh"
        script.write_text(self.install.PLASMA_ENV_CONTENT)
        local = str(self.home / ".local/share")

        def data_dirs(**env):
            base = {"HOME": str(self.home), "PATH": os.environ.get("PATH", "")}
            out = subprocess.run(["sh", "-c", ". \"$1\"; printf %s \"${XDG_DATA_DIRS-unset}\"", "sh", str(script)],
                                 env={**base, **env}, capture_output=True, text=True, check=True)
            return out.stdout
        self.assertEqual(data_dirs(), "unset")
        self.assertEqual(data_dirs(XDG_DATA_HOME=local), "unset")
        self.assertEqual(data_dirs(XDG_DATA_HOME="/data"), "/usr/local/share:/usr/share:" + local)
        self.assertEqual(data_dirs(XDG_DATA_HOME="/data", XDG_DATA_DIRS="/opt/share"), "/opt/share:" + local)
        self.assertEqual(data_dirs(XDG_DATA_HOME="/data", XDG_DATA_DIRS="/opt/share:" + local), "/opt/share:" + local)

    def test_safe_rel_rejects_escape(self):
        self.assertEqual(self.install.safe_rel("share/appgrid/MANIFEST"),
                         (self.home / ".local/share/appgrid/MANIFEST").resolve())
        with self.assertRaises(SystemExit):
            self.install.safe_rel("../../etc/passwd")

    def test_safe_extra_takes_only_our_files(self):
        for module in (self.install, self.uninstall):
            env = self.home / "cfg/plasma-workspace/env/appgrid-user-local.sh"
            self.assertEqual(module.safe_extra(str(env)), env.resolve())
            with self.assertRaises(SystemExit):
                module.safe_extra("/etc/passwd")
            # Our name, outside the home: not ours.
            with self.assertRaises(SystemExit):
                module.safe_extra("/etc/xdg/plasma-workspace/env/appgrid-user-local.sh")
            with self.assertRaises(SystemExit):
                module.safe_extra(str(self.home / "cfg/autostart/other.desktop"))

    # --- the env script: written on every install, new only the first time ---

    def test_env_script_is_rewritten_and_new_once(self):
        path, was_new = self.install.write_plasma_env()
        self.assertTrue(was_new, "first install")
        self.assertIn(".local/lib/qt6/plugins", path.read_text())
        self.assertEqual(stat.S_IMODE(path.stat().st_mode), 0o600)
        path.write_text("#!/bin/sh\nexport QT_PLUGIN_PATH=/somewhere/else\n")
        _, was_new = self.install.write_plasma_env()
        self.assertFalse(was_new, "an upgrade")
        self.assertIn(".local/lib/qt6/plugins", path.read_text())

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
        self.install.TRUSTED_LOADERS = ()  # no system loader: falls back to ldd
        payload = self.home / "files"
        (payload / "lib").mkdir(parents=True)
        for name in ("fine.so", "missing.so", "old.so", "unreadable.so"):
            (payload / "lib" / name).write_text("x")
        self.install.PAYLOAD_DIR = payload
        missing = self.install.unresolved_dependencies(payload)
        self.assertIn("libGone.so.1", missing)
        self.assertIn("libQt6Core.so.6 (needs Qt_6.12)", missing)
        self.assertTrue(any(m.startswith("unreadable.so (ldd failed") for m in missing), missing)
        self.assertFalse(any("fine" in m for m in missing))

    def test_the_system_loader_lists_not_ldd(self):
        # ldd may run the interpreter a file names; the system loader with
        # --list does not. It is used whenever one exists.
        bindir = self.home / "fakeloader"
        bindir.mkdir()
        loader = bindir / "ld.so"
        loader.write_text(textwrap.dedent("""\
            #!/bin/sh
            [ "$1" = "--list" ] || exit 9
            echo "        libGone.so.1 => not found"
            """))
        loader.chmod(0o755)
        self.install.TRUSTED_LOADERS = (str(loader),)
        payload = self.home / "files"
        (payload / "lib").mkdir(parents=True)
        (payload / "lib" / "a.so").write_text("x")
        self.install.PAYLOAD_DIR = payload
        self.assertEqual(self.install.dependency_lister(), [str(loader), "--list"])
        self.assertEqual(self.install.unresolved_dependencies(payload), ["libGone.so.1"])

    # --- what the payload may carry in ---

    def test_installed_modes_come_from_the_installer(self):
        payload = self.home / "files"
        (payload / "bin").mkdir(parents=True)
        (payload / "share").mkdir()
        tool = payload / "bin" / "appgrid"
        tool.write_text("#!/bin/sh\n")
        tool.chmod(0o4777)  # setuid, world-writable
        data = payload / "share" / "x.txt"
        data.write_text("x")
        data.chmod(0o666)
        self.install.PAYLOAD_DIR = payload
        self.install.install_payload(dry_run=False)
        prefix = self.home / ".local"
        self.assertEqual(stat.S_IMODE((prefix / "bin/appgrid").stat().st_mode), 0o755)
        self.assertEqual(stat.S_IMODE((prefix / "share/x.txt").stat().st_mode), 0o644)

    def test_size_cap_applies_while_hashing(self):
        import hashlib
        pkg = self.home / "pkg"
        (pkg / "files").mkdir(parents=True)
        big = pkg / "files" / "big.bin"
        big.write_bytes(b"\0" * 4096)
        (pkg / "SHA256SUMS").write_text(f"{hashlib.sha256(big.read_bytes()).hexdigest()}  files/big.bin\n")
        self.install.SCRIPT_DIR = pkg
        self.install.PAYLOAD_DIR = pkg / "files"
        self.install.SHA256SUMS_FILE = pkg / "SHA256SUMS"
        self.install.MAX_PAYLOAD_BYTES = 1024
        with self.assertRaises(SystemExit):
            self.install.verify_sha256sums([pkg / "files"])
        self.install.MAX_PAYLOAD_BYTES = 1024 * 1024
        self.install.verify_sha256sums([pkg / "files"])  # under the cap: fine

    # --- versions ---

    def test_version_transitions(self):
        self.assertEqual(self.install.describe_transition("1.9.7", "1.9.8"), "1.9.7 -> 1.9.8")
        self.assertEqual(self.install.describe_transition("1.9.8", "1.9.8"), "1.9.8 -> 1.9.8 (reinstall)")
        self.assertEqual(self.install.describe_transition("2.0.0", "1.9.8"), "2.0.0 -> 1.9.8 (downgrade)")
        self.assertEqual(self.install.describe_transition("1.9.10", "1.9.9"), "1.9.10 -> 1.9.9 (downgrade)")


if __name__ == "__main__":
    unittest.main()
