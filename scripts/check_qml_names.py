#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Fail on a QML name that resolves to nothing - an id that was removed, a
typo - which qmllint's "unqualified" check finds but .qmllint.ini turns off:
there it would drown in KLocalizedContext's i18n*() globals, which qmllint
does not know. This runs qmllint with the check on and lets only those
through. (A removed id once made Enter in "/" open nothing: f19b6b0,
fixed in 3163b95 - review 2026-12-14.)

    scripts/check_qml_names.py SOURCE_DIR QML_IMPORT_DIR [QMLLINT [QT_QML_DIR]]

The package is staged as the lint step stages it: each variant's main.qml,
and the standalone window's files, beside contents/ui.
"""
import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

source = pathlib.Path(sys.argv[1])
imports = sys.argv[2]
qmllint = sys.argv[3] if len(sys.argv) > 3 else "/usr/lib/qt6/bin/qmllint"
qt_qml = sys.argv[4] if len(sys.argv) > 4 else "/usr/lib/qt6/qml"

# The globals KLocalizedContext sets on the QML engine.
GLOBALS = re.compile(r"^x?i18n[a-z]*$")

ui = source / "package/contents/ui"
stages = {
    "center": [source / "package/variants/center/main.qml"],
    "panel": [source / "package/variants/panel/main.qml"],
    "standalone": sorted((source / "package/standalone").glob("*.qml")),
}

failed = []
with tempfile.TemporaryDirectory() as tmp:
    for name, extra in stages.items():
        stage = pathlib.Path(tmp) / name
        shutil.copytree(ui, stage)
        for f in extra:
            shutil.copy(f, stage)
        files = sorted(str(p) for p in stage.rglob("*.qml"))
        report = pathlib.Path(tmp) / f"{name}.json"
        subprocess.run([qmllint, "--unqualified", "warning", "--json", str(report), "-I", qt_qml, "-I", imports, *files],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
        for entry in json.loads(report.read_text())["files"]:
            text = pathlib.Path(entry["filename"]).read_text()
            for w in entry["warnings"]:
                if w.get("id") != "unqualified":
                    continue
                start = w["charOffset"]
                word = text[start:start + w["length"]]
                if GLOBALS.match(word):
                    continue
                rel = pathlib.Path(entry["filename"]).relative_to(stage)
                failed.append(f"{name}/{rel}:{w['line']}:{w['column']}: '{word}' resolves to nothing ({w['message']})")

for line in sorted(set(failed)):
    print(line)
sys.exit(1 if failed else 0)
