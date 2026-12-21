#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
AppGrid universal-package installer.

Extracts the bundled payload into `~/.local/`, where Plasma 6 picks
up user-installed plasmoids alongside system ones. The package carries one
payload per libPlasma SONAME (`files-plasma7/`, `files-plasma8/`, ...) and
installs the one this system can load. Never installs OS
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

SCRIPT_DIR = Path(__file__).resolve().parent
# One payload per libPlasma SONAME: Plasma 6.7 ships libPlasma.so.7,
# 6.8+ ship .so.8, and a binary links exactly one (#217). A plain files/
# (single local build) is still accepted. main() sets PAYLOAD_DIR to the
# payload selected for this system.
PAYLOAD_RE = re.compile(r"^files-plasma(\d+)$")
PAYLOAD_DIR = SCRIPT_DIR / "files"
LIB_DIRS = ("/usr/lib", "/usr/lib64", "/lib", "/lib64")
MANIFEST_FILE = SCRIPT_DIR / "MANIFEST"
SHA256SUMS_FILE = SCRIPT_DIR / "SHA256SUMS"
DISTROS_TOML = SCRIPT_DIR / "distros.toml"
VERSION_FILE = SCRIPT_DIR / "VERSION"

USER_PREFIX = Path.home() / ".local"
USER_MANIFEST = USER_PREFIX / "share" / "appgrid" / "MANIFEST"

MAX_PAYLOAD_FILES = 5000
MAX_PAYLOAD_BYTES = 100 * 1024 * 1024
SHA256SUMS_RE = re.compile(r"^([0-9a-f]{64})\s+(\S.*)$")
VERSION_RE = re.compile(r"^v?\d+(\.\d+){0,3}(-[0-9A-Za-z.\-]+)?(\+[0-9A-Za-z.\-]+)?$")

# Qt's plugin search path is baked at build time to /usr/lib/qt6/plugins
# and doesn't look under ~/.local/. plasma-workspace sources every *.sh
# in <GenericConfigLocation>/plasma-workspace/env at session start, so we
# drop a tiny script there. GenericConfigLocation is $XDG_CONFIG_HOME when it
# is set (an absolute path, per the XDG spec), else ~/.config.
def _config_home() -> Path:
    xdg = os.environ.get("XDG_CONFIG_HOME", "")
    return Path(xdg) if os.path.isabs(xdg) else Path.home() / ".config"


PLASMA_ENV_DIR = _config_home() / "plasma-workspace" / "env"
PLASMA_ENV_NAME = "appgrid-user-local.sh"
PLASMA_ENV_FILE = PLASMA_ENV_DIR / "appgrid-user-local.sh"
# Where releases before 1.9.8 always wrote it; an upgrade's old MANIFEST
# may still name it, and it must be removable.
LEGACY_PLASMA_ENV_FILE = (Path.home() / ".config" / "plasma-workspace" / "env"
                          / "appgrid-user-local.sh")

# Allowlist of absolute paths uninstall is permitted to touch. Tampered
# MANIFEST entries pointing anywhere else are rejected.
ALLOWED_ABS_EXTRAS = frozenset({PLASMA_ENV_FILE, LEGACY_PLASMA_ENV_FILE})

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
    for name in ("dev.xarbit.appgrid.so", "dev.xarbit.appgrid.panel.so")
)

# Per-distro-family hint for the uninstall command. Keyed by the table
# name in distros.toml — unknown names fall through to the generic list.
UNINSTALL_HINTS = {
    "arch":         "sudo pacman -R plasma6-applets-appgrid",
    "fedora":       "sudo dnf remove plasma-applet-appgrid",
    "openmandriva": "sudo dnf remove plasma-applet-appgrid",
    "debian":       "sudo apt remove plasma-applet-appgrid",
    "suse":         "sudo zypper remove plasma6-applet-appgrid",
    "gentoo":       "sudo emerge -C kde-misc/plasma6-applet-appgrid",
}
PLASMA_ENV_CONTENT = """\
#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Added by AppGrid's universal installer. Plasma-workspace sources this
# at session start so plasmashell can discover the .so under ~/.local/.
# With XDG_DATA_HOME set elsewhere, it also adds ~/.local/share to
# XDG_DATA_DIRS, so the applet's icon and metainfo are found.
# Safe to remove if you uninstall AppGrid.

_appgrid_path="$HOME/.local/lib/qt6/plugins"
case ":${QT_PLUGIN_PATH:-}:" in
    *":$_appgrid_path:"*) ;;
    *) export QT_PLUGIN_PATH="$_appgrid_path${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}" ;;
esac
_appgrid_path="$HOME/.local/share"
if [ "${XDG_DATA_HOME:-$_appgrid_path}" != "$_appgrid_path" ]; then
    case ":${XDG_DATA_DIRS:=/usr/local/share:/usr/share}:" in
        *":$_appgrid_path:"*) ;;
        *) export XDG_DATA_DIRS="$XDG_DATA_DIRS:$_appgrid_path" ;;
    esac
fi
unset _appgrid_path
"""


