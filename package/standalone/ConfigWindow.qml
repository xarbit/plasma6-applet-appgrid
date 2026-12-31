/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppGrid's own settings window (not the Plasma applet config), in a
    process of its own (appgrid --configure, SettingsProcess).
    Loaded by main.cpp in its OWN QQmlApplicationEngine (without the launcher's
    "_kirigamiTheme=Plasma"), so it is themed like a normal KDE app / KRunner's
    config — the system colour scheme — not the Plasma desktop theme.

    It hosts the EXACT SAME page bodies as the Plasma applet's settings dialog:
    the shared, Plasmoid-free Config*Content components under contents/ui/config/.
    A vertical category sidebar (System Settings style) switches a StackLayout of
    those bodies; a footer button row (Defaults / Reset / Cancel / Apply / OK)
    buffers the edits against the shared AppGridConfig.

    Buffering — standard KCM behaviour: edits do NOT touch the launcher until the
    user hits Apply/OK, and Apply/Reset stay disabled until something changed.
    The pages edit a SEPARATE AppGridConfig instance (appGridConfigBuffer, from
    SettingsProcess); the launcher reads appgridrc, which the live
    appGridConfig saves. So:
      * open / Reset  -> copy live -> buffer (_syncFromLive), the pages now mirror
        what is saved;
      * the user edits the buffer freely, nothing reaches the launcher;
      * Apply / OK     -> copy buffer -> live + live.save() (_apply); only now does
        the launcher re-sync (Connections in Main.qml) and the file persist;
      * Defaults       -> write each buffer property from its defaultXValue (a
        generated CONSTANT Q_PROPERTY) — staged in the buffer, not applied;
      * Cancel         -> just close; the next open re-syncs from live, discarding
        the staged edits.
    `dirty` compares buffer vs live per key (JSON.stringify handles the list keys
    hiddenApps/headerActions); the binding reads both sides so it re-evaluates on
    any change. After a bulk copy we bump `revision`; the Content bindings read
    through it so combo/spin internal state stays honest after a multi-key change.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import QtQuick.Window

import org.kde.kirigami as Kirigami

import "config"
import "js/configbuffer.js" as ConfigBuffer
import "js/constants.js" as Const
import "js/features.js" as FeatureRules
import "js/sysinfoformat.js" as SysInfoFormat

