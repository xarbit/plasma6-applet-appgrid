#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
AppGrid universal-package installer.

Extracts the bundled `files/` tree into `~/.local/`, where Plasma 6 picks
up user-installed plasmoids alongside system ones. Never installs OS
packages itself — if runtime dependencies are missing, prints the
per-distro install command and exits.

Distro detection + package mapping lives in distros.toml so adding a new
distro doesn't require touching this script.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tomllib
from pathlib import Path

import appgridrules as rules

SCRIPT_DIR = Path(__file__).resolve().parent
PAYLOAD_DIR = SCRIPT_DIR / "files"
SHA256SUMS_FILE = SCRIPT_DIR / "SHA256SUMS"
DISTROS_TOML = SCRIPT_DIR / "distros.toml"
VERSION_FILE = SCRIPT_DIR / "VERSION"

# The shared rules (appgridrules.py, review 2026-12-14 second round,
# R1-DS (G)); the names this script and its tests read stay.
_PATHS = rules.paths()
USER_PREFIX = _PATHS.user_prefix
USER_MANIFEST = _PATHS.user_manifest

MAX_PAYLOAD_FILES = 5000
MAX_PAYLOAD_BYTES = 100 * 1024 * 1024
SHA256SUMS_RE = re.compile(r"^([0-9a-f]{64})\s+(\S.*)$")
VERSION_RE = re.compile(r"^v?\d+(\.\d+){0,3}(-[0-9A-Za-z.\-]+)?(\+[0-9A-Za-z.\-]+)?$")

# Qt's plugin search path is baked at build time to /usr/lib/qt6/plugins
# and doesn't look under ~/.local/: plasma-workspace sources every *.sh in
# <GenericConfigLocation>/plasma-workspace/env at session start, so we drop a
# tiny script there (appgridrules.paths()).
PLASMA_ENV_NAME = rules.PLASMA_ENV_NAME
PLASMA_ENV_FILE = _PATHS.plasma_env_file
PLASMA_ENV_DIR = PLASMA_ENV_FILE.parent
LEGACY_PLASMA_ENV_FILE = _PATHS.legacy_plasma_env_file

# The XDG autostart entry that pre-warms the daemon at login. The payload
# carries it in share/appgrid/ (build-package.sh).
AUTOSTART_NAME = rules.AUTOSTART_NAME
AUTOSTART_PAYLOAD = PAYLOAD_DIR / "share" / "appgrid" / AUTOSTART_NAME
AUTOSTART_FILE = _PATHS.autostart_file

ALLOWED_ABS_EXTRAS = _PATHS.allowed_abs_extras

# System-wide locations that an existing distro-packaged AppGrid lands
# in. Plasma scans both system and user applet plugin dirs; if it finds the
# applet ID twice it picks whichever its discovery hits first, which is
# usually the system one — leaving the user on the old version and
# defeating the universal install. We refuse to install over this footgun.
# Qt's plugin dir per distro family: /usr/lib (Arch), /usr/lib64 (Fedora,
# openSUSE), /usr/lib/<triplet> (Debian, Ubuntu).
SYSTEM_PLUGIN_DIRS = (
    [Path("/usr/lib/qt6/plugins"), Path("/usr/lib64/qt6/plugins")]
    + [d / "qt6" / "plugins" for d in sorted(Path("/usr/lib").glob("*-linux-gnu"))]
)
SYSTEM_APPGRID_PATHS = tuple(
    d / "plasma" / "applets" / name
    for d in SYSTEM_PLUGIN_DIRS
    # dev.xarbit.appgrid.so: the launcher's widget before 2.0 - an older
    # system install is still one.
    for name in ("dev.xarbit.appgrid.launcher.so", "dev.xarbit.appgrid.panel.so", "dev.xarbit.appgrid.so")
)

