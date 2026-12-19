/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A Plasma shell update script: Plasma runs it once, at the start after it
    is installed (plasmashellrc [Updates] remembers it).

    AppGrid 2.0 gave the centred launcher's widget its own plugin id,
    dev.xarbit.appgrid.launcher: it shared dev.xarbit.appgrid with the app,
    and Plasma's widget explorer shows an icon named like the plugin id
    first - the app's icon, not the widget's sketch. Every widget still under
    the old id (Plasma keeps a placeholder for it) is replaced by the new one
    in the same place: its settings, its global shortcut, its position in the
    panel or on the desktop. Done the way Plasma's own update scripts swap a
    widget (systemloadviewer_systemmonitor.js).
*/

const OLD_ID = "dev.xarbit.appgrid";
const NEW_ID = "dev.xarbit.appgrid.launcher";

// Every key, in every group under @p path, from one widget to the other.
function copyConfig(from, to, path) {
    from.currentConfigGroup = path;
    to.currentConfigGroup = path;
    const keys = from.configKeys;
    const groups = from.configGroups;
    for (let i = 0; i < keys.length; ++i) {
        to.writeConfig(keys[i], from.readConfig(keys[i]));
    }
    for (let i = 0; i < groups.length; ++i) {
        copyConfig(from, to, path.concat([groups[i]]));
    }
}

function migrate(containment, old) {
    const index = old.index; // in a panel; -1 elsewhere
    const geometry = old.geometry;
    const shortcut = old.globalShortcut;
    const replacement = containment.addWidget(NEW_ID, geometry.x, geometry.y, geometry.width, geometry.height);
    if (!replacement) {
        return; // the new plugin is not there: leave the old one as it was
    }
    copyConfig(old, replacement, []);
    old.remove();
    if (shortcut) {
        replacement.globalShortcut = shortcut;
    }
    if (index >= 0) {
        replacement.index = index;
    }
    replacement.currentConfigGroup = [];
    replacement.reloadConfig();
}

const containments = desktops().concat(panels());
for (let c = 0; c < containments.length; ++c) {
    const containment = containments[c];
    // A copy: migrating changes the list (a Qt list, not a JS array).
    const ids = [];
    for (let k = 0; k < containment.widgetIds.length; ++k) {
        ids.push(containment.widgetIds[k]);
    }
    for (let w = 0; w < ids.length; ++w) {
        const widget = containment.widgetById(ids[w]);
        if (widget && widget.type === OLD_ID) {
            migrate(containment, widget);
        }
    }
}