Kirigami.ApplicationWindow {
    id: win

    // A settings page, built the first time it is shown and kept: opening
    // the settings builds the page shown, not all eight - the Hidden Apps
    // page lists every app with its icon (owner 2026-12-20: the settings
    // made the memory shoot up).
    component LazyPage: Loader {
        active: StackLayout.isCurrentItem || item !== null
    }
    // The Hidden Apps page, once it was opened (null before): nothing to
    // commit or restore on a page never shown.
    // (The loader's item is a QObject to qmllint: read through an untyped
    // one.)
    readonly property var _hiddenAppsItem: hiddenAppsLoader.item
    readonly property var hiddenApps: _hiddenAppsItem ? _hiddenAppsItem.page : null

    // Injected from C++ as this root's initial properties (main.cpp,
    // setInitialProperties). Declared `required` so a missing or renamed
    // injection fails loudly at QML load rather than silently resolving to
    // undefined (#6).
    //   appGridConfig       — the live AppGridConfig (read on open, written on Apply)
    //   appGridConfigBuffer — the staging AppGridConfig the pages edit
    //   appGridController   — exposes systemActions / isUniversalBuild / appsModel
    required property var appGridConfig
    required property var appGridConfigBuffer
    required property var appGridController
    //   aboutData           — KAboutData for the About page
    required property var aboutData
    //   editableKeys        — the settings buffered for Apply/Cancel (below)

    // KWin adds the app's name: "Settings — AppGrid", as KDE apps' are.
    title: i18ndc("dev.xarbit.appgrid", "@title:window", "Settings")
    // Wide enough for the previews and the lists beside the sidebar at
    // first; the size it was closed at comes back (SettingsWindow).
    width: Kirigami.Units.gridUnit * 54
    height: Kirigami.Units.gridUnit * 38
    minimumWidth: Kirigami.Units.gridUnit * 36
    minimumHeight: Kirigami.Units.gridUnit * 26
    visible: false

    // Bumped to force the Content bindings (which read through it) to re-read
    // appGridConfig after a bulk restore / load-defaults.
    property int revision: 0
    // The Favorites & Recent page has something to show (js/features.js):
    // without, its entry goes (review 2026-12-20, UX S1).
    readonly property bool favoritesPageShown: {
        void win.revision
        const c = win.appGridConfigBuffer
        return !c || FeatureRules.favoritesPage({ enableAllApps: c.enableAllApps, favorites: c.enableFavorites,
                                                   usageHistory: c.enableUsageHistory,
                                                   sections: c.categoryView === Const.CategoryView.Titles })
    }

    // Keys we buffer for Reset/Cancel: every setting of the schema but the
    // panel button's, read from the generated config. (Hidden apps are not
    // config — they live in the shared LaunchStateStore and the Hidden Apps
    // page edits it live, like the grid's right-click "Hide".)
    required property var editableKeys
    readonly property var _editableKeys: editableKeys

    // The live config as this window last saw it (captured on every sync/apply).
    // _apply writes back only the keys the user actually changed against this
    // baseline, so a concurrent launcher live-write is not clobbered (#4). The
    // value math lives in configbuffer.js (unit-tested in tst_ConfigBuffer.qml).
    property var _liveBaseline: ({})

    // -- The target widget's settings ---------------------------------------
    // Its panel button (icon, text label, #191) and activation shortcut: edited
    // here only when a widget opened the window; the values round-trip to it
    // over D-Bus (the controller's plasmoidClient). Buffered like the rest so
    // Apply/Cancel work.
    // A widget's button and shortcut keys, from C++ (AppGridFiles::widgetKeys)
    // like editableKeys: one list for both sides.
    required property var widgetKeys
    // Each setting's range, from C++ (SharedSettings::ranges): the settings'
    // definition is the one place for it (review 2026-12-15, F19-SO).
    required property var configRanges
    readonly property var _widgetKeys: widgetKeys
    // A widget opened the settings and has answered with its own: only
    // then are its fields shown and sent (review 2026-12-15, D2-OP).
    readonly property bool hasTargetWidget: {
        void win.revision
        const client = win.appGridController.plasmoidClient
        return client.hasTargetWidget() && client.widgetSettingsKnown
    }
    // Opened from a Panel widget: its popup ignores the launcher window's
    // screen, vertical position and compact mode, so those are
    // not offered. Decided by who opened the window, not by what is in use:
    // with a Panel widget and the launcher window (its global shortcut) both
    // in use, those settings are reached through the launcher's own Settings
    // action (owner's decision, 2026-12-14).
    readonly property bool openedFromPanel: win.appGridController.plasmoidClient.targetWidgetIsPanel
    property var _widgetBaseline: ({})
    QtObject {
        id: widgetBuffer
        property string icon
        property string customButtonImage
        property bool useCustomButtonImage
        property string menuLabel
        // The widget's activation shortcut, portable text ("Meta+Alt+A").
        property string globalShortcut
    }
    function _fillWidgetBuffer() {
        var live = win.appGridController.plasmoidClient.widgetSettings()
        for (let i = 0; i < _widgetKeys.length; ++i) {
            const k = _widgetKeys[i]
            if (live[k] !== undefined)
                widgetBuffer[k] = live[k]
        }
        win._widgetBaseline = ConfigBuffer.snapshot(widgetBuffer, _widgetKeys)
    }
    function _syncWidgetFromPlasmoid() {
        if (!win.appGridController.plasmoidClient.hasTargetWidget())
            return
        // Async: request a refresh (filled in on widgetSettingsChanged) and
        // seed from the last known value now. Never blocks the UI.
        win.appGridController.plasmoidClient.requestWidgetSettings()
        _fillWidgetBuffer()
    }
    function _applyWidgetToPlasmoid() {
        const values = ConfigBuffer.widgetUpdate(widgetBuffer, win._widgetBaseline, _widgetKeys, win.hasTargetWidget)
        if (values)
            win.appGridController.plasmoidClient.setWidgetSettings(values)
    }

    // True when the buffer differs, in any editable key, from what it was
    // filled with - what Apply would write (_apply). Not from the live
    // config: the launcher changes that meanwhile (a moved group renames
    // the start category), and an untouched page then asked to save
    // (review 2026-12-22, D1).
    readonly property bool dirty: {
        void win.revision   // re-check after a bulk copy
        return (!!win.hiddenApps && win.hiddenApps.unhiddenHere.length > 0)
            || ConfigBuffer.isDirty(win.appGridConfigBuffer, win._liveBaseline, _editableKeys)
            || (hasTargetWidget && ConfigBuffer.isDirty(widgetBuffer, win._widgetBaseline, _widgetKeys))
    }

    // True when the buffer already holds every key's default (Defaults disables).
    readonly property bool atDefaults: {
        void win.revision
        return ConfigBuffer.atDefaults(win.appGridConfigBuffer, _editableKeys, _emptyDefaults)
    }

    // Escape closes, as in every KDE settings dialog (review 2026-12-14,
    // D7-GLM). An open popup or the shortcut recorder takes Escape first.
    Shortcut {
        sequences: [StandardKey.Cancel]
        onActivated: win.close()
    }
    // Escape or the window's own button with something not applied: asked,
    // not thrown away by a stray key (owner, 2026-12-21). The Cancel button
    // says it already.
    property bool _discarding: false
    function _closeAnyway() {
        _discarding = true
        close()
    }
    onClosing: close => {
        if (!dirty || _discarding)
            return
        close.accepted = false
        unsavedDialog.open()
    }
    Kirigami.PromptDialog {
        id: unsavedDialog
        objectName: "unsavedDialog"
        title: i18ndc("dev.xarbit.appgrid", "@title:window", "Unsaved Changes")
        subtitle: i18nd("dev.xarbit.appgrid", "Some settings were changed but not applied.")
        dialogType: Kirigami.PromptDialog.Warning
        standardButtons: Kirigami.Dialog.Apply | Kirigami.Dialog.Discard | Kirigami.Dialog.Cancel
        onApplied: {
            win._apply()
            win._closeAnyway()
        }
        onDiscarded: win._closeAnyway()
    }

    // Copy live -> buffer: the pages start from what is actually saved.
    // Called on open and on Reset (discard staged edits).
    function _syncFromLive() {
        win._liveBaseline = ConfigBuffer.syncFromLive(win.appGridConfigBuffer, win.appGridConfig, _editableKeys)
        _syncWidgetFromPlasmoid()
        win.revision++
    }

    // Keys whose default the generated mirror cannot give: an empty text
    // default has no public defaultXValue Q_PROPERTY (only a private _helper);
    // configbuffer.js takes "" for any such text key, so only what is not
    // plain text needs a row here. Values mirror config/main.xml.
    readonly property var _emptyDefaults: ({
        "terminalShell": "",
        // An item of its own (AppGridConfigBase), not from main.xml.
        "customHeaderActions": []
    })

    // Stage each property's default value in the buffer (Defaults). Not applied
    // to the launcher / persisted until Apply / OK, matching System Settings.
    function _loadDefaults() {
        ConfigBuffer.loadDefaults(win.appGridConfigBuffer, _editableKeys, _emptyDefaults)
        win.revision++
    }

    // Commit the buffer to the live config and persist. Only now does the
    // launcher see the change (its Connections re-sync) and the file save.
    //
    // Write back only the keys the user actually changed in this session
    // (buffer differs from the baseline captured at the last sync). A key the
    // user left untouched is NOT re-written, so a concurrent launcher live-write
    // — e.g. right-click "Hide Application" mutating hiddenApps while this window
    // is open — is preserved instead of clobbered by the stale buffer value (#4).
    // Then re-sync from the now-authoritative live config so the pages and
    // `dirty` reflect both the applied edits and any concurrent change.
    function _apply() {
        ConfigBuffer.applyChanged(win.appGridConfigBuffer, win.appGridConfig, win._liveBaseline, _editableKeys)
        win.appGridConfig.save()
        _applyWidgetToPlasmoid()
        if (win.hiddenApps)
            win.hiddenApps.commitUnhidden()
        _syncFromLive()   // re-baseline + refresh `dirty` (now false)
    }

    Component.onCompleted: _syncFromLive()
    // Re-sync when the window is shown again (another widget's Configure):
    // the launcher may have changed the settings in between (e.g. right-click
    // "Hide Application"), which the live config follows.
    // Closed without OK (Cancel, the title bar): hide again what the Hidden
    // Apps page unhid.
    onVisibleChanged: {
        if (visible)
            _syncFromLive()
        else if (win.hiddenApps)
            win.hiddenApps.restoreUnhidden()
    }

    // Back to the front: its widget may have gone meanwhile - removed, or
    // swapped for the other variant by Alternatives - and the one that took
    // its place is the one to edit (#200).
    onActiveChanged: if (active) win.appGridController.plasmoidClient.followGoneTarget()

    // The target widget switched (Configure opened from another widget while
    // this window was already up) — re-read its settings.
    Connections {
        target: win.appGridController.plasmoidClient
        function onTargetWidgetChanged() { win._syncFromLive() }
        function onWidgetSettingsChanged() {
            win._fillWidgetBuffer()
            win.revision++
        }
    }

    pageStack.initialPage: Kirigami.Page {
        padding: 0
        // No page title/breadcrumb here — the sidebar already names the section,
        // so suppress the otherwise-empty global header band (#191).
        globalToolBarStyle: Kirigami.ApplicationHeaderStyle.None

        footer: QQC2.ToolBar {
            // System Settings / KRunner-style action row.
            // Button order mirrors System Settings / Plasma's own config dialog:
            // Reset, Defaults on the left; OK, Apply, Cancel on the right.
            RowLayout {
                anchors.fill: parent
                spacing: Kirigami.Units.smallSpacing

                QQC2.Button {
                    text: i18ndc("dev.xarbit.appgrid", "@action:button discard unsaved changes", "Reset")
                    icon.name: "edit-undo"
                    enabled: win.dirty
                    onClicked: {
                        if (win.hiddenApps)
                            win.hiddenApps.restoreUnhidden()
                        win._syncFromLive()
                    }
                }
                QQC2.Button {
                    text: i18ndc("dev.xarbit.appgrid", "@action:button reset all settings to their defaults", "Defaults")
                    icon.name: "edit-reset"
                    enabled: !win.atDefaults
                    onClicked: win._loadDefaults()
                }
                Item { Layout.fillWidth: true }
                QQC2.Button {
                    text: i18ndc("dev.xarbit.appgrid", "@action:button apply and close", "OK")
                    objectName: "okButton"
                    icon.name: "dialog-ok"
                    onClicked: { if (win.dirty) win._apply(); win.close() }
                }
                QQC2.Button {
                    text: i18ndc("dev.xarbit.appgrid", "@action:button apply settings", "Apply")
                    icon.name: "dialog-ok-apply"
                    enabled: win.dirty
                    onClicked: win._apply()
                }
                QQC2.Button {
                    text: i18ndc("dev.xarbit.appgrid", "@action:button", "Cancel")
                    icon.name: "dialog-cancel"
                    objectName: "cancelButton"
                    onClicked: win._closeAnyway()
                }
            }
        }

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // -- Category sidebar --------------------------------------------
            QQC2.Pane {
                Layout.fillHeight: true
                // As wide as the longest word of a name: none is broken.
                Layout.preferredWidth: Math.min(Kirigami.Units.gridUnit * 12, Math.max(Kirigami.Units.gridUnit * 7,
                    ...sidebar.model.map(entry => entry.label).join(" ").split(" ").map(word => nameMetrics.advanceWidth(word) + Kirigami.Units.gridUnit * 2)))
                FontMetrics { id: nameMetrics }
                padding: 0
                Kirigami.Theme.colorSet: Kirigami.Theme.View
                Kirigami.Theme.inherit: false

                ListView {
                    id: sidebar
                    objectName: "sidebar"
                    anchors.fill: parent
                    anchors.topMargin: Kirigami.Units.smallSpacing
                    currentIndex: 0
                    keyNavigationEnabled: true
                    function shownAt(i) {
                        return !model[i] || model[i].page !== "favorites" || win.favoritesPageShown
                    }
                    // Up/Down step over an entry not shown; a page that goes
                    // while open leaves for General.
                    property int _last: 0
                    onCurrentIndexChanged: {
                        if (!shownAt(currentIndex))
                            currentIndex = Math.max(0, Math.min(count - 1, currentIndex + (currentIndex > _last ? 1 : -1)))
                        _last = currentIndex
                    }
                    Connections {
                        target: win
                        function onFavoritesPageShownChanged() {
                            if (!sidebar.shownAt(sidebar.currentIndex))
                                sidebar.currentIndex = 0
                        }
                    }
                    // Reachable by Tab, Up/Down picks the section (review
                    // 2026-12-14, Z3-DS).
                    activeFocusOnTab: true
                    Accessible.role: Accessible.List
                    Accessible.name: i18nd("dev.xarbit.appgrid", "Settings sections")
                    // A JS array, not a ListModel: a ListElement cannot hold
                    // i18n calls, and a name looked up at runtime never reaches
                    // the translation template (review 2026-12-13, D4-DS).
                    model: [
                        // One style of icon: the monochrome action icons.
                        { label: i18ndc("dev.xarbit.appgrid", "@title:group", "General"), iconName: "preferences-system-symbolic" },
                        { label: i18ndc("dev.xarbit.appgrid", "@title:group", "Appearance"), iconName: "draw-brush" },
                        { label: i18ndc("dev.xarbit.appgrid", "@title:group", "Actions"), iconName: "system-shutdown-symbolic" },
                        { label: i18ndc("dev.xarbit.appgrid", "@title:group", "Favorites & Recent"), iconName: "bookmarks", page: "favorites" },
                        { label: i18ndc("dev.xarbit.appgrid", "@title:group", "Search"), iconName: "system-search" },
                        { label: i18ndc("dev.xarbit.appgrid", "@title:group", "Hidden Apps"), iconName: "view-hidden" },
                        { label: i18ndc("dev.xarbit.appgrid", "@title:group", "About"), iconName: "help-about-symbolic" }
                    ]
                    // Mirrors Plasma's plasmoid-config sidebar (ConfigCategoryDelegate):
                    // a medium icon over a centered, wrapping label, the style's own
                    // ItemDelegate highlight (no custom background) on the current row.
                    delegate: QQC2.ItemDelegate {
                        id: catDelegate
                        required property int index
                        required property var modelData
                        width: ListView.view.width
                        // A page with nothing to show has no entry.
                        visible: sidebar.shownAt(catDelegate.index)
                        height: visible ? implicitHeight : 0
                        hoverEnabled: true
                        highlighted: ListView.isCurrentItem
                        // The list holds the focus, not each row.
                        focusPolicy: Qt.NoFocus
                        Accessible.name: catDelegate.modelData.label
                        onClicked: sidebar.currentIndex = catDelegate.index

                        contentItem: ColumnLayout {
                            spacing: Kirigami.Units.smallSpacing
                            Kirigami.Icon {
                                Layout.alignment: Qt.AlignHCenter
                                implicitWidth: Kirigami.Units.iconSizes.medium
                                implicitHeight: Kirigami.Units.iconSizes.medium
                                source: catDelegate.modelData.iconName
                                selected: Window.active && (catDelegate.highlighted || catDelegate.pressed)
                            }
                            QQC2.Label {
                                Layout.fillWidth: true
                                Layout.leftMargin: Kirigami.Units.smallSpacing
                                Layout.rightMargin: Kirigami.Units.smallSpacing
                                objectName: "entryName"
                                text: catDelegate.modelData.label
                                textFormat: Text.PlainText
                                wrapMode: Text.WordWrap
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignHCenter
                                color: Window.active && (catDelegate.highlighted || catDelegate.pressed)
                                    ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                            }
                        }
                    }
                }
            }
            Kirigami.Separator { Layout.fillHeight: true }

            // -- Content -----------------------------------------------------
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Section title + underline. System Settings renders the category
                // name as a heading above each plasmoid config page; reproduce it
                // so the standalone window and the plasmoid dialog align (#191).
                Kirigami.Heading {
                    Layout.fillWidth: true
                    Layout.margins: Kirigami.Units.largeSpacing
                    Layout.bottomMargin: Kirigami.Units.smallSpacing
                    level: 1
                    text: sidebar.currentIndex >= 0
                        ? sidebar.model[sidebar.currentIndex].label
                        : ""
                    textFormat: Text.PlainText
                }
                Kirigami.Separator { Layout.fillWidth: true }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: sidebar.currentIndex

                    // ---- General ----
                    LazyPage {
                        sourceComponent: Component {
                            QQC2.ScrollView {
                                // The page's width is the stack's; its own
                                // wish follows from what it is given, through
                                // the scroll bar (Breeze's takes room): a
                                // fixed one, no binding loop (review 2026-12-22).
                                implicitWidth: Kirigami.Units.gridUnit * 20
                                contentWidth: availableWidth
                                ColumnLayout {
                                    width: parent.width
                                    ConfigGeneralContent {
                                        Layout.fillWidth: true
                                        Layout.margins: Kirigami.Units.largeSpacing
                                        configuration: win.appGridConfigBuffer
                                        ranges: win.configRanges
                                        // The target widget's button and shortcut: shown and
                                        // edited only when a widget opened the settings,
                                        // round-tripping over D-Bus via widgetBuffer.
                                        showWidgetSettings: win.hasTargetWidget
                                        widgetConfiguration: widgetBuffer
                                        shortcutText: sequence => win.appGridController.plasmoidClient.shortcutText(sequence)
                                        // The widget's own: the label is off on a vertical
                                        // panel (review 2026-12-14, F18-DS).
                                        formFactor: win.appGridController.plasmoidClient.targetWidgetFormFactor
                                        categoryList: () => win.appGridController.categoryList()
                                        isUniversalBuild: win.appGridController.isUniversalBuild
                                        defaultIcon: "dev.xarbit.appgrid"
                                        launcherWindowSettings: !win.openedFromPanel
                                        availableShells: win.appGridController.systemActions.availableShells()
                                        menuTree: win.appGridController ? win.appGridController.menuTreeModel : null
                                        // Bound once it is built: given at its creation, read by a binding
                                        // its layout evaluated early, it changed under that binding - a
                                        // binding loop (review 2026-12-22).
                                        Component.onCompleted: revision = Qt.binding(() => win.revision)
                                    }
                                }
                            }
                        }
                    }

                    // ---- Appearance ----
                    // It scrolls itself, its preview held at the top.
                    LazyPage {
                        sourceComponent: Component {
                            ConfigAppearanceContent {
                                configuration: win.appGridConfigBuffer
                                ranges: win.configRanges
                                // Bound once it is built: given at its creation, read by a binding
                                // its layout evaluated early, it changed under that binding - a
                                // binding loop (review 2026-12-22).
                                Component.onCompleted: revision = Qt.binding(() => win.revision)
                                gridSizeSettings: !win.openedFromPanel
                                categoryList: () => win.appGridController.categoryList()
                            }
                        }
                    }

                    // ---- Actions ----
                    // It scrolls itself, its preview held at the top.
                    LazyPage {
                        sourceComponent: Component {
                            ConfigActionsContent {
                                configuration: win.appGridConfigBuffer
                                isUniversalBuild: win.appGridController.isUniversalBuild
                                ranges: win.configRanges
                                popup: win.openedFromPanel
                                // Bound once it is built: given at its creation, read by a binding
                                // its layout evaluated early, it changed under that binding - a
                                // binding loop (review 2026-12-22).
                                Component.onCompleted: revision = Qt.binding(() => win.revision)
                            }
                        }
                    }

                    // ---- Favorites & Recent ----
                    // It scrolls itself, its preview held at the top.
                    LazyPage {
                        sourceComponent: Component {
                            ConfigFavoritesContent {
                                configuration: win.appGridConfigBuffer
                                ranges: win.configRanges
                                // Bound once it is built: given at its creation, read by a binding
                                // its layout evaluated early, it changed under that binding - a
                                // binding loop (review 2026-12-22).
                                Component.onCompleted: revision = Qt.binding(() => win.revision)
                                popup: win.openedFromPanel
                            }
                        }
                    }

                    // ---- Search ----
                    // It scrolls itself, its preview held at the top.
                    LazyPage {
                        sourceComponent: Component {
                            ConfigSearchContent {
                                configuration: win.appGridConfigBuffer
                                // Bound once it is built: given at its creation, read by a binding
                                // its layout evaluated early, it changed under that binding - a
                                // binding loop (review 2026-12-22).
                                Component.onCompleted: revision = Qt.binding(() => win.revision)
                                popup: win.openedFromPanel
                            }
                        }
                    }

                    // ---- Hidden Apps ----
                    // Self-scrolling body, so it fills the stack page directly
                    // (no outer ScrollView — it manages its own list view).
                    LazyPage {
                        id: hiddenAppsLoader
                        sourceComponent: Component {
                            Item {
                                property alias page: hiddenAppsPage
                                ConfigHiddenAppsContent {
                                    id: hiddenAppsPage
                                    anchors.fill: parent
                                    anchors.margins: Kirigami.Units.largeSpacing
                                    // The shared store (appgridrc) the launcher reads:
                                    // edits apply live, like the grid's right-click "Hide";
                                    // Cancel / Reset hide again what was unhidden here.
                                    launchState: win.appGridController.launchState
                                }
                            }
                        }
                    }

                    // ---- About ----
                    // From the app's KAboutData (main.cpp).
                    LazyPage {
                        sourceComponent: Component {
                            QQC2.ScrollView {
                                // The page's width is the stack's; its own
                                // wish follows from what it is given, through
                                // the scroll bar (Breeze's takes room): a
                                // fixed one, no binding loop (review 2026-12-22).
                                implicitWidth: Kirigami.Units.gridUnit * 20
                                contentWidth: availableWidth
                                ColumnLayout {
                                    width: parent.width
                                    ConfigAboutContent {
                                        objectName: "aboutPage"
                                        // Asked as the page is made: the versions stay.
                                        readonly property var info: win.appGridController.systemActions.systemInfo(win.openedFromPanel ? "Panel" : "Center")
                                        Layout.fillWidth: true
                                        Layout.margins: Kirigami.Units.largeSpacing
                                        aboutData: win.aboutData
                                        systemInfo: info
                                        // The text a bug report wants (QA
                                        // 2026-12-20, Kingproone).
                                        onCopyRequested: win.appGridController.systemActions.copyText(SysInfoFormat.clipboardText(info))
                                        onOpenRequested: url => win.appGridController.systemActions.openWebPage(url)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