def die(msg: str, code: int = 1) -> None:
    print(f"error: {msg}", file=sys.stderr)
    sys.exit(code)


def info(msg: str = "") -> None:
    print(msg)


def confirm(prompt: str, *, assume_yes: bool) -> bool:
    if assume_yes:
        return True
    try:
        reply = input(f"{prompt} [y/N] ").strip().lower()
    except EOFError:  # no terminal (stdin closed): treat as "no"
        info()
        return False
    return reply in ("y", "yes")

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
    if hasattr(os, "geteuid") and os.geteuid() == 0:
        die("refusing to install as root — the universal package goes into "
            "the invoking user's ~/.local/. Run as your normal user; sudo "
            "is never needed.")


def validate_home() -> None:
    home = Path.home()
    if not home.is_absolute() or home == Path("/") or str(home) == "":
        die(f"refusing to install: $HOME ({home}) is not a sane user "
            f"directory.")


def safe_rel(rel: str) -> Path:
    """Reject `..` traversal and resolve under USER_PREFIX."""
    if any(part == ".." for part in Path(rel).parts) or Path(rel).is_absolute():
        die(f"payload path has an unsafe relative path: {rel!r}")
    candidate = (USER_PREFIX / rel).resolve()
    # Inside the prefix, or inside its top directory (share, bin, lib) where
    # that is a symlink of the owner's own (stow, chezmoi): their layout, not
    # a way out. A link below that leading out is still refused (review
    # 2026-12-15, G7-SO).
    top = USER_PREFIX.joinpath(*Path(rel).parts[:1])
    for root in (USER_PREFIX.resolve(), top.resolve()):
        if candidate.is_relative_to(root):
            return candidate
    die(f"payload path escapes USER_PREFIX: {rel!r} -> {candidate}")


def safe_extra(abs_path: str) -> Path:
    """Reject absolute paths that are not one of ours: the plasma-workspace
    env script, wherever $XDG_CONFIG_HOME put it when it was installed
    (an uninstall may run without that variable set). A tampered MANIFEST
    can name nothing else."""
    candidate = Path(abs_path).resolve()
    allowed = {p.resolve() for p in ALLOWED_ABS_EXTRAS}
    # By shape only inside the home: the config dir may have moved since
    # the install, but a tampered MANIFEST must not reach a file of our
    # name elsewhere - /etc/xdg's, another user's.
    in_home = candidate.is_relative_to(Path.home().resolve())
    is_env_script = (in_home and candidate.name == PLASMA_ENV_NAME
                     and candidate.parent.parts[-2:] == ("plasma-workspace", "env"))
    if candidate not in allowed and not is_env_script:
        die(f"refusing to handle absolute path outside the allowlist: "
            f"{abs_path}")
    return candidate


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


def payload_soname(payload: Path) -> str:
    """The libPlasma SONAME a payload dir is built for ("" for legacy files/)."""
    m = PAYLOAD_RE.match(payload.name)
    return m.group(1) if m else ""


def distro_packages(table: dict, soname: str) -> list[str]:
    """The table's package list, with {soname} filled for distros that name
    the libPlasma package by its SONAME (libPlasma7 / libPlasma8). With no
    SONAME known, such packages are left out: plasma-workspace, also in the
    list, pulls in the right one, and naming a wrong one fails the command."""
    return [p.replace("{soname}", soname) for p in table.get("packages", [])
            if soname or "{soname}" not in p]


def plasma_present() -> bool:
    """plasmashell on PATH = Plasma 6 session bin available."""
    return shutil.which("plasmashell") is not None


def payload_dirs() -> list[Path]:
    """Payload dirs in this package, newest libPlasma SONAME first."""
    variants = [(int(m.group(1)), p) for p in SCRIPT_DIR.iterdir()
                if p.is_dir() and (m := PAYLOAD_RE.match(p.name))]
    if variants:
        return [p for _, p in sorted(variants, reverse=True)]
    legacy = SCRIPT_DIR / "files"
    return [legacy] if legacy.is_dir() else []


def system_has_lib(name: str) -> bool:
    """Whether a shared library file exists in a standard lib dir."""
    dirs = [Path(d) for d in LIB_DIRS] + sorted(Path("/usr/lib").glob("*-linux-gnu"))
    return any((d / name).exists() for d in dirs)