# Per-distro-family hint for the uninstall command. Keyed by the table
# name in distros.toml — unknown names fall through to the generic list.
# The COPR and PPA packages are plasma-appgrid since 2.0; an upgrade from
# the old plasma-applet-appgrid ends up under the new name.
UNINSTALL_HINTS = {
    "arch":         "sudo pacman -R plasma6-applets-appgrid",
    "fedora":       "sudo dnf remove plasma-appgrid",
    "openmandriva": "sudo dnf remove plasma-applet-appgrid",
    "debian":       "sudo apt remove plasma-appgrid",
    "suse":         "sudo zypper remove plasma6-applet-appgrid",
    "gentoo":       "sudo emerge -C kde-misc/plasma6-applet-appgrid",
}
PLASMA_ENV_CONTENT = """\
#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Added by AppGrid's universal installer. Plasma-workspace sources this
# at session start so plasmashell can discover the .so under ~/.local/,
# and the session (panel, global shortcut, autostart) can start the
# `appgrid` launcher in ~/.local/bin, which not every distro puts on PATH.
# With XDG_DATA_HOME set elsewhere, it also adds ~/.local/share to
# XDG_DATA_DIRS, so the desktop entry and the global shortcut are found.
# And it adds AppGrid's own data directory, ~/.local/lib/appgrid/data, at
# the end of XDG_DATA_DIRS: it holds only the Plasma shell update script
# that moves the launcher widget of AppGrid 1.9 to its 2.0 plugin id. Plasma
# runs no update script from ~/.local/share, and a shell folder there would
# hide the desktop shell; last on the list, it hides nothing.
# Safe to remove if you uninstall AppGrid.

_appgrid_path="$HOME/.local/lib/qt6/plugins"
case ":${QT_PLUGIN_PATH:-}:" in
    *":$_appgrid_path:"*) ;;
    *) export QT_PLUGIN_PATH="$_appgrid_path${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}" ;;
esac
# Last on PATH: the launcher is found, and nothing in ~/.local/bin takes
# the place of a system command for the whole session.
_appgrid_path="$HOME/.local/bin"
case ":${PATH:-}:" in
    *":$_appgrid_path:"*) ;;
    *) export PATH="${PATH:+$PATH:}$_appgrid_path" ;;
esac
_appgrid_path="$HOME/.local/share"
if [ "${XDG_DATA_HOME:-$_appgrid_path}" != "$_appgrid_path" ]; then
    case ":${XDG_DATA_DIRS:=/usr/local/share:/usr/share}:" in
        *":$_appgrid_path:"*) ;;
        *) export XDG_DATA_DIRS="$XDG_DATA_DIRS:$_appgrid_path" ;;
    esac
fi
_appgrid_path="$HOME/.local/lib/appgrid/data"
case ":${XDG_DATA_DIRS:=/usr/local/share:/usr/share}:" in
    *":$_appgrid_path:"*) ;;
    *) export XDG_DATA_DIRS="$XDG_DATA_DIRS:$_appgrid_path" ;;
esac
unset _appgrid_path
"""


die = rules.die
info = rules.info
confirm = rules.confirm

PLASMASHELL_UNIT = "plasma-plasmashell.service"


def plasmashell_unit_active() -> bool:
    """Whether plasmashell runs as its systemd user unit (a systemd Plasma
    session, the default)."""
    try:
        return subprocess.run(["systemctl", "--user", "is-active", "--quiet", PLASMASHELL_UNIT],
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                              check=False).returncode == 0
    except OSError:
        return False


def restart_command() -> str:
    """The command that restarts plasmashell in this session, to show."""
    if plasmashell_unit_active():
        return f"systemctl --user restart {PLASMASHELL_UNIT}"
    return "kquitapp6 plasmashell && kstart plasmashell"


