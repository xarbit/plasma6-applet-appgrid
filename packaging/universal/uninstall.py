#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
Removes the files installed by install.py from ~/.local/, reading the
manifest written there at install time. Refuses to delete anything not
listed in the manifest — the universal package only ever cleans up what
it placed itself.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

import appgridrules as rules

# The shared rules (appgridrules.py, review 2026-12-14 second round,
# R1-DS (G)); the names this script and its tests read stay.
_PATHS = rules.paths()
USER_PREFIX = _PATHS.user_prefix
USER_MANIFEST = _PATHS.user_manifest
PLASMA_ENV_NAME = rules.PLASMA_ENV_NAME
PLASMA_ENV_FILE = _PATHS.plasma_env_file
LEGACY_PLASMA_ENV_FILE = _PATHS.legacy_plasma_env_file
AUTOSTART_NAME = rules.AUTOSTART_NAME
AUTOSTART_FILE = _PATHS.autostart_file
ALLOWED_ABS_EXTRAS = _PATHS.allowed_abs_extras
PRUNE_CANDIDATES = _PATHS.prune_candidates

die = rules.die
info = rules.info
confirm = rules.confirm


def refuse_if_root() -> None:
    rules.refuse_if_root("uninstall")


def validate_home() -> None:
    rules.validate_home("uninstall")


def safe_rel(rel: str) -> Path:
    return rules.safe_rel(rel, USER_PREFIX, "MANIFEST entry")


def safe_extra(abs_path: str) -> Path:
    return rules.safe_extra(abs_path, ALLOWED_ABS_EXTRAS)


def prune_empty_dirs() -> None:
    for root in PRUNE_CANDIDATES:
        if not root.exists():
            continue
        for path in sorted(root.rglob("*"), reverse=True):
            if path.is_dir() and not any(path.iterdir()):
                path.rmdir()
        if root.is_dir() and not any(root.iterdir()):
            root.rmdir()


def remove_bookkeeping() -> None:
    """After the files: the MANIFEST, a staged copy a write cut short left
    behind, and the bookkeeping dirs left empty."""
    USER_MANIFEST.unlink(missing_ok=True)
    USER_MANIFEST.with_name(USER_MANIFEST.name + ".new").unlink(missing_ok=True)
    prune_empty_dirs()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.strip().splitlines()[0])
    parser.add_argument("-y", "--yes", action="store_true",
                        help="skip interactive confirmation")
    parser.add_argument("--dry-run", action="store_true",
                        help="print what would happen without removing files")
    args = parser.parse_args()

    refuse_if_root()
    validate_home()

    if not USER_MANIFEST.is_file():
        die(f"no AppGrid manifest at {USER_MANIFEST}\n"
            f"either it was never installed via this package, or the manifest was removed.")

    # MANIFEST line shapes:
    #   `# version: X.Y.Z` — informational header
    #   `share/foo/bar`    — relative to USER_PREFIX
    #   `@/abs/path`       — absolute, must be in ALLOWED_ABS_EXTRAS
    installed_version = "unknown"
    rel_entries: list[str] = []
    abs_entries: list[str] = []
    for raw in USER_MANIFEST.read_text().splitlines():
        line = raw.strip()
        if not line:
            continue
        if line.startswith("#"):
            if line.startswith("# version:"):
                installed_version = line.split(":", 1)[1].strip() or "unknown"
            continue
        if line.startswith("@"):
            entry = line[1:]
            safe_extra(entry)
            abs_entries.append(entry)
        else:
            safe_rel(line)
            rel_entries.append(line)

    total = len(rel_entries) + len(abs_entries)
    info(f"Found AppGrid universal install (version: {installed_version})")
    info(f"About to remove {total} files (including {len(abs_entries)} extras outside {USER_PREFIX})")
    # A dry run changes nothing: it shows what would go without asking, as
    # the installer's does.
    if not args.dry_run and not confirm("Proceed?", assume_yes=args.yes):
        info("Aborted.")
        return 0

    for rel in rel_entries:
        target = safe_rel(rel)
        if not target.exists() and not target.is_symlink():
            continue
        if args.dry_run:
            info(f"  rm {target}")
        else:
            target.unlink()
    for abs_path in abs_entries:
        target = safe_extra(abs_path)
        if not target.exists() and not target.is_symlink():
            continue
        if args.dry_run:
            info(f"  rm {target}")
        else:
            target.unlink()

    if not args.dry_run:
        remove_bookkeeping()
        if shutil.which("kbuildsycoca6"):
            subprocess.run(["kbuildsycoca6"], stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL, check=False)

    info("Done.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