def select_payload(payloads: list[Path]) -> tuple[Path, list[str]]:
    """Pick the newest payload whose bundled .so files all resolve here.

    Without ldd, fall back to which libPlasma.so.N exists. If none resolves,
    return the payload missing the fewest libs, for the error message.
    """
    if len(payloads) > 1 and dependency_lister() is None:
        for payload in payloads:
            m = PAYLOAD_RE.match(payload.name)
            if m and system_has_lib(f"libPlasma.so.{m.group(1)}"):
                return payload, []
        return payloads[0], []
    best: tuple[Path, list[str]] | None = None
    for payload in payloads:
        missing = unresolved_dependencies(payload)
        if not missing:
            return payload, []
        if best is None or len(missing) < len(best[1]):
            best = (payload, missing)
    assert best is not None
    return best


# ldd's report of a library that is present but older than the binary needs,
# e.g. a Qt 6.12 build on Qt 6.11: "/lib64/libQt6Core.so.6: version
# `Qt_6.12' not found (required by ...)". The plugin would not load.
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


def unresolved_dependencies(payload: Path) -> list[str]:
    """List each bundled .so's libraries with the system loader; return libs
    it can't resolve, or can only resolve in a version older than the build
    needs (listed as "libQt6Core.so.6 (needs Qt_6.12)"), or that it could not
    read."""
    lister = dependency_lister()
    if lister is None:
        return []

    missing: set[str] = set()
    for so in payload.rglob("*.so"):
        try:
            result = subprocess.run([*lister, str(so)], capture_output=True,
                                    text=True, check=False)
        except OSError as err:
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


def verify_sha256sums(payloads: list[Path]) -> None:
    """Verify SHA256SUMS; refuse install if any listed file mismatches or
    any payload file is present but not listed (defeats attacker dropping
    extra unverified binaries into files/).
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
                     for payload in payloads
                     for p in payload.rglob("*") if p.is_file()}
    uncovered = payload_paths - listed_paths
    if uncovered:
        die("the following payload files are present but NOT covered by "
            "SHA256SUMS:\n  " + "\n  ".join(sorted(uncovered))
            + "\nRefusing to install — the package has unverified files.")


def replace_file(src: Path, target: Path) -> None:
    """Put @p src at @p target as pacman and dpkg do: written beside it, then
    renamed over it. What has the old file open keeps it - the plugins
    plasmashell has mapped, a running program - and the new one is
    complete or absent, never half written. Copied over in place, the
    mapped plugins were rewritten under plasmashell, and a running program
    failed the install half-way with "Text file busy" (review 2026-12-15,
    G1-SO)."""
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
    """Write the plasma-workspace env script. Returns (path, was_new) so the
    caller can tell first-install from upgrade (first install requires a
    full log-out to source QT_PLUGIN_PATH; upgrade just needs plasmashell)."""
    was_new = not PLASMA_ENV_FILE.exists()
    # Sourced at every login: never half written.
    replace_text(PLASMA_ENV_FILE, PLASMA_ENV_CONTENT, 0o600)
    return PLASMA_ENV_FILE, was_new


def write_manifest(installed: list[Path], extras: list[Path], version: str) -> None:
    """Write MANIFEST. Format: `# version: X.Y.Z` header, then relative
    payload paths, then `@` + absolute path for each extra outside USER_PREFIX.
    Written beside it and renamed over it: a write cut short leaves the old
    one, never a short one naming part of the install (port of main
    24f16ff)."""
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
    named only the old files (port of main 680a5fd). The final MANIFEST
    replaces it once the copy is done; until then it says the old version,
    which is what is on disk (port of main 24f16ff)."""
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
    global PAYLOAD_DIR

    refuse_if_root()
    validate_home()

    payloads = payload_dirs()
    if not payloads:
        die(f"missing payload: no files-plasma*/ or files/ in {SCRIPT_DIR}\n"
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
        # No Plasma yet, so no libPlasma to match a payload against.
        pkgs = distro_packages(table, "")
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

    verify_sha256sums(payloads)

    PAYLOAD_DIR, missing_libs = select_payload(payloads)
    if len(payloads) > 1 and not missing_libs:
        info(f"Using payload: {PAYLOAD_DIR.name}")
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
        pkgs = distro_packages(table, payload_soname(PAYLOAD_DIR))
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

    new_version = package_version()
    existing = read_existing_manifest()
    new_rel_paths = {str(p.relative_to(PAYLOAD_DIR))
                     for p in PAYLOAD_DIR.rglob("*") if p.is_file()}
    new_abs_paths = {str(PLASMA_ENV_FILE)}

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
        # asking first.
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
        # asking first.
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
    env_script, env_was_new = write_plasma_env()
    write_manifest(installed, extras=[env_script], version=new_version)
    refresh_service_cache()

    info()
    info("Installed.")
    info(f"  Plugin path enabler: {env_script}")
    info()
    if env_was_new:
        info("First install — Plasma needs to re-read its session environment to")
        info("pick up the new Qt plugin path. Log out and log back in, then")
        info("plasmashell can load the .so.")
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
