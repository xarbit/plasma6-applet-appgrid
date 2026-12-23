# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
The rules install.py and uninstall.py share: where AppGrid's files go,
which paths a MANIFEST may name, and the prompts. One module, so a rule is
changed once - each script kept its own copy, and changes had to be made
twice (review 2026-12-14 second round, R1-DS (G)).

No path is fixed at import: they follow $HOME and $XDG_CONFIG_HOME when
paths() is called, so a test that sets them and reloads a script gets its
own.
"""

from __future__ import annotations

import os
import sys
from pathlib import Path
from types import SimpleNamespace

# plasma-workspace sources every *.sh in <GenericConfigLocation>/
# plasma-workspace/env at session start: the env script AppGrid drops there.
PLASMA_ENV_NAME = "appgrid-user-local.sh"
# The XDG autostart entry that pre-warms the daemon at login.
AUTOSTART_NAME = "dev.xarbit.appgrid.autostart.desktop"


def config_home() -> Path:
    """GenericConfigLocation: $XDG_CONFIG_HOME when it is set (an absolute
    path, per the XDG spec), else ~/.config."""
    xdg = os.environ.get("XDG_CONFIG_HOME", "")
    return Path(xdg) if os.path.isabs(xdg) else Path.home() / ".config"


def paths() -> SimpleNamespace:
    """Every place the installer writes and the uninstaller may remove."""
    user_prefix = Path.home() / ".local"
    plasma_env_file = config_home() / "plasma-workspace" / "env" / PLASMA_ENV_NAME
    # Where releases before 1.9.8 always wrote it; an upgrade's old MANIFEST
    # may still name it, and it must be removable.
    legacy_plasma_env_file = Path.home() / ".config" / "plasma-workspace" / "env" / PLASMA_ENV_NAME
    autostart_file = config_home() / "autostart" / AUTOSTART_NAME
    # A 2.0 development package put Plasma's shell update script here: Plasma
    # never runs one from the user's own data directory, and the folder,
    # even empty, hid the desktop shell's own package - plasmashell loaded
    # no desktop (scripts/qa/universal.sh, 2026-12-23). Taken away where it
    # holds nothing else.
    # 1.8 put each widget's QML package in ~/.local/share/plasma/plasmoids;
    # from 1.9 on it is in the widget's plugin. Its files go with the old
    # MANIFEST, its folders stayed, empty, and Plasma warned of a package
    # without metadata at every start (scripts/qa/universal.sh, FROM=1.8.5).
    plasmoids = user_prefix / "share" / "plasma" / "plasmoids"
    stale_dirs = (
        user_prefix / "share" / "plasma" / "shells" / "org.kde.plasma.desktop",
        plasmoids / "dev.xarbit.appgrid",
        plasmoids / "dev.xarbit.appgrid.panel",
    )
    return SimpleNamespace(
        user_prefix=user_prefix,
        user_manifest=user_prefix / "share" / "appgrid" / "MANIFEST",
        plasma_env_file=plasma_env_file,
        legacy_plasma_env_file=legacy_plasma_env_file,
        autostart_file=autostart_file,
        # The absolute paths a MANIFEST may name; a tampered one pointing
        # anywhere else is refused.
        allowed_abs_extras=frozenset({plasma_env_file, legacy_plasma_env_file, autostart_file}),
        # Dirs pruned (only if empty) after an uninstall. Listed, so the whole
        # ~/.local tree is never walked: the bookkeeping dir, the build-id's
        # dir and the core library's private dir (lib, or lib64 for a payload
        # built on a lib64 distro) - review 2026-12-14, G6-MI; second round,
        # G6-DS.
        prune_candidates=(
            user_prefix / "share" / "appgrid",
            user_prefix / "share" / "dev.xarbit.appgrid",
            user_prefix / "lib" / "appgrid",
            user_prefix / "lib64" / "appgrid",
            *stale_dirs,
        ),
        stale_dirs=stale_dirs,
    )


def prune_empty(roots) -> None:
    """Each of @p roots and the directories under it, bottom up, where they
    are empty; a directory with anything in it stays."""
    for root in roots:
        if not root.is_dir() or root.is_symlink():
            continue
        for path in sorted(root.rglob("*"), reverse=True):
            if path.is_dir() and not path.is_symlink() and not any(path.iterdir()):
                path.rmdir()
        if not any(root.iterdir()):
            root.rmdir()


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


def refuse_if_root(verb: str) -> None:
    """@p verb: "install" or "uninstall", for the message."""
    if hasattr(os, "geteuid") and os.geteuid() == 0:
        die(f"refusing to {verb} as root — the universal package lives in "
            "the invoking user's ~/.local/. Run as your normal user; sudo "
            "is never needed.")


def validate_home(verb: str) -> None:
    home = Path.home()
    if not home.is_absolute() or home == Path("/") or str(home) == "":
        die(f"refusing to {verb}: $HOME ({home}) is not a sane user directory.")


def safe_rel(rel: str, user_prefix: Path, what: str) -> Path:
    """@p rel under @p user_prefix, or die: no `..`, nothing absolute, and
    resolved still inside it (a symlink may not lead out). @p what names
    the path for the message ("payload path", "MANIFEST entry"). The two
    scripts spelt this two ways; this is the stricter, both checks first."""
    if Path(rel).is_absolute() or any(part == ".." for part in Path(rel).parts):
        die(f"{what} has an unsafe relative path: {rel!r}")
    candidate = (user_prefix / rel).resolve()
    # Inside the prefix, or inside its top directory (share, bin, lib) where
    # that is a symlink of the owner's own (stow, chezmoi): their layout, not
    # a way out. A link below that leading out is still refused (review
    # 2026-12-15, G7-SO).
    top = user_prefix.joinpath(*Path(rel).parts[:1])
    for root in (user_prefix.resolve(), top.resolve()):
        if candidate.is_relative_to(root):
            return candidate
    die(f"{what} escapes {user_prefix}: {rel!r} -> {candidate}")


def safe_extra(abs_path: str, allowed_abs_extras: frozenset) -> Path:
    """@p abs_path, if it is one of ours: an allowed path, or the env
    script or the autostart entry by shape inside the home - the config dir
    may have moved since the install (an uninstall may run without
    $XDG_CONFIG_HOME set), but a tampered MANIFEST must not reach a file of
    our name elsewhere, /etc/xdg's or another user's (review 2026-12-14,
    G3-GLM). Anything else dies."""
    candidate = Path(abs_path).resolve()
    allowed = {p.resolve() for p in allowed_abs_extras}
    in_home = candidate.is_relative_to(Path.home().resolve())
    is_env_script = (in_home and candidate.name == PLASMA_ENV_NAME
                     and candidate.parent.parts[-2:] == ("plasma-workspace", "env"))
    is_autostart = (in_home and candidate.name == AUTOSTART_NAME
                    and candidate.parent.name == "autostart")
    if candidate not in allowed and not is_env_script and not is_autostart:
        die(f"refusing to touch a path outside the allowlist: {abs_path}")
    return candidate
