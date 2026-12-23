# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Tests for the universal installer and uninstaller (packaging/universal).

Each test runs against a throwaway HOME and XDG_CONFIG_HOME: the scripts
compute their paths at import, so they are loaded fresh after the
environment is set. Nothing outside the temporary tree is touched.
"""

import importlib.util
import os
import re
import stat
import sys
import tempfile
import textwrap
import unittest
from pathlib import Path
from unittest import mock

SCRIPTS = Path(__file__).resolve().parents[2] / "packaging" / "universal"
# The scripts import their shared rules (appgridrules.py) from their own
# directory, which a script run puts on sys.path; loaded from here, add it.
sys.path.insert(0, str(SCRIPTS))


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
    # files, so uninstall finds them all (review 2026-12-14, G6-DS).
    def test_manifest_names_old_and_new_before_the_copy(self):
        existing = ("1.0", {"bin/old-tool"}, {str(self.install.PLASMA_ENV_FILE)})
        self.install.write_manifest_before_copy(
            existing, {"bin/appgrid", "lib/appgrid/libappgridcore.so"},
            {str(self.install.PLASMA_ENV_FILE)}, "2.0")
        text = self.install.USER_MANIFEST.read_text()
        for entry in ("bin/old-tool", "bin/appgrid", "lib/appgrid/libappgridcore.so",
                      "@" + str(self.install.PLASMA_ENV_FILE)):
            self.assertIn(entry, text.splitlines())
        _, rel, extras = self.install.read_existing_manifest()
        self.assertEqual(rel, {"bin/old-tool", "bin/appgrid", "lib/appgrid/libappgridcore.so"})
        self.assertEqual(extras, {str(self.install.PLASMA_ENV_FILE)})

    # Until the upgrade's copy is done the old files are what is on disk:
    # the MANIFEST says the old version (review 2026-12-14 second round,
    # G6-DS (b)).
    def test_the_manifest_before_the_copy_says_the_old_version(self):
        self.install.write_manifest_before_copy(("1.9.8", {"bin/appgrid"}, set()), {"bin/appgrid"}, set(), "2.0.0")
        self.assertEqual(self.install.USER_MANIFEST.read_text().splitlines()[0], "# version: 1.9.8")
        self.install.write_manifest_before_copy(None, {"bin/appgrid"}, set(), "2.0.0")
        self.assertEqual(self.install.USER_MANIFEST.read_text().splitlines()[0], "# version: 2.0.0")

    # A write cut short leaves the MANIFEST as it was, never a short one
    # that names only part of what is installed (G6-DS (a)).
    def test_a_failed_manifest_write_keeps_the_old_one(self):
        self.install.write_manifest([Path("bin/appgrid"), Path("lib/appgrid/libappgridcore.so")], [], "1.9.8")
        before = self.install.USER_MANIFEST.read_text()
        real_replace = self.install.os.replace

        def fail(*_args):
            raise OSError("disk full")
        self.install.os.replace = fail
        try:
            with self.assertRaises(OSError):
                self.install.write_manifest([Path("bin/appgrid")], [], "2.0.0")
        finally:
            self.install.os.replace = real_replace
        self.assertEqual(self.install.USER_MANIFEST.read_text(), before)

    # An uninstall after a MANIFEST write cut short takes the staged copy
    # too, and with it the bookkeeping dir (G6-DS (a)). In-process: the
    # script refuses root, which a CI container is.
    def test_uninstall_takes_a_staged_manifest(self):
        self.install.write_manifest([Path("bin/appgrid")], [], "2.0.0")
        self.install.USER_MANIFEST.with_name("MANIFEST.new").write_text("# version: 2.0.0\n")
        self.uninstall.remove_bookkeeping()
        self.assertFalse(self.install.USER_MANIFEST.parent.exists())

    # The core library's private dir and the build-id's dir go with the last
    # file in them (review 2026-12-14, G6-MI; second round, G6-DS (c)).
    def test_uninstall_prunes_the_core_library_dir(self):
        for rel in ("lib/appgrid", "lib64/appgrid", "share/dev.xarbit.appgrid"):
            d = self.uninstall.USER_PREFIX / rel
            d.mkdir(parents=True)
            self.uninstall.prune_empty_dirs()
            self.assertFalse(d.exists(), d)

    def test_safe_rel_rejects_escape(self):
        self.assertEqual(self.install.safe_rel("share/appgrid/MANIFEST"),
                         (self.home / ".local/share/appgrid/MANIFEST").resolve())
        with self.assertRaises(SystemExit):
            self.install.safe_rel("../../etc/passwd")
        # One rule for both scripts (appgridrules, R1-DS (G)): the stricter
        # spelling - an absolute path is refused before it is resolved, in
        # the installer too.
        for module in (self.install, self.uninstall):
            with self.assertRaises(SystemExit):
                module.safe_rel("/etc/passwd")
            with self.assertRaises(SystemExit):
                module.safe_rel("share/../../../etc/passwd")

    # A ~/.local/share (or bin, lib) that is a symlink - stow, chezmoi - is
    # the owner's own layout, not a way out: installing into it works. A
    # symlink below it that leads out is still refused (review 2026-12-15,
    # G7-SO).
    def test_safe_rel_takes_a_linked_top_directory(self):
        elsewhere = self.home / "dotfiles/share"
        elsewhere.mkdir(parents=True)
        local = self.home / ".local"
        local.mkdir(parents=True, exist_ok=True)
        (local / "share").symlink_to(elsewhere)
        for module in (self.install, self.uninstall):
            self.assertEqual(module.safe_rel("share/appgrid/MANIFEST"),
                             (elsewhere / "appgrid/MANIFEST").resolve())
        outside = Path(self.tmp.name) / "outside"
        outside.mkdir()
        (elsewhere / "appgrid").symlink_to(outside)
        for module in (self.install, self.uninstall):
            with self.assertRaises(SystemExit):
                module.safe_rel("share/appgrid/MANIFEST")

    # Each script finds its shared rules beside it, run from anywhere.
    def test_the_scripts_run_on_their_own(self):
        import subprocess
        for name in ("install.py", "uninstall.py"):
            result = subprocess.run([sys.executable, str(SCRIPTS / name), "--help"],
                                    cwd=self.home, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)

    # With XDG_DATA_HOME elsewhere, the session still finds the data in
    # ~/.local/share (the desktop entry, the global shortcut's entry): the
    # env script adds it to XDG_DATA_DIRS, last, and keeps the defaults
    # when the list was unset (review 2026-12-14 second round, G4-DS).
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
        # AppGrid's own data directory comes last in every case: only the
        # Plasma update script is there, and before it the system's shell
        # is found (2026-12-23, scripts/qa/universal.sh).
        own = str(self.home / ".local/lib/appgrid/data")
        self.assertEqual(data_dirs(), "/usr/local/share:/usr/share:" + own)
        self.assertEqual(data_dirs(XDG_DATA_HOME=local), "/usr/local/share:/usr/share:" + own)
        self.assertEqual(data_dirs(XDG_DATA_HOME="/data"), "/usr/local/share:/usr/share:" + local + ":" + own)
        self.assertEqual(data_dirs(XDG_DATA_HOME="/data", XDG_DATA_DIRS="/opt/share"), "/opt/share:" + local + ":" + own)
        self.assertEqual(data_dirs(XDG_DATA_HOME="/data", XDG_DATA_DIRS="/opt/share:" + local + ":" + own), "/opt/share:" + local + ":" + own)

    # ~/.local/bin goes last on PATH, once: the launcher is found and no
    # file there shadows a system command for the session (review
    # 2026-12-15, G16-SO).
    def test_the_env_script_appends_the_bin_dir(self):
        import subprocess
        script = self.home / "env.sh"
        script.write_text(self.install.PLASMA_ENV_CONTENT)
        local = str(self.home / ".local/bin")

        def path(value):
            out = subprocess.run(["/bin/sh", "-c", ". \"$1\"; printf %s \"$PATH\"", "sh", str(script)],
                                 env={"HOME": str(self.home), "PATH": value}, capture_output=True, text=True, check=True)
            return out.stdout
        self.assertEqual(path("/usr/bin:/bin"), "/usr/bin:/bin:" + local)
        self.assertEqual(path(local + ":/usr/bin"), local + ":/usr/bin", "already there: left as it is")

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
            # Our names, outside the home: not ours (G3-GLM).
            with self.assertRaises(SystemExit):
                module.safe_extra("/etc/xdg/plasma-workspace/env/appgrid-user-local.sh")
            with self.assertRaises(SystemExit):
                module.safe_extra("/etc/xdg/autostart/dev.xarbit.appgrid.autostart.desktop")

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

    # Cut short, the env script and the autostart entry are the old ones: the
    # script is read at every login (review 2026-12-21, G4).
    def test_a_failed_write_keeps_the_old_text(self):
        target = self.home / "script.sh"
        target.write_text("old")
        with mock.patch.object(self.install.os, "replace", side_effect=OSError("cut")):
            with self.assertRaises(OSError):
                self.install.replace_text(target, "new")
        self.assertEqual(target.read_text(), "old")
        self.assertEqual([p.name for p in self.home.iterdir() if "appgrid-new" in p.name], [])
        # A link is replaced, not written through.
        elsewhere = self.home / "elsewhere"
        elsewhere.write_text("mine")
        link = self.home / "link"
        link.symlink_to(elsewhere)
        self.install.replace_text(link, "new", 0o600)
        self.assertEqual(elsewhere.read_text(), "mine")
        self.assertEqual((link.read_text(), link.is_symlink(), link.stat().st_mode & 0o777), ("new", False, 0o600))

    # An upgrade cut short while it copies has deleted nothing of the old
    # install yet (review 2026-12-21, G3) - but what stands where a new
    # directory goes.
    def test_the_old_files_go_after_the_copy(self):
        prefix = self.install.USER_PREFIX
        for rel in ("share/old", "share/thing"):
            (prefix / rel).parent.mkdir(parents=True, exist_ok=True)
            (prefix / rel).write_text("a")
        existing = ("1.0.0", {"share/old", "share/thing"}, set())
        new = {"share/thing/inside"}

        def cut(*, dry_run):
            self.assertTrue((prefix / "share/old").exists(), "still there while the new ones are copied")
            self.assertFalse((prefix / "share/thing").exists(), "in the way of a directory")
            raise KeyboardInterrupt
        with mock.patch.object(self.install, "install_payload", side_effect=cut):
            with self.assertRaises(KeyboardInterrupt):
                self.install.put_payload(existing, new, set())
        self.assertTrue((prefix / "share/old").exists())

        def copy(*, dry_run):
            (prefix / "share/thing").mkdir()
            (prefix / "share/thing/inside").write_text("b")
            return [Path("share/thing/inside")]
        with mock.patch.object(self.install, "install_payload", side_effect=copy):
            self.install.put_payload(existing, new, set())
        self.assertFalse((prefix / "share/old").exists())
        self.assertTrue((prefix / "share/thing/inside").exists(), "the new directory stays")

    # A 2.0 development package put Plasma's shell update script in ~/.local:
    # never run from there, its folder hid the desktop shell from Plasma.
    # An upgrade takes it away, the empty folders too - but not a folder
    # with something of the user's in it (2026-12-23, scripts/qa/universal.sh).
    def test_the_stale_shell_folder_goes(self):
        prefix = self.install.USER_PREFIX
        script = "share/plasma/shells/org.kde.plasma.desktop/contents/updates/dev.xarbit.appgrid-launcher-plugin-id.js"
        (prefix / script).parent.mkdir(parents=True)
        (prefix / script).write_text("old")
        existing = ("2.0.0-dev", {script}, set())
        with mock.patch.object(self.install, "install_payload", return_value=[]):
            self.install.put_payload(existing, set(), set())
        self.install.rules.prune_empty(self.install._PATHS.stale_dirs)
        self.assertFalse((prefix / "share/plasma/shells/org.kde.plasma.desktop").exists())
        mine = prefix / "share/plasma/shells/org.kde.plasma.desktop/contents/mine.qml"
        mine.parent.mkdir(parents=True)
        mine.write_text("the user's")
        self.install.rules.prune_empty(self.install._PATHS.stale_dirs)
        self.assertTrue(mine.exists())
        # And the uninstall prunes it too.
        mine.unlink()
        self.uninstall.prune_empty_dirs()
        self.assertFalse((prefix / "share/plasma/shells/org.kde.plasma.desktop").exists())

    # 1.8 put the widgets' QML packages in ~/.local/share/plasma/plasmoids:
    # their files go with its MANIFEST, their folders with them - left
    # empty, Plasma warned of a package without metadata at every start
    # (2026-12-23, scripts/qa/universal.sh FROM=1.8.5).
    def test_the_18_widget_folders_go(self):
        prefix = self.install.USER_PREFIX
        files = {f"share/plasma/plasmoids/{plugin}/contents/ui/main.qml" for plugin in ("dev.xarbit.appgrid", "dev.xarbit.appgrid.panel")}
        other = prefix / "share/plasma/plasmoids/org.example.other/metadata.json"
        other.parent.mkdir(parents=True)
        other.write_text("{}")
        for rel in files:
            (prefix / rel).parent.mkdir(parents=True)
            (prefix / rel).write_text("old")
        with mock.patch.object(self.install, "install_payload", return_value=[]):
            self.install.put_payload(("1.8.5", files, set()), set(), set())
        self.install.rules.prune_empty(self.install._PATHS.stale_dirs)
        self.assertFalse((prefix / "share/plasma/plasmoids/dev.xarbit.appgrid").exists())
        self.assertFalse((prefix / "share/plasma/plasmoids/dev.xarbit.appgrid.panel").exists())
        self.assertTrue(other.exists(), "another widget stays")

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

    # --- plasmashell restart: through its unit where it is one ---

    # On a systemd session plasmashell is the plasma-plasmashell unit:
    # restarted through it, as the packages advise; kquitapp6 + kstart
    # only without it (review 2026-12-15, G6-SO). PATH holds only fakes:
    # nothing here can reach the real session.
    def test_plasmashell_restarts_through_its_unit(self):
        import time
        bindir = self.home / "fakebin"
        bindir.mkdir()
        log = self.home / "calls"
        for name in ("systemctl", "kquitapp6", "kstart"):
            fake = bindir / name
            fake.write_text(f'#!/bin/sh\necho "{name} $*" >> "{log}"\n'
                            '[ "$*" != "--user is-active --quiet plasma-plasmashell.service" ] || [ -n "$ACTIVE" ]\n')
            fake.chmod(0o755)
        os.environ["PATH"] = str(bindir)

        def calls():
            # kstart is started detached: wait for its line.
            for _ in range(50):
                text = log.read_text() if log.exists() else ""
                if "restart" in text or "kstart" in text:
                    break
                time.sleep(0.02)
            log.unlink(missing_ok=True)
            return [line for line in text.splitlines() if "is-active" not in line]

        os.environ["ACTIVE"] = "1"
        try:
            self.install.restart_plasmashell()
            self.assertEqual(calls(), ["systemctl --user restart plasma-plasmashell.service"])
            self.assertIn("systemctl", self.install.restart_command())
        finally:
            del os.environ["ACTIVE"]
        self.install.restart_plasmashell()
        self.assertEqual(calls(), ["kquitapp6 plasmashell", "kstart plasmashell"])
        self.assertIn("kstart", self.install.restart_command())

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
        missing = self.install.unresolved_dependencies()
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
        self.assertEqual(self.install.unresolved_dependencies(), ["libGone.so.1"])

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

    # An upgrade over a running install: a file is replaced, never rewritten
    # in place, as pacman and dpkg do. A running daemon's binary otherwise
    # failed with "Text file busy" half-way through the install, and the
    # plugins plasmashell has mapped were rewritten under it (review
    # 2026-12-15, G1-SO).
    def test_an_upgrade_replaces_files_and_leaves_open_ones_alone(self):
        payload = self.home / "files"
        (payload / "lib").mkdir(parents=True)
        (payload / "lib" / "plugin.so").write_bytes(b"new plugin")
        prefix = self.home / ".local"
        (prefix / "lib").mkdir(parents=True)
        installed = prefix / "lib" / "plugin.so"
        installed.write_bytes(b"old plugin")
        self.install.PAYLOAD_DIR = payload
        with open(installed, "rb") as mapped:
            self.install.install_payload(dry_run=False)
            self.assertEqual(mapped.read(), b"old plugin", "what is open keeps its file")
        self.assertEqual(installed.read_bytes(), b"new plugin")
        self.assertEqual([p.name for p in (prefix / "lib").iterdir()], ["plugin.so"], "no temporary file left")

    def test_an_upgrade_over_a_running_binary_goes_through(self):
        import shutil
        import subprocess
        sleep = shutil.which("sleep")
        if not sleep:
            self.skipTest("no sleep binary")
        payload = self.home / "files"
        (payload / "bin").mkdir(parents=True)
        (payload / "bin" / "appgrid").write_bytes(b"#!/bin/sh\n")
        running = self.home / ".local" / "bin" / "appgrid"
        running.parent.mkdir(parents=True)
        shutil.copy2(sleep, running)
        process = subprocess.Popen([str(running), "30"])
        try:
            self.install.PAYLOAD_DIR = payload
            self.install.install_payload(dry_run=False)
            self.assertEqual(running.read_bytes(), b"#!/bin/sh\n")
        finally:
            process.kill()
            process.wait()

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
            self.install.verify_sha256sums()
        self.install.MAX_PAYLOAD_BYTES = 1024 * 1024
        self.install.verify_sha256sums()  # under the cap: fine

    # A file that differs from its hash, and one the manifest does not list,
    # are refused: the two guards of the payload's integrity (review
    # 2026-12-22, G4).
    def _signed_payload(self, body=b"real"):
        import hashlib
        pkg = self.home / "pkg"
        (pkg / "files").mkdir(parents=True, exist_ok=True)
        tool = pkg / "files" / "tool.bin"
        tool.write_bytes(body)
        (pkg / "SHA256SUMS").write_text(f"{hashlib.sha256(b'real').hexdigest()}  files/tool.bin\n")
        self.install.SCRIPT_DIR = pkg
        self.install.PAYLOAD_DIR = pkg / "files"
        self.install.SHA256SUMS_FILE = pkg / "SHA256SUMS"
        return pkg

    def test_a_changed_file_is_refused(self):
        self._signed_payload()
        self.install.verify_sha256sums()  # as signed: fine
        self._signed_payload(b"changed")
        with self.assertRaises(SystemExit):
            self.install.verify_sha256sums()

    def test_an_unlisted_file_is_refused(self):
        pkg = self._signed_payload()
        (pkg / "files" / "extra.bin").write_bytes(b"dropped in")
        with self.assertRaises(SystemExit):
            self.install.verify_sha256sums()

    # --- versions ---

    # The Plasma check reads the running Plasma, and refuses one older than
    # the package was built for, rather than suggest packages that cannot
    # help (review 2026-12-13, G2-DS).
    def test_plasma_version_is_read_and_compared(self):
        bin_dir = self.home / "bin"
        bin_dir.mkdir()
        shell = bin_dir / "plasmashell"
        shell.write_text("#!/bin/sh\necho plasmashell 6.4.5\n")
        shell.chmod(0o755)
        os.environ["PATH"] = f"{bin_dir}:{os.environ.get('PATH', '')}"
        self.assertEqual(self.install.plasma_version(), (6, 4, 5))
        self.assertLess(self.install.plasma_version(), self.install.MIN_PLASMA)
        shell.write_text("#!/bin/sh\necho plasmashell 6.8.4\n")
        self.assertGreaterEqual(self.install.plasma_version(), self.install.MIN_PLASMA)
        shell.write_text("#!/bin/sh\necho nothing useful\n")
        self.assertIsNone(self.install.plasma_version())

    def test_min_plasma_matches_the_build(self):
        cmake = (Path(__file__).resolve().parents[2] / "CMakeLists.txt").read_text()
        floor = re.search(r"set\(PLASMA_MIN_VERSION ([0-9.]+)\)", cmake).group(1)
        self.assertEqual(self.install.MIN_PLASMA, tuple(int(part) for part in floor.split(".")))

    # The Plasma floor is one fact in many syntaxes: Discover reads the
    # metainfo's, the package managers the recipes' (review 2026-12-14
    # second round, G12-DS). Each must say what CMake builds against.
    def test_every_recipe_states_the_build_floor(self):
        root = Path(__file__).resolve().parents[2]
        floor = re.search(r"set\(PLASMA_MIN_VERSION ([0-9.]+)\)", (root / "CMakeLists.txt").read_text()).group(1)
        places = {
            "dev.xarbit.appgrid.metainfo.xml": r'<id version="([0-9.]+)" compare="ge">org\.kde\.plasmashell</id>',
            "PKGBUILD": r"'(?:plasma-workspace|libplasma)>=([0-9.]+)'",
            "packaging/aur/PKGBUILD.in": r"'(?:plasma-workspace|libplasma)>=([0-9.]+)'",
            "packaging/aur/PKGBUILD-git.in": r"'(?:plasma-workspace|libplasma)>=([0-9.]+)'",
            "packaging/aur/PKGBUILD-rc.in": r"'(?:plasma-workspace|libplasma)>=([0-9.]+)'",
            "packaging/rpm/appgrid.spec.in": r"(?:libplasma-devel|plasma-workspace) >= ([0-9.]+)",
            "packaging/deb/debian/control": r"(?:libplasma-dev|plasma-workspace) \(>= ([0-9.]+)\)",
        }
        for name, pattern in places.items():
            found = re.findall(pattern, (root / name).read_text())
            self.assertTrue(found, f"no Plasma floor in {name}")
            self.assertEqual(set(found), {floor}, name)

    # The QML check knows every module the interface imports, and finds a
    # module by its qmldir in the import path (review 2026-12-13, G6-MI).
    def test_required_qml_modules_are_the_imports(self):
        root = Path(__file__).resolve().parents[2] / "package"
        imported = set()
        for qml in root.rglob("*.qml"):
            for line in qml.read_text(errors="replace").splitlines():
                # Every module, whatever it is called (review 2026-12-21,
                # G1); not a path, nor the types AppGrid itself registers.
                match = re.match(r"\s*import\s+([A-Za-z][\w.]*)", line)
                if match and match.group(1).startswith("dev.xarbit.appgrid"):
                    continue
                if match:
                    imported.add(match.group(1))
        self.assertEqual(set(self.install.REQUIRED_QML_MODULES), imported)

    def test_missing_qml_modules_are_found(self):
        qml = self.home / "qml"
        for module in self.install.REQUIRED_QML_MODULES:
            if module != "org.kde.kirigami":
                d = qml / module.replace(".", "/")
                d.mkdir(parents=True)
                (d / "qmldir").write_text("module " + module + "\n")
        self.install.qml_import_dirs = lambda: [qml]
        self.assertEqual(self.install.missing_qml_modules(), ["org.kde.kirigami"])
        self.install.qml_import_dirs = lambda: []
        self.assertEqual(self.install.missing_qml_modules(), [], "no QML dir: no verdict")

    def test_version_transitions(self):
        self.assertEqual(self.install.describe_transition("1.9.7", "1.9.8"), "1.9.7 -> 1.9.8")
        self.assertEqual(self.install.describe_transition("1.9.8", "1.9.8"), "1.9.8 -> 1.9.8 (reinstall)")
        self.assertEqual(self.install.describe_transition("2.0.0", "1.9.8"), "2.0.0 -> 1.9.8 (downgrade)")
        self.assertEqual(self.install.describe_transition("1.9.10", "1.9.9"), "1.9.10 -> 1.9.9 (downgrade)")
        # A release candidate comes before its release (review 2026-12-15,
        # G8-SO): rc -> final is an upgrade, final -> rc a downgrade.
        self.assertEqual(self.install.describe_transition("2.0.0-rc.7", "2.0.0"), "2.0.0-rc.7 -> 2.0.0")
        self.assertEqual(self.install.describe_transition("2.0.0", "2.0.0-rc.7"), "2.0.0 -> 2.0.0-rc.7 (downgrade)")
        self.assertEqual(self.install.describe_transition("2.0.0-rc.2", "2.0.0-rc.10"), "2.0.0-rc.2 -> 2.0.0-rc.10")


if __name__ == "__main__":
    unittest.main()
