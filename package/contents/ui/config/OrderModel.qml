/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The order of a settings list whose rows are moved (ReorderGrip), by key.
    A model of its own, so that a row that moves is the same row after: it
    keeps the drag and the focus.
*/

import QtQml.Models

ListModel {
    function keys() {
        const out = []
        for (let i = 0; i < count; ++i)
            out.push(get(i).key)
        return out
    }
    // Takes @p order over; a row that is in both stays the same row.
    function sync(order) {
        for (let i = count - 1; i >= 0; --i) {
            if (order.indexOf(get(i).key) < 0)
                remove(i)
        }
        order.forEach((key, i) => {
            const at = keys().indexOf(key)
            if (at < 0)
                insert(i, { key: key })
            else if (at !== i)
                move(at, i, 1)
        })
    }
    // @p key a place on (1) or back (-1); false at either end.
    function moveBy(key, step) {
        const from = keys().indexOf(key)
        const to = from + step
        if (from < 0 || to < 0 || to >= count)
            return false
        move(from, to, 1)
        return true
    }
}
