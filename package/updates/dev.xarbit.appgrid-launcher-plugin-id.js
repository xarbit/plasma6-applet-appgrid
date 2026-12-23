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

// A desktop keeps its widgets' places in its own config, one entry per
// screen size: "ItemGeometries-1920x1080=Applet-9:384,288,96,96,0;...". A
// widget whose plugin is gone is a placeholder Plasma never lays out - its
// geometry is 0,0 - so its place is read there (measured with a real
// plasmashell: scripts/qa/upgrade-from-1.9.sh), and its entries are given
// to the widget that takes its place, for every screen size.
function geometryKeys(containment) {
    containment.currentConfigGroup = [];
    const keys = containment.configKeys;
    const found = [];
    for (let i = 0; i < keys.length; ++i) {
        if (String(keys[i]).indexOf("ItemGeometries") === 0) {
            found.push(keys[i]);
        }
    }
    return found;
}
function storedPlace(containment, id) {
    const keys = geometryKeys(containment);
    const pattern = new RegExp("(?:^|;)Applet-" + id + ":(-?\\d+),(-?\\d+),(\\d+),(\\d+)");
    for (let i = 0; i < keys.length; ++i) {
        const match = pattern.exec(String(containment.readConfig(keys[i]) || ""));
        if (match) {
            return { x: Number(match[1]), y: Number(match[2]), width: Number(match[3]), height: Number(match[4]) };
        }
    }
    return null;
}
function movePlaces(containment, fromId, toId) {
    const keys = geometryKeys(containment);
    for (let i = 0; i < keys.length; ++i) {
        const value = String(containment.readConfig(keys[i]) || "");
        const moved = value.split(";").map(function (entry) {
            return entry.indexOf("Applet-" + fromId + ":") === 0 ? "Applet-" + toId + entry.substring(("Applet-" + fromId).length) : entry;
        }).join(";");
        if (moved !== value) {
            containment.writeConfig(keys[i], moved);
        }
    }
}

// The new widget says which old one it took the place of. Plasma deletes a
// removed widget later, from its event loop, and the script may be there
// twice - a package's in /usr/share, the universal package's in
// ~/.local/lib/appgrid/data: both run at the same start, and the second
// still lists the old widgets (measured: scripts/qa/universal.sh made two
// of each).
const REPLACED_KEY = "replacedWidget";
function replaced(containment, old) {
    const ids = containment.widgetIds;
    for (let k = 0; k < ids.length; ++k) {
        const widget = containment.widgetById(ids[k]);
        if (widget && widget.type === NEW_ID) {
            widget.currentConfigGroup = [];
            if (String(widget.readConfig(REPLACED_KEY)) === String(old.id)) {
                return true;
            }
        }
    }
    return false;
}

function migrate(containment, old) {
    if (replaced(containment, old)) {
        return;
    }
    const index = old.index; // in a panel; -1 elsewhere
    const geometry = (index < 0 && storedPlace(containment, old.id)) || old.geometry;
    const shortcut = old.globalShortcut;
    const replacement = containment.addWidget(NEW_ID, geometry.x, geometry.y, geometry.width, geometry.height);
    if (!replacement) {
        return; // the new plugin is not there: leave the old one as it was
    }
    copyConfig(old, replacement, []);
    replacement.currentConfigGroup = [];
    replacement.writeConfig(REPLACED_KEY, old.id);
    if (index < 0) {
        movePlaces(containment, old.id, replacement.id);
    }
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
