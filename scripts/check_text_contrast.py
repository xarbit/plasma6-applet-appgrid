#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""No text in the launcher is dimmed below the contrast floor.

A label's opacity under 0.7 drops secondary text below WCAG AA on the
Breeze themes (review 2026-12-14, Z5-DS; four were left, second round
F15-DS). Dimmed text takes Const.SECONDARY_TEXT_OPACITY. An icon or a
separator may be dimmer: only text elements are checked. A line may opt
out with a "contrast-ok:" comment saying why.

Usage: check_text_contrast.py <source dir>
"""

import pathlib
import re
import sys

TEXT_TYPES = re.compile(r"^\s*(?:[A-Za-z]+\.)?(Label|WrappingLabel|Text|Heading)\s*\{")
ANY_TYPE = re.compile(r"^\s*(?:[A-Za-z]+\.)?[A-Z][A-Za-z]*\s*\{")
OPACITY = re.compile(r"^\s*opacity:\s*(0?\.\d+)\b")


def main(root):
    failures = []
    for path in sorted(pathlib.Path(root, "package", "contents", "ui").rglob("*.qml")):
        stack = []  # per open brace: whether it belongs to a text element
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            code = line.split("//", 1)[0]
            match = OPACITY.match(code)
            if match and stack and stack[-1] and float(match.group(1)) < 0.7 and "contrast-ok:" not in line:
                failures.append(f"{path.relative_to(root)}:{number}: text at opacity {match.group(1)}, under 0.7")
            parent = stack[-1] if stack else False
            for index in range(code.count("{")):
                stack.append(bool(TEXT_TYPES.match(code)) if index == 0 and ANY_TYPE.match(code) else parent)
            for _ in range(code.count("}")):
                if stack:
                    stack.pop()
    for failure in failures:
        print(failure)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