def restart_plasmashell() -> None:
    """Restart plasmashell the way the session runs it: through its unit
    where it is one, as the packages advise. kquitapp6 + kstart there
    started a second plasmashell outside the unit (review 2026-12-15,
    G6-SO); they stay for a session without it."""
    quiet = {"stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL}
    if plasmashell_unit_active():
        subprocess.run(["systemctl", "--user", "restart", PLASMASHELL_UNIT], check=False, **quiet)
        return
    subprocess.run(["kquitapp6", "plasmashell"], check=False, **quiet)
    subprocess.Popen(["kstart", "plasmashell"], start_new_session=True, **quiet)


def refuse_if_root() -> None:
    rules.refuse_if_root("install")


def validate_home() -> None:
    rules.validate_home("install")


def safe_rel(rel: str) -> Path:
    return rules.safe_rel(rel, USER_PREFIX, "payload path")


def safe_extra(abs_path: str) -> Path:
    return rules.safe_extra(abs_path, ALLOWED_ABS_EXTRAS)


# -- Distro detection ------------------------------------------------------

def parse_os_release() -> dict[str, str]:
    """Minimal /etc/os-release parser (KEY=value, optionally quoted)."""
    path = Path("/etc/os-release")
    if not path.is_file():
        return {}
    out: dict[str, str] = {}
    for line in path.read_text().splitlines():
        line = line.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        k, v = line.split("=", 1)
        out[k.strip()] = v.strip().strip('"').strip("'")
    return out


def detect_distro(distros: dict[str, dict]) -> tuple[str, dict]:
    """Return (table-name, table) for the active distro, or ('generic', ...).

    Matching order:
      1. VARIANT_ID exact (atomic variant beats its base distro: Kinoite > Fedora)
      2. VARIANT_ID prefix (covers families like aurora-dx, bazzite-deck-nvidia)
      3. ID exact
      4. ID prefix
      5. ID_LIKE exact
      6. ID_LIKE prefix
      7. fallback to [generic]

    Tables list explicit values under `aliases` and prefix patterns under
    `prefixes`. A prefix matches when the os-release token starts with it
    (e.g. prefix `aurora-` matches VARIANT_ID `aurora-dx-nvidia`).
    """
    os_release = parse_os_release()
    variant = os_release.get("VARIANT_ID", "").strip().lower()
    primary = [os_release.get("ID", "").strip().lower()]
    likes = [s.strip().lower() for s in os_release.get("ID_LIKE", "").split() if s.strip()]

    def _match_exact(token: str) -> tuple[str, dict] | None:
        if not token:
            return None
        for name, table in distros.items():
            if token in table.get("aliases", []):
                return name, table
        return None

    def _match_prefix(token: str) -> tuple[str, dict] | None:
        if not token:
            return None
        for name, table in distros.items():
            for prefix in table.get("prefixes", []):
                if token.startswith(prefix):
                    return name, table
        return None

    for matcher in (_match_exact, _match_prefix):
        result = matcher(variant)
        if result:
            return result

    for ids in (primary, likes):
        for matcher in (_match_exact, _match_prefix):
            for token in ids:
                result = matcher(token)
                if result:
                    return result

    return "generic", distros.get("generic", {})


def system_appgrid_present() -> list[Path]:
    """Return the subset of SYSTEM_APPGRID_PATHS that exist on disk."""
    return [p for p in SYSTEM_APPGRID_PATHS if p.exists()]


def warn_on_system_install(name: str, *, allow_coexist: bool) -> None:
    """Refuse the install (or warn) when a distro package is already on
    the system. Plasma can't reliably load two copies of the same applet
    ID — see SYSTEM_APPGRID_PATHS comment."""
    found = system_appgrid_present()
    if not found:
        return
    info()
    info("error: AppGrid is already installed system-wide via your package manager:")
    for p in found:
        info(f"  - {p}")
    info()
    info("Plasma can't reliably load two copies of the same applet ID — please")
    info("remove the system package first so the universal install can take over.")
    info()
    hint = UNINSTALL_HINTS.get(name)
    if hint:
        info("Suggested for your distro:")
        info(f"  {hint}")
    else:
        info("Try one of these (whichever package manager your distro uses):")
        for h in dict.fromkeys(UNINSTALL_HINTS.values()):
            info(f"  {h}")
    info()
    if allow_coexist:
        info("--allow-coexist set; proceeding anyway. Plasma may still load the")
        info("system copy on next session start.")
        info()
        return
    info("Rerun with --allow-coexist to proceed anyway (not recommended).")
    sys.exit(2)


def plasma_present() -> bool:
    """plasmashell on PATH = Plasma 6 session bin available."""
    return shutil.which("plasmashell") is not None


# The oldest Plasma this package runs on: it is built against Plasma 6.8
# (PLASMA_MIN_VERSION in CMakeLists.txt; it links libPlasma.so.8).
# test_installer keeps the two in step.
MIN_PLASMA = (6, 8)


def plasma_version() -> tuple[int, ...] | None:
    """The running Plasma's version from `plasmashell --version`
    ("plasmashell 6.8.4" -> (6, 8, 4)); None when it cannot be read."""
    try:
        out = subprocess.run(["plasmashell", "--version"], capture_output=True,
                             text=True, timeout=10).stdout
    except (OSError, subprocess.SubprocessError):
        return None
    match = re.search(r"(\d+)\.(\d+)(?:\.(\d+))?", out)
    if not match:
        return None
    return tuple(int(part) for part in match.groups() if part is not None)


# ldd's report of a library that is present but older than the binary needs,
# e.g. a Qt 6.12 build on Qt 6.11: "/lib64/libQt6Core.so.6: version
# `Qt_6.12' not found (required by ...)". It would not load.
LDD_VERSION_RE = re.compile(r"(\S+): version [`']([^']+)' not found")

# The system's own dynamic loader. Run with --list it reports what a file
# needs without executing it; ldd instead may run the interpreter the file
# itself names (PT_INTERP), which a tampered payload chooses. ldd is the
# fallback only where none of these exist.
TRUSTED_LOADERS = (
    "/lib64/ld-linux-x86-64.so.2",
    "/lib/ld-linux-aarch64.so.1",
    "/usr/lib/ld-linux-x86-64.so.2",
    "/usr/lib64/ld-linux-x86-64.so.2",
    "/usr/lib/ld-linux-aarch64.so.1",
)


def dependency_lister() -> list[str] | None:
    """The command that lists a binary's libraries, or None if none exists."""
    for loader in TRUSTED_LOADERS:
        if os.access(loader, os.X_OK):
            return [loader, "--list"]
    return ["ldd"] if shutil.which("ldd") else None


# The QML modules AppGrid's interface imports. ldd sees only ELF files: a
# missing QML module (Kirigami, KCMUtils' QML) let the
# install "succeed" and the launcher then fail to load (review 2026-12-13,
# G6-MI). test_installer keeps this list equal to the imports in package/.
REQUIRED_QML_MODULES = (
    "QtQml.Models", "QtQuick", "QtQuick.Controls", "QtQuick.Layouts", "QtQuick.Window",
    "org.kde.draganddrop", "org.kde.iconthemes", "org.kde.kcmutils", "org.kde.kirigami", "org.kde.kquickcontrols",
    "org.kde.plasma.components", "org.kde.plasma.configuration", "org.kde.plasma.core", "org.kde.plasma.extras",
    "org.kde.plasma.plasmoid", "org.kde.plasma.private.kicker",
)


def qml_import_dirs() -> list[Path]:
    """Where this system's Qt 6 looks for QML modules: the import-path
    variables, Qt's own QML directory, and the usual distro locations."""
    dirs: list[Path] = []
    for var in ("QML_IMPORT_PATH", "QML2_IMPORT_PATH"):
        dirs += [Path(p) for p in os.environ.get(var, "").split(":") if p]
    for tool in ("qtpaths6", "qtpaths"):
        if shutil.which(tool):
            try:
                out = subprocess.run([tool, "--query", "QT_INSTALL_QML"], capture_output=True,
                                     text=True, timeout=10).stdout.strip()
            except (OSError, subprocess.SubprocessError):
                out = ""
            if out:
                dirs.append(Path(out))
            break
    dirs += [Path("/usr/lib/qt6/qml"), Path("/usr/lib64/qt6/qml"), *Path("/usr/lib").glob("*/qt6/qml")]
    return [d for d in dict.fromkeys(dirs) if d.is_dir()]


def missing_qml_modules() -> list[str]:
    """REQUIRED_QML_MODULES with no qmldir in any QML directory; empty when
    no QML directory is found at all (nothing to tell then)."""
    dirs = qml_import_dirs()
    if not dirs:
        return []
    return [module for module in REQUIRED_QML_MODULES
            if not any((d / module.replace(".", "/") / "qmldir").is_file() for d in dirs)]


def unresolved_dependencies() -> list[str]:
    """ldd each bundled .so and the `appgrid` launcher binary; return libs
    the dynamic linker can't resolve, or can only resolve in a version older
    than the build needs (listed as "libQt6Core.so.6 (needs Qt_6.12)"), or
    that ldd could not read."""
    lister = dependency_lister()
    if lister is None:
        return []

    missing: set[str] = set()
    binaries = [*PAYLOAD_DIR.rglob("*.so"), *(PAYLOAD_DIR / "bin").glob("*")]
    for so in binaries:
        try:
            result = subprocess.run([*lister, str(so)], capture_output=True,
                                    text=True, check=False)
        except OSError as err:
            # ldd could not run on it: unreadable, or not a binary. That is
            # no proof it loads; report it rather than install it blind.
            missing.add(f"{so.name} (ldd failed: {err.strerror or err})")
            continue
        out = result.stdout + "\n" + result.stderr
        if result.returncode != 0 and "=>" not in result.stdout:
            # ldd could not read it (no permission, not a dynamic binary): no
            # proof it loads. Report it rather than install it blind.
            first = (result.stderr.strip().splitlines() or ["ldd failed"])[0]
            missing.add(f"{so.name} (ldd failed: {first})")
            continue
        for line in out.splitlines():
            line = line.strip()
            if "=> not found" in line:
                lib = line.split("=>")[0].strip()
                if lib:
                    missing.add(lib)
            elif (m := LDD_VERSION_RE.search(line)):
                missing.add(f"{Path(m.group(1)).name} (needs {m.group(2)})")
    return sorted(missing)


def package_version() -> str:
    """Read + validate the VERSION file stamped by build-package.sh."""
    if not VERSION_FILE.is_file():
        return "unknown"
    raw = VERSION_FILE.read_text(errors="replace").strip()
    if not raw:
        return "unknown"
    if len(raw) > 64 or "\n" in raw:
        die(f"refusing to install: VERSION file is malformed (length "
            f"{len(raw)} or contains newlines).")
    if not VERSION_RE.match(raw):
        die(f"refusing to install: VERSION file content {raw!r} doesn't "
            f"match the expected version format.")
    return raw


def read_existing_manifest() -> tuple[str, set[str], set[str]] | None:
    """Returns (version, rel_paths, abs_paths) or None. Validates each entry."""
    if not USER_MANIFEST.is_file():
        return None
    version = "unknown"
    rel: set[str] = set()
    abs_: set[str] = set()
    for n, raw in enumerate(USER_MANIFEST.read_text().splitlines(), 1):
        line = raw.strip()
        if not line:
            continue
        if line.startswith("#"):
            if line.startswith("# version:"):
                version = line.split(":", 1)[1].strip() or "unknown"
            continue
        if line.startswith("@"):
            entry = line[1:]
            safe_extra(entry)
            abs_.add(entry)
        else:
            safe_rel(line)
            rel.add(line)
    return version, rel, abs_


def version_tuple(v: str) -> tuple:
    """Key for ordering "1.9.8", "v2.0.0", "2.0.0-rc.7": the release's
    numbers, then a release candidate before its release, by its number.
    The rc's number was read as a fourth part of the release, so rc -> final
    was a downgrade (review 2026-12-15, G8-SO)."""
    release, _, pre = v.lstrip("v").partition("-")
    def numbers(text: str) -> tuple[int, ...]:
        parts = re.findall(r"\d+", text)
        return tuple(int(p) for p in parts)
    return (numbers(release), (1,) if not pre else (0, *numbers(pre)))


def describe_transition(old: str, new: str) -> str:
    if old == "unknown" or new == "unknown":
        return f"{old} -> {new} (reinstall)"
    if old == new:
        return f"{new} -> {new} (reinstall)"
    return f"{old} -> {new}" + (" (downgrade)" if version_tuple(new) < version_tuple(old) else "")


def verify_sha256sums() -> None:
    """Verify SHA256SUMS; refuse install if any listed file mismatches or
    any payload file is present but not listed. This catches a damaged or
    partly replaced tarball; it is no signature - who can change the files
    can change SHA256SUMS too (review 2026-12-22, G13).
    """
    if not SHA256SUMS_FILE.is_file():
        die(f"missing SHA256SUMS in this package ({SHA256SUMS_FILE}). "
            f"Refusing to install without an integrity manifest. If you "
            f"built this tarball yourself, re-run packaging/universal/"
            f"build-package.sh which generates SHA256SUMS; if you "
            f"downloaded it, the tarball is corrupt or tampered.")
    listed_paths: set[str] = set()
    hashed_bytes = 0
    for n, raw in enumerate(SHA256SUMS_FILE.read_text().splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        match = SHA256SUMS_RE.match(line)
        if not match:
            die(f"malformed SHA256SUMS line {n}: {raw!r}\n"
                f"  expected: <64 hex chars> <whitespace> <path>")
        expected, rel = match.group(1), match.group(2).strip()
        if any(part == ".." for part in Path(rel).parts) or Path(rel).is_absolute():
            die(f"SHA256SUMS line {n} contains an unsafe path: {rel!r}")
        target = SCRIPT_DIR / rel
        if not target.is_file():
            die(f"missing payload file listed in SHA256SUMS: {rel}")
        # Streamed, and the size cap applies while reading: a crafted
        # multi-GB payload must not be read into memory before it is refused.
        sha = hashlib.sha256()
        with target.open("rb") as stream:
            while chunk := stream.read(1024 * 1024):
                hashed_bytes += len(chunk)
                if hashed_bytes > MAX_PAYLOAD_BYTES:
                    die(f"payload exceeds {MAX_PAYLOAD_BYTES // (1024 * 1024)} MiB "
                        f"size cap — refusing to install something this size.")
                sha.update(chunk)
        digest = sha.hexdigest()
        if digest != expected:
            die(f"SHA256 mismatch for {rel}\n"
                f"  expected: {expected}\n  actual:   {digest}")
        listed_paths.add(rel)

    payload_paths = {str(p.relative_to(SCRIPT_DIR))
                     for p in PAYLOAD_DIR.rglob("*") if p.is_file()}
    uncovered = payload_paths - listed_paths
    if uncovered:
        die("the following payload files are present but NOT covered by "
            "SHA256SUMS:\n  " + "\n  ".join(sorted(uncovered))
            + "\nRefusing to install — the package has unverified files.")


def replace_file(src: Path, target: Path) -> None:
    """Put @p src at @p target as pacman and dpkg do: written beside it, then
    renamed over it. What has the old file open keeps it - a running
    daemon's binary, the plugins plasmashell has mapped - and the new one
    is complete or absent, never half written. Copied over in place, the
    running binary failed with "Text file busy" half-way through an
    upgrade, and the mapped plugins were rewritten under plasmashell
    (review 2026-12-15, G1-SO)."""
    target.parent.mkdir(parents=True, exist_ok=True)
    staged = target.with_name(f".{target.name}.appgrid-new")
    try:
        shutil.copy2(src, staged)
        # Modes from the installer, not the archive (as pacman and dpkg
        # do): executable or not, never setuid or writable by others.
        executable = src.stat().st_mode & 0o111
        staged.chmod(0o755 if executable else 0o644)
        os.replace(staged, target)
    finally:
        staged.unlink(missing_ok=True)


def replace_text(target: Path, text: str, mode: int = 0o644) -> None:
    """Write @p text to @p target as replace_file() puts a file: beside it,
    then renamed over it. Cut short, the old one is whole; a link there is
    replaced, not written through."""
    target.parent.mkdir(parents=True, exist_ok=True)
    staged = target.with_name(f".{target.name}.appgrid-new")
    try:
        staged.write_text(text)
        staged.chmod(mode)
        os.replace(staged, target)
    finally:
        staged.unlink(missing_ok=True)


def install_payload(*, dry_run: bool) -> list[Path]:
    """Copy PAYLOAD_DIR/* into USER_PREFIX/*. Refuse symlinks (escape vector
    via shutil.copy2 following them) and traversal paths."""
    installed: list[Path] = []
    total_bytes = 0
    for src in PAYLOAD_DIR.rglob("*"):
        if src.is_symlink():
            die(f"refusing to install: payload contains a symlink: "
                f"{src.relative_to(PAYLOAD_DIR)}")
        if not src.is_file():
            continue
        rel = src.relative_to(PAYLOAD_DIR)
        target = safe_rel(str(rel))
        total_bytes += src.stat().st_size
        if total_bytes > MAX_PAYLOAD_BYTES:
            die(f"payload exceeds {MAX_PAYLOAD_BYTES // (1024 * 1024)} MiB "
                f"size cap — refusing to install something this size.")
        if len(installed) >= MAX_PAYLOAD_FILES:
            die(f"payload exceeds {MAX_PAYLOAD_FILES}-file cap — refusing "
                f"to install this many files.")
        if dry_run:
            info(f"  {target}")
        else:
            replace_file(src, target)
        installed.append(rel)
    return installed


def write_plasma_env() -> tuple[Path, bool]:
    """Write the plasma-workspace env script. Returns (path, changed): a new
    or changed script (a first install, or an upgrade that adds PATH) needs
    a full log-out for the session to source it; otherwise restarting
    plasmashell is enough."""
    was_new = (not PLASMA_ENV_FILE.is_file()
               or PLASMA_ENV_FILE.read_text(errors="replace") != PLASMA_ENV_CONTENT)
    # Sourced at every login: never half written.
    replace_text(PLASMA_ENV_FILE, PLASMA_ENV_CONTENT, 0o600)
    return PLASMA_ENV_FILE, was_new


def write_autostart() -> Path | None:
    """Put the daemon's autostart entry in the user's autostart directory.
    An entry the user turned off (System Settings > Autostart writes
    Hidden=true into this file) is left as it is, so an upgrade does not
    turn it back on. None when the payload carries no entry."""
    if not AUTOSTART_PAYLOAD.is_file():
        return None
    if AUTOSTART_FILE.is_file() and any(
            line.strip() == "Hidden=true"
            for line in AUTOSTART_FILE.read_text(errors="replace").splitlines()):
        return AUTOSTART_FILE
    replace_text(AUTOSTART_FILE, AUTOSTART_PAYLOAD.read_text())
    return AUTOSTART_FILE


def write_manifest(installed: list[Path], extras: list[Path], version: str) -> None:
    """Write MANIFEST. Format: `# version: X.Y.Z` header, then relative
    payload paths, then `@` + absolute path for each extra outside USER_PREFIX.
    Written beside it and renamed over it: a write cut short leaves the old
    one, never a short one naming part of the install (review 2026-12-14
    second round, G6-DS)."""
    USER_MANIFEST.parent.mkdir(parents=True, exist_ok=True)
    lines = [f"# version: {version}"]
    lines.extend(str(p) for p in sorted(installed))
    for extra in extras:
        lines.append(f"@{extra}")
    staged = USER_MANIFEST.with_name(USER_MANIFEST.name + ".new")
    staged.write_text("\n".join(lines) + "\n")
    os.replace(staged, USER_MANIFEST)


def write_manifest_before_copy(existing, new_rel: set[str], new_abs: set[str],
                               version: str) -> None:
    """Record every file that may be on disk - the old install's and the
    new payload's - before anything is removed or copied. An upgrade cut
    short (Ctrl-C, a full disk, a power loss) then still has a MANIFEST that
    names each of them, and uninstall removes them all; written last, it
    named only the old files (review 2026-12-14, G6-DS). The final MANIFEST
    replaces it once the copy is done; until then it says the old version,
    which is what is on disk (second round, G6-DS)."""
    old_version, old_rel, old_abs = existing if existing else (version, set(), set())
    write_manifest([Path(p) for p in old_rel | new_rel],
                   extras=[Path(p) for p in sorted(old_abs | new_abs)], version=old_version)


def remove_orphans(existing_rel: set[str], existing_abs: set[str],
                   new_rel: set[str], new_abs: set[str],
                   *, dry_run: bool) -> int:
    """Delete files the prior install placed that this version no longer ships."""
    removed = 0
    for rel in sorted(existing_rel - new_rel):
        target = safe_rel(rel)
        if not target.exists() and not target.is_symlink():
            continue
        if dry_run:
            info(f"  rm {target}")
        else:
            target.unlink()
        removed += 1
    for abs_path in sorted(existing_abs - new_abs):
        target = safe_extra(abs_path)
        if not target.exists() and not target.is_symlink():
            continue
        if dry_run:
            info(f"  rm {target}")
        else:
            target.unlink()
        removed += 1
    return removed


def put_payload(existing, new_rel: set[str], new_abs: set[str]) -> list[Path]:
    """Copy the new files, then delete what the old install had and this one
    has not. In that order an upgrade cut short leaves the old one whole, or
    a mix of the two - never the old one with files missing (review
    2026-12-21, G3). Only an old file in the way of a new directory goes
    first."""
    if not existing:
        return install_payload(dry_run=False)
    _, old_rel, old_abs = existing
    in_the_way = {old for old in old_rel - new_rel
                  if any(new.startswith(old + "/") for new in new_rel)}
    remove_orphans(in_the_way, set(), set(), set(), dry_run=False)
    installed = install_payload(dry_run=False)
    remove_orphans(old_rel - in_the_way, old_abs, new_rel, new_abs, dry_run=False)
    return installed


def refresh_service_cache() -> None:
    if shutil.which("kbuildsycoca6"):
        subprocess.run(["kbuildsycoca6"], stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL, check=False)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.strip().splitlines()[0])
    parser.add_argument("-y", "--yes", action="store_true",
                        help="skip interactive confirmations (install only; "
                             "does not restart plasmashell)")
    parser.add_argument("-r", "--restart-plasmashell", action="store_true",
                        help="on upgrade, restart plasmashell after install")
    parser.add_argument("--dry-run", action="store_true",
                        help="print what would happen without writing files")
    parser.add_argument("--allow-coexist", action="store_true",
                        help="install on top of a system-wide distro package "
                             "(not recommended — Plasma may load the system copy)")
    args = parser.parse_args()

    refuse_if_root()
    validate_home()

    if not PAYLOAD_DIR.is_dir():
        die(f"missing payload: {PAYLOAD_DIR}\n"
            f"run this from the unpacked universal package directory.")

    if not DISTROS_TOML.is_file():
        die(f"missing distros.toml: {DISTROS_TOML}")
    with DISTROS_TOML.open("rb") as fp:
        distros = tomllib.load(fp)

    name, table = detect_distro(distros)
    info(f"Detected: {table.get('display', name)}")

    # Bail before doing anything when a distro package is already installed.
    # We pass `name` so we can suggest the right uninstall command.
    warn_on_system_install(name, allow_coexist=args.allow_coexist)

    if not plasma_present():
        info()
        info("error: Plasma 6 not found (no `plasmashell` on PATH).")
        if "notes" in table:
            info()
            info(table["notes"])
        pkgs = table.get("packages", [])
        if "install" in table:
            cmd = table["install"].format(packages=" ".join(pkgs))
            info()
            info("Install the runtime dependencies first:")
            info(f"  {cmd}")
        elif pkgs:
            info()
            info("Your distro isn't in our mapping; install these via your package manager:")
            for pkg in pkgs:
                info(f"  - {pkg}")
        info()
        return 1

    # A Plasma older than the package needs: the libraries are present but
    # too old, and no package the distro table names would change that.
    found = plasma_version()
    if found is not None and found < MIN_PLASMA:
        need = ".".join(str(part) for part in MIN_PLASMA)
        info()
        info(f"error: this is Plasma {'.'.join(str(part) for part in found)}; "
             f"AppGrid {package_version()} needs Plasma {need} or newer.")
        info("On an older Plasma, use the AppGrid 1.9.x universal package:")
        info("  https://github.com/xarbit/plasma6-applet-appgrid/releases")
        info()
        return 1

    verify_sha256sums()

    missing_libs = unresolved_dependencies()
    if missing_libs:
        info()
        info("error: AppGrid's bundled plugin can't resolve these libraries on this system:")
        for lib in missing_libs:
            info(f"  - {lib}")
        info()
        if any("(needs " in lib for lib in missing_libs):
            info("An entry marked \"needs\" is installed, but older than this")
            info("package was built against: update your system, or use your")
            info("distro's own AppGrid package.")
            info()
        pkgs = table.get("packages", [])
        if "install" in table:
            cmd = table["install"].format(packages=" ".join(pkgs))
            info("Install the AppGrid runtime dependencies via your package manager:")
            info(f"  {cmd}")
        elif "notes" in table:
            info(table["notes"])
            info()
            info("If you're sure the listed libraries are part of your base image,")
            info("file a bug — our universal package may be linked against versions")
            info("your distro doesn't yet ship.")
        else:
            info("Install the equivalent packages for your distro:")
            for pkg in pkgs:
                info(f"  - {pkg}")
        info()
        return 1

    missing_qml = missing_qml_modules()
    if missing_qml:
        info()
        info("error: these QML modules AppGrid's interface uses are not installed:")
        for module in missing_qml:
            info(f"  - {module}")
        info()
        info("They come with KDE Plasma and its frameworks: install your distro's")
        info("Plasma desktop packages (KDE Frameworks QML modules included).")
        info()
        return 1

    new_version = package_version()
    existing = read_existing_manifest()
    new_rel_paths = {str(p.relative_to(PAYLOAD_DIR))
                     for p in PAYLOAD_DIR.rglob("*") if p.is_file()}
    new_abs_paths = {str(PLASMA_ENV_FILE)}
    if AUTOSTART_PAYLOAD.is_file():
        new_abs_paths.add(str(AUTOSTART_FILE))

    file_count = len(new_rel_paths)
    info()
    if existing:
        old_version, old_rel, old_abs = existing
        orphans = (old_rel - new_rel_paths) | (old_abs - new_abs_paths)
        info(f"Existing install detected: {describe_transition(old_version, new_version)}")
        info(f"  payload: {file_count} files into {USER_PREFIX}/  (overwrite in place)")
        if orphans:
            info(f"  orphans: {len(orphans)} files from the prior install will be removed")
        info()
        # A dry run changes nothing: it shows what would happen without
        # asking first (review 2026-12-14, G4-GLM).
        if not args.dry_run and not confirm("Proceed?", assume_yes=args.yes):
            info("Aborted.")
            return 0
    else:
        info(f"About to install {file_count} files into {USER_PREFIX}/")
        info(f"  version: {new_version}")
        info(f"  source:  {PAYLOAD_DIR}")
        info(f"  target:  {USER_PREFIX}")
        info()
        # A dry run changes nothing: it shows what would happen without
        # asking first (review 2026-12-14, G4-GLM).
        if not args.dry_run and not confirm("Proceed?", assume_yes=args.yes):
            info("Aborted.")
            return 0

    if args.dry_run:
        if existing:
            old_version, old_rel, old_abs = existing
            info("[dry-run] would remove orphans:")
            remove_orphans(old_rel, old_abs, new_rel_paths, new_abs_paths, dry_run=True)
        info("[dry-run] would copy:")
        install_payload(dry_run=True)
        return 0

    write_manifest_before_copy(existing, new_rel_paths, new_abs_paths, new_version)
    installed = put_payload(existing, new_rel_paths, new_abs_paths)
    # The folders an earlier package left, where they are empty now: one hid
    # Plasma's desktop shell, the others are packages Plasma warns of
    # (appgridrules.paths()).
    rules.prune_empty(_PATHS.stale_dirs)
    env_script, env_was_new = write_plasma_env()
    autostart = write_autostart()
    extras = [env_script] + ([autostart] if autostart else [])
    write_manifest(installed, extras=extras, version=new_version)
    refresh_service_cache()

    info()
    info("Installed.")
    info(f"  Plugin path enabler: {env_script}")
    info()
    if env_was_new:
        info("New session environment (Qt plugin path, ~/.local/bin on PATH,")
        info("AppGrid's data directory) — Plasma needs to re-read it. Log out and")
        info("log back in, then plasmashell can load the .so and start the launcher;")
        info("a launcher widget of AppGrid 1.9 moves to 2.0 at that start.")
        info(f"(A plain `{restart_command()}` doesn't reload")
        info("the session env, so the full log-out cycle is what matters the first time.)")
    else:
        info("Upgrade — the session already has QT_PLUGIN_PATH set from the prior")
        info("install. Plasmashell still needs to restart so it drops the old .so")
        info("from memory and loads the new one.")
        info()
        # -y deliberately does NOT restart (unattended = non-destructive);
        # only -r asks for the restart explicitly.
        if args.restart_plasmashell:
            should_restart = True
        elif args.yes:
            should_restart = False
        else:
            should_restart = confirm("Restart plasmashell now?", assume_yes=False)
        if should_restart:
            info("Restarting plasmashell...")
            restart_plasmashell()
            info("Done.")
        else:
            info("Restart manually when convenient:")
            info(f"  {restart_command()}")
    info()
    info("To uninstall later, run:")
    info(f"  {SCRIPT_DIR / 'uninstall.sh'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
