/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The Plasma shell update script that moves the centred launcher's widgets
    from the plugin id dev.xarbit.appgrid to dev.xarbit.appgrid.launcher
    (package/updates/). It runs against a stand-in of Plasma's scripting API
    - the calls it makes, as plasma-workspace's shell/scripting implements
    them - since the real one only exists inside a running plasmashell: a
    widget keeps its place, its settings and its shortcut; others stay.
*/

#include <QFile>
#include <QJSEngine>
#include <QTest>

namespace
{
// Plasma's scripting objects stand in from tests/updatescript/standin.js:
// a widget's settings are a tree of groups; a panel keeps its widgets'
// order (AppletOrder), which a widget's index reads and moves.
QString readFile(const QString &path)
{
    QFile file(QStringLiteral(APPGRID_SOURCE_DIR "/") + path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QString script()
{
    return readFile(QStringLiteral("package/updates/dev.xarbit.appgrid-launcher-plugin-id.js"));
}
}

class TestUpdateScript : public QObject
{
    Q_OBJECT

    // A stand-in Plasma, set up by @p scene, after the script ran @p runs
    // times (each as Plasma runs it, on its own); @p check then reads the
    // result.
    QString run(const QString &scene, const QString &check, int runs = 1)
    {
        QJSEngine engine;
        engine.installExtensions(QJSEngine::ConsoleExtension);
        QJSValue result = engine.evaluate(readFile(QStringLiteral("tests/updatescript/standin.js")) + scene);
        if (result.isError()) {
            return QStringLiteral("scene: ") + result.toString();
        }
        for (int i = 0; i < runs; ++i) {
            result = engine.evaluate(QStringLiteral("(function() {\n") + script() + QStringLiteral("\n})()"));
            if (result.isError()) {
                return QStringLiteral("script: ") + result.toString();
            }
        }
        return engine.evaluate(check).toString();
    }

private Q_SLOTS:
    void theScriptIsThere()
    {
        QVERIFY(!script().isEmpty());
    }

    // In its place in the panel, with every setting and the shortcut.
    void aPanelWidgetMovesInPlace()
    {
        const QString scene = QStringLiteral(
            "var p = makeContainment(true); thePanels.push(p); makeWidget(p, 1, \"org.kde.plasma.kickoff\"); var old = makeWidget(p, 2, "
            "\"dev.xarbit.appgrid\", { keys: { top: \"t\" }, groups: { General: { keys: { icon: \"start-here\", useCustomButtonImage: \"true\" }, groups: { "
            "Nested: { keys: { deep: \"d\" }, groups: {} } } } } }, null, \"Meta+A\"); makeWidget(p, 3, \"org.kde.plasma.digitalclock\");");
        QCOMPARE(run(scene, QStringLiteral("p.order.map(function(id) { return p.byId[id].type; }).join(',')")),
                 QStringLiteral("org.kde.plasma.kickoff,dev.xarbit.appgrid.launcher,org.kde.plasma.digitalclock"));
        const QString moved = QStringLiteral("p.byId[p.order[1]]");
        QCOMPARE(run(scene, moved + QStringLiteral(".config.groups.General.keys.icon")), QStringLiteral("start-here"));
        QCOMPARE(run(scene, moved + QStringLiteral(".config.groups.General.keys.useCustomButtonImage")), QStringLiteral("true"));
        QCOMPARE(run(scene, moved + QStringLiteral(".config.groups.General.groups.Nested.keys.deep")), QStringLiteral("d"));
        QCOMPARE(run(scene, moved + QStringLiteral(".config.keys.top")), QStringLiteral("t"));
        QCOMPARE(run(scene, moved + QStringLiteral(".globalShortcut")), QStringLiteral("Meta+A"));
        QCOMPARE(run(scene, moved + QStringLiteral(".reloaded")), QStringLiteral("true"));
        QCOMPARE(run(scene, QStringLiteral("p.byId[2] === undefined")), QStringLiteral("true"));
    }

    // On the desktop: where it was, its size.
    void aDesktopWidgetKeepsItsGeometry()
    {
        const QString scene = QStringLiteral(
            "var d = makeContainment(false); theDesktops.push(d); makeWidget(d, 7, \"dev.xarbit.appgrid\", null, { x: 40, y: 50, width: 60, height: 70 });");
        QCOMPARE(run(scene, QStringLiteral("JSON.stringify(d.byId[d.order[0]].geometry) + d.byId[d.order[0]].type")),
                 QStringLiteral("{\"x\":40,\"y\":50,\"width\":60,\"height\":70}dev.xarbit.appgrid.launcher"));
    }

    // A real desktop: the old widget is a placeholder Plasma never laid out,
    // at 0,0 - its place is in the desktop's ItemGeometries, one per screen
    // size, and the new widget takes it there and in every size's entry
    // (measured: scripts/qa/upgrade-from-1.9.sh put it in the corner).
    void aDesktopPlaceholderKeepsItsStoredPlace()
    {
        const QString scene = QStringLiteral(
            "var d = makeContainment(false); theDesktops.push(d);"
            "d.config.keys['ItemGeometries-1920x1080'] = 'Applet-3:10,20,30,30,0;Applet-7:384,288,96,96,0;';"
            "d.config.keys['ItemGeometries-1280x720'] = 'Applet-7:200,150,96,96,0;';"
            "d.config.keys['wallpaperplugin'] = 'org.kde.image';"
            "makeWidget(d, 7, \"dev.xarbit.appgrid\", null, { x: 0, y: 0, width: 0, height: 0 });");
        const QString moved =
            run(scene,
                QStringLiteral("var n = d.byId[d.order[0]]; JSON.stringify(n.geometry) + '|' + d.config.keys['ItemGeometries-1920x1080'] + '|' "
                               "+ d.config.keys['ItemGeometries-1280x720'] + '|' + n.id"));
        const QStringList parts = moved.split(QLatin1Char('|'));
        QCOMPARE(parts.size(), 4);
        const QString id = parts.at(3);
        QCOMPARE(parts.at(0), QStringLiteral("{\"x\":384,\"y\":288,\"width\":96,\"height\":96}"));
        QCOMPARE(parts.at(1), QStringLiteral("Applet-3:10,20,30,30,0;Applet-%1:384,288,96,96,0;").arg(id));
        QCOMPARE(parts.at(2), QStringLiteral("Applet-%1:200,150,96,96,0;").arg(id));
    }

    // Two in one panel, each in its own place; the popup and the rest stay.
    void everyOldWidgetMovesTheOthersStay()
    {
        const QString scene = QStringLiteral(
            "var p = makeContainment(true); thePanels.push(p); makeWidget(p, 1, \"dev.xarbit.appgrid\", { keys: {}, groups: { General: { keys: { label: "
            "\"one\" }, groups: {} } } }); makeWidget(p, 2, \"dev.xarbit.appgrid.panel\"); makeWidget(p, 3, \"dev.xarbit.appgrid\", { keys: {}, groups: { "
            "General: { keys: { label: \"two\" }, groups: {} } } });");
        QCOMPARE(run(scene,
                     QStringLiteral("p.order.map(function(id) { var w = p.byId[id]; "
                                    "return w.type + (w.config.groups.General ? ':' + w.config.groups.General.keys.label : ''); }).join(',')")),
                 QStringLiteral("dev.xarbit.appgrid.launcher:one,dev.xarbit.appgrid.panel,dev.xarbit.appgrid.launcher:two"));
    }

    // Plasma runs it once; were it run again, nothing changes.
    void aSecondRunChangesNothing()
    {
        const QString scene = QStringLiteral(
            "var p = makeContainment(true); thePanels.push(p); makeWidget(p, 1, \"dev.xarbit.appgrid\"); makeWidget(p, 2, \"org.kde.plasma.digitalclock\");");
        QCOMPARE(run(scene, QStringLiteral("p.order.length + ':' + p.byId[p.order[0]].type"), 2), QStringLiteral("2:dev.xarbit.appgrid.launcher"));
    }

    // Two copies of the script - a package's in /usr/share, the universal
    // one's in ~/.local - run at the same start, before Plasma deleted the
    // old widgets: one new widget each, not two (measured:
    // scripts/qa/universal.sh, from 1.9.8, made six of three).
    void twoCopiesAtOneStartMakeOneWidget()
    {
        const QString scene = QStringLiteral(
            "var p = makeContainment(true); p.later = true; thePanels.push(p); makeWidget(p, 1, \"dev.xarbit.appgrid\");"
            "var d = makeContainment(false); d.later = true; theDesktops.push(d);"
            "d.config.keys['ItemGeometries-1920x1080'] = 'Applet-7:384,288,96,96,0;';"
            "makeWidget(d, 7, \"dev.xarbit.appgrid\", null, { x: 0, y: 0, width: 0, height: 0 });");
        const QString launchers = QStringLiteral(
            "[p, d].map(function(c) { return c.order.filter(function(id) { return c.byId[id].type === 'dev.xarbit.appgrid.launcher'; }).length; }).join(',')");
        QCOMPARE(run(scene, launchers, 2), QStringLiteral("1,1"));
        QCOMPARE(run(scene, QStringLiteral("d.config.keys['ItemGeometries-1920x1080'].split('Applet-').length"), 2), QStringLiteral("2"));
    }

    // Without the new plugin installed, the old widget is left as it was.
    void withoutTheNewPluginNothingIsRemoved()
    {
        const QString scene = QStringLiteral(
            "delete known[\"dev.xarbit.appgrid.launcher\"]; var p = makeContainment(true); thePanels.push(p); makeWidget(p, 1, \"dev.xarbit.appgrid\");");
        QCOMPARE(run(scene, QStringLiteral("p.order.length + ':' + p.byId[1].type")), QStringLiteral("1:dev.xarbit.appgrid"));
    }
};

QTEST_GUILESS_MAIN(TestUpdateScript)
#include "test_updatescript.moc"
