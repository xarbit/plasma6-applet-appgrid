/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Scale policy for the text and spacing of size-aware content. The Size
    preset (Small=0, Medium=1, Large=2) maps to a multiplier applied on top
    of each consumer's own intrinsic factor (e.g. the category bar's 1.1).
    Large is anchored at 1.0 so existing-user appearance is preserved;
    smaller presets scale the text and spacing down. A future XL preset is
    one row in the table below, not a slope change.

    The icons do not follow this curve: they take Kirigami's icon sizes for
    the preset (GridMetrics.iconSize). Pinned independently of the preset
    (#167), the text holds at 1.0, so the preset moves only the app icons.
*/

.pragma library

// Multiplier per Size preset; array index is the cfg.iconSize enum value.
const TEXT_SCALE = [0.80, 0.90, 1.00]   // Small, Medium, Large

// The text and spacing scale for @p preset, clamped into the table's range
// so an out-of-range value lands on the nearest defined preset rather than
// NaN; 1.0 when text size is pinned independently of the preset (#167).
function textScale(preset, independentText) {
    if (independentText)
        return 1.0
    const i = Math.max(0, Math.min(TEXT_SCALE.length - 1, Math.round(preset)))
    return TEXT_SCALE[i]
}
