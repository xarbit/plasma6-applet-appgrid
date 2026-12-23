/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A stand-in for Plasma's shell scripting API (plasma-workspace
    shell/scripting), as far as the launcher's update script uses it; see
    test_updatescript.cpp.
*/
var nextId = 100;
var known = { "dev.xarbit.appgrid.launcher": true, "org.kde.plasma.kickoff": true,
              "org.kde.plasma.digitalclock": true, "dev.xarbit.appgrid.panel": true };
function node(tree, path, create) {
    var n = tree;
    for (var i = 0; i < path.length; ++i) {
        if (!n.groups[path[i]]) {
            if (!create) return null;
            n.groups[path[i]] = { keys: {}, groups: {} };
        }
        n = n.groups[path[i]];
    }
    return n;
}
function makeWidget(cont, id, type, config, geometry, shortcut) {
    var w = { id: id, type: type, config: config || { keys: {}, groups: {} },
              geometry: geometry || { x: 0, y: 0, width: 32, height: 32 },
              globalShortcut: shortcut || "", reloaded: false, path: [] };
    Object.defineProperty(w, "currentConfigGroup", { get: function() { return w.path; },
                                                      set: function(p) { w.path = p; } });
    Object.defineProperty(w, "configKeys", { get: function() {
        var n = node(w.config, w.path, false); return n ? Object.keys(n.keys) : []; } });
    Object.defineProperty(w, "configGroups", { get: function() {
        var n = node(w.config, w.path, false); return n ? Object.keys(n.groups) : []; } });
    Object.defineProperty(w, "index", {
        get: function() { return cont.isPanel ? cont.order.indexOf(w.id) : -1; },
        set: function(i) { if (!cont.isPanel) return;
                           cont.order.splice(cont.order.indexOf(w.id), 1); cont.order.splice(i, 0, w.id); } });
    w.readConfig = function(key) { return node(w.config, w.path, false).keys[key]; };
    w.writeConfig = function(key, value) { node(w.config, w.path, true).keys[key] = value; };
    w.reloadConfig = function() { w.reloaded = true; };
    // Plasma deletes a removed widget later, from its event loop: a second
    // script run at the same start (the script in two data folders) still
    // lists it - with cont.later, so does the stand-in.
    w.remove = function() { if (cont.later) { w.removed = true; return; } delete cont.byId[w.id]; var i = cont.order.indexOf(w.id); if (i >= 0) cont.order.splice(i, 1); };
    cont.byId[id] = w;
    cont.order.push(id);
    return w;
}
function makeContainment(isPanel) {
    var c = { isPanel: isPanel, byId: {}, order: [], config: { keys: {}, groups: {} }, path: [] };
    Object.defineProperty(c, "currentConfigGroup", { get: function() { return c.path; },
                                                      set: function(p) { c.path = p; } });
    Object.defineProperty(c, "configKeys", { get: function() {
        var n = node(c.config, c.path, false); return n ? Object.keys(n.keys) : []; } });
    c.readConfig = function(key) { var n = node(c.config, c.path, false); return n ? n.keys[key] : undefined; };
    c.writeConfig = function(key, value) { node(c.config, c.path, true).keys[key] = value; };
    Object.defineProperty(c, "widgetIds", { get: function() { return c.order.slice(); } });
    c.widgetById = function(id) { return c.byId[id]; };
    c.addWidget = function(type, x, y, w, h) {
        if (!known[type]) return undefined;
        return makeWidget(c, nextId++, type, null, { x: x, y: y, width: w, height: h });
    };
    return c;
}
var thePanels = [];
var theDesktops = [];
function panels() { return thePanels; }
function desktops() { return theDesktops; }
