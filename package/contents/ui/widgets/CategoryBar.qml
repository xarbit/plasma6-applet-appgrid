/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Horizontal category filter bar with favorites, "All", and dynamic categories.
    When categories overflow, the bar becomes scrollable with directional arrow buttons.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../controllers"
import "../js/categorytabs.js" as CategoryTabs
import "../js/categoryscroll.js" as CategoryScroll
import "../js/categorybardisplay.js" as Display

RowLayout {
    id: categoryBar


    property var appsModel: null
    // Predicate(sid)->bool injected from the boundary: is the app already a
    // favourite? Used by the Favorites-tab drag-hover to forbid re-adding one.
    property var isFavorite: null
    // (key, sids, folderId, scope, copy), injected: what an app drag (sids)
    // or a category tile's (folderId) dropped on the tab of @p key does -
    // "move", "add" or "" - and drop it; scope: the menu path the apps were
    // shown under, where the view knows one; copy: Ctrl held. Null: the
    // tabs take no drop.
    property var categoryDropAction: null
    property var dropOnCategory: null
    // Whether a tab can be dragged along the bar (categoryMoved).
    property bool tabsMovable: false
    // The menu tree's categories while the menu is arranged here
    // (MenuTreeModel.categories), null else: the tabs' order, names and
    // icons follow an edit at once, before KSycoca has read it.
    property var menuGroups: null
    onMenuGroupsChanged: refreshCategories()
    property bool favoritesActive: false
    property bool favoritesFirst: false
    // The Favorites tab there at all (General - Features).
    property bool favoritesShown: true

    // Caller-supplied font multiplier applied to All + category buttons
    // so they stay in proportion with the user's icon-size preference.
    // Defaults to 1.0 — the GridPanel boundary overrides with the
    // densityScale derived from cfg.iconSize.
    property real fontScale: 1.0

    // Tab style for the dynamic category tabs: 0=Default (text), 2=Icon+text,
    // 3=Icon (#176). Anchor tabs are always icon-only. Resolved per tab in
    // categorybardisplay.js.
    property int displayMode: 0

    // Icon for the "All" tab — the monochrome freedesktop all-applications glyph.
    readonly property string allIcon: "applications-all-symbolic"

    // True when the non-favorite tabs show only their icon. Such buttons drop
    // to compact padding so the categories fit (and fill) the bar instead of
    // overflowing into a scroll. Favorites is excluded — it is icon-only in
    // more modes but sits outside the scrollable category row.
    readonly property bool tabsIconOnly: !Display.showsText(displayMode, false)
    readonly property real tabHPadding: tabsIconOnly ? Kirigami.Units.smallSpacing
                                                     : Kirigami.Units.largeSpacing

    // Icon-only: a tab never shrinks below its icon plus a little padding, so
    // the glyphs keep breathing room like the Favorites/All anchors instead of
    // squishing. The category row fills the viewport down to the point where
    // every tab is at this minimum, then overflows into a scroll so crowded
    // icons stay reachable. Row geometry lives in CategoryScroll (tested).
    readonly property real tabMinWidth: buttonIconSize + Kirigami.Units.smallSpacing * 2
    readonly property real iconRowMinWidth: CategoryScroll.iconRowMinWidth(
        categoryList.length, tabMinWidth, Kirigami.Units.smallSpacing)

    // -- Shared button geometry (#171) --
    // Every button in the bar — favorites, "All", the scroll arrows and the
    // category tabs — takes its font, height and icon size from these values,
    // so the icon-only buttons track the scaled text buttons instead of
    // standing taller at the Small/Medium presets. All follow fontScale; the
    // 1.1 nudges the bar font just above the body text.
    readonly property real buttonFontPointSize: Kirigami.Theme.defaultFont.pointSize * 1.1 * fontScale
    // Icons follow the size preset in text/icon+text modes, but hold at full
    // smallMedium in icon-only — there the glyph is the only content, so
    // shrinking it at Small/Medium would hurt the legibility icon-only relies on.
    readonly property real buttonIconSize: Math.round(Kirigami.Units.iconSizes.smallMedium
                                                      * (tabsIconOnly ? 1.0 : fontScale))
    // Row height tracks the font, but in icon-only it floors to the (unscaled)
    // icon so the glyph never clips a font-shrunk row.
    readonly property real buttonHeight: Math.max(Math.ceil(_barFontMetrics.height),
                                                  tabsIconOnly ? buttonIconSize : 0)
                                         + Kirigami.Units.smallSpacing * 2

    // The anchor tabs (Favorites, All) are tab markers, so their icon fills the
    // full button height instead of sitting at the smaller buttonIconSize — it
    // reads clearly without making the button or the bar any taller. The anchor
    // buttons drop their vertical padding so the icon can reach this.
    readonly property real anchorIconSize: buttonHeight

    FontMetrics {
        id: _barFontMetrics
        font.pointSize: categoryBar.buttonFontPointSize
    }

    // Reactive category list — updated when model categories change
    property var categoryList: []

    signal favoritesToggled(bool active)
    signal categorySelected(string key)
    // A category tab's menu (its menu folder, for the menu editor).
    signal categoryMenuRequested(string name)
    // A tab dragged along the bar: @p name goes before @p before ("" last).
    signal categoryMoved(string name, string before)

    // The selected tab, bound by the host from its view state: the bar only shows
    // and navigates it, and asks for a change through favoritesToggled /
    // categorySelected. The host decides what selecting a category does (filter
    // the grid, scroll to a section, or root the folder tree), so the tab
    // highlight, Alt+arrow stepping and scroll-into-view behave identically
    // regardless of sort. (#201)
    property string selectedCategory: ""
    // The All tab. The category sections have none: the list is all of
    // them, and the tabs follow its scrolling - the top-most section's tab
    // is the selected one, the first category's at the top.
    property bool showAllTab: true

    property bool hideEmptyCategories: true

    // Rebuilds the category list from the model, optionally hiding empty categories
    function refreshCategories() {
        var cats;
        if (hideEmptyCategories && categoryBar.appsModel)
            cats = categoryBar.appsModel.nonEmptyCategories() // the menu's order
        else
            cats = categoryBar.appsModel ? categoryBar.appsModel.categories() : []

        // The same tabs again change nothing: QML tells an equal list as no
        // change, and the tabs stay (tested: a tab's own click asks too).
        categoryList = CategoryTabs.arrange(cats, key => categoryBar.appsModel ? categoryBar.appsModel.categoryMenuPath(key) : "",
                                            menuGroups)
    }
    // The tree's group of a tab, while the menu is arranged here.
    function _groupOf(id) {
        return CategoryTabs.groupOf(id, key => appsModel ? appsModel.categoryMenuPath(key) : "", menuGroups)
    }
    function tabIcon(id) {
        const group = _groupOf(id)
        return group && group.icon ? group.icon : appsModel ? appsModel.categoryIcon(id) : ""
    }

    // -- Mnemonic system --
    // Custom mnemonic handling — Plasma's built-in MnemonicData is unreliable
    // with many dynamic buttons. We assign first unique letter per category
    // and handle Alt+letter ourselves.

    property bool altHeld: false
    readonly property string allLabel: i18nd("dev.xarbit.appgrid", "All")
    readonly property string favoritesLabel: i18nd("dev.xarbit.appgrid", "Favorites")

    // Tabs are named by id: a category's id is its key, the two anchors use
    // ids no key can take. Matching on the shown label instead sent a
    // category named like an anchor (a menu folder "Favorites", a category
    // whose translation reads "All") to the anchor.
    readonly property string allTab: "\u0001all"
    readonly property string favoritesTab: "\u0001favorites"
    function tabLabel(id) {
        if (id === allTab)
            return allLabel
        if (id === favoritesTab)
            return favoritesLabel
        const group = _groupOf(id)
        return group && group.name ? group.name : appsModel ? appsModel.categoryName(id) : id
    }

    MnemonicResolver {
        id: mnemonicResolver
        names: (categoryBar.showAllTab ? [categoryBar.allTab] : []).concat(categoryBar.categoryList)
            .concat(categoryBar.favoritesShown ? [categoryBar.favoritesTab] : [])
        labelOf: categoryBar.tabLabel
    }

    function mnemonicRichText(name) { return mnemonicResolver.richTextFor(name) }
    // An icon-only anchor (All, Favorites) shows no letter: its tooltip names
    // its Alt shortcut instead (review 2026-12-14, F27-GLM).
    function anchorToolTip(name) {
        const letter = mnemonicResolver.letterFor(name)
        return letter.length > 0
            ? i18ndc("dev.xarbit.appgrid", "@info:tooltip %1 is a tab's name, %2 the letter of its Alt shortcut", "%1 (Alt+%2)", tabLabel(name), letter)
            : tabLabel(name)
    }

    // Selectable tab ids in visual (left-to-right) order — the single source
    // of truth for what Alt+Left/Right steps through.
    readonly property var orderedTabs: {
        var tabs = []
        if (favoritesShown && favoritesFirst) tabs.push(favoritesTab)
        // All, where there is one: not in the category sections.
        if (showAllTab)
            tabs.push(allTab)
        tabs = tabs.concat(categoryList)
        if (favoritesShown && !favoritesFirst) tabs.push(favoritesTab)
        return tabs
    }

    // Id of the currently selected tab.
    readonly property string currentTab: {
        if (favoritesActive) return favoritesTab
        var sel = selectedCategory
        if (sel !== "")
            return sel
        // Without All, the top of the list is the first category's.
        return showAllTab || categoryList.length === 0 ? allTab : categoryList[0]
    }

    // Route a tab id to its action — the single dispatch shared by
    // clicks, mnemonics, Alt+arrow nav, and open-on-hover.
    function selectTab(name) {
        if (name === favoritesTab)
            selectFavorites()
        else if (name === allTab)
            selectAll()
        else
            selectCategory(name)
    }

    // selectTab plus scroll-into-view — for mnemonics, Alt+arrow
    // navigation, and programmatic selection. Hover deliberately omits the
    // scroll so the dwelled-on tab doesn't slide out from under the cursor.
    function selectByName(name) {
        selectTab(name)
        scrollToSelected()
    }

    function isMnemonicKey(key) { return mnemonicResolver.isLetterKey(key) }
    function selectByMnemonic(key) {
        var name = mnemonicResolver.nameForKey(key)
        if (!name) return false
        // Favorites and every other tab select; nothing toggles (#169).
        if (name === favoritesTab)
            selectFavorites()
        else
            selectByName(name)
        return true
    }

    // The tab @p step (-1, +1) away from the current one, or "" at the
    // end: Alt+arrow and a sideways swipe go there, and the swipe only
    // moves where there is one. Where Favorites sits, whether there is an
    // All tab and which categories show all come from orderedTabs.
    function adjacentTab(step) {
        const tabs = orderedTabs
        const cur = tabs.indexOf(currentTab)
        const next = cur < 0 ? (step > 0 ? 0 : tabs.length - 1) : cur + step
        return next >= 0 && next < tabs.length && next !== cur ? tabs[next] : ""
    }
    readonly property string previousTab: adjacentTab(-1)
    readonly property string nextTab: adjacentTab(1)

    // Step the selection one tab left (-1) or right (+1).
    function selectAdjacentCategory(step) {
        const tab = step < 0 ? previousTab : nextTab
        if (tab !== "")
            selectByName(tab)
    }

    // -- Category action helpers --


    function selectAll() {
        categorySelected("")
    }

    // Selecting favorites is one-way: it activates the favorites tab and
    // never toggles back to All. Leaving favorites goes through selectAll()
    // (the All button / Alt+A), which keeps click and keyboard consistent
    // and stops the favorites button cycling All↔Favorites (#169).
    function selectFavorites() {
        favoritesToggled(true)
    }

    function selectCategory(name) {
        categorySelected(name)
    }

    // -- Open-on-hover (#176) --
    property bool openOnHover: false
    // The tabs and arrows report hover to it; it selects a dwelled-on tab.
    readonly property alias hover: hoverSelect
    CategoryHoverSelect {
        id: hoverSelect
        enabled: categoryBar.openOnHover
        tabUnderPointer: categoryBar.hoveredTab
        onSelectRequested: tabId => categoryBar.selectTab(tabId)
    }

    // Tracks the pointer crossing the bar's outer bounds, to guard against a
    // cursor merely passing through activating a tab on the way past.
    HoverHandler {
        onHoveredChanged: hoverSelect.crossBar(hovered)
    }

    // The tab of category @p name, or null (not shown, or All / Favorites).
    function tabItem(name) { return tabStrip.tabItem(name) }

    // The selectable tab currently under the cursor, or "" if none.
    function hoveredTab() {
        if (_favLeft && _favLeft.hovered || _favRight && _favRight.hovered)
            return favoritesTab
        if (_all && _all.hovered)
            return allTab
        return tabStrip.hoveredCategory()
    }
    // The anchor tabs, null while not shown (their Loaders below). Untyped:
    // a Loader's item is a QObject to qmllint.
    readonly property var _favLeft: favLeftLoader.item
    readonly property var _favRight: favRightLoader.item
    readonly property var _all: allLoader.item

    // Scroll the selected category's tab into view.
    function scrollToSelected() {
        Qt.callLater(() => tabStrip.scrollToTab(categoryBar.selectedCategory))
    }

    Component.onCompleted: refreshCategories()
    onAppsModelChanged: refreshCategories()
    // The setting is applied live; nothing else rebuilds the tabs on a
    // settings change (categoriesChanged fires only when the source changes).
    onHideEmptyCategoriesChanged: refreshCategories()
    Connections {
        target: categoryBar.appsModel
        function onCategoriesChanged() { categoryBar.refreshCategories() }
        function onHiddenAppsChanged() { categoryBar.refreshCategories() }
    }

    Layout.fillWidth: true
    spacing: Kirigami.Units.smallSpacing

    readonly property real scrollArrowWidth: categoryBar.buttonIconSize + Kirigami.Units.smallSpacing * 2

    // The anchor tabs (Favorites, All) exist only while shown (General -
    // Features): off, no button is made at all.
    component Favorites: FavoritesTabButton {
        bar: categoryBar
    }

    // -- Favorites (left) --
    Loader {
        id: favLeftLoader
        objectName: "favoritesTabLeft"
        active: categoryBar.favoritesShown && categoryBar.favoritesFirst
        visible: active
        Layout.preferredHeight: categoryBar.buttonHeight
        sourceComponent: Favorites {}
    }

    // -- "All" button --
    Loader {
        id: allLoader
        objectName: "allTab"
        active: categoryBar.showAllTab
        visible: active
        Layout.preferredHeight: categoryBar.buttonHeight
        sourceComponent: allButtonComponent
    }
    Component {
        id: allButtonComponent
        PlasmaComponents.ToolButton {
            // Keep focus on the search field so Alt+arrow nav survives a click (#174).
            focusPolicy: Qt.NoFocus
            Kirigami.MnemonicData.enabled: false
            text: ""
            // Anchor tab like Favorites: always icon-only, the glyph fills the
            // button height (zero vertical padding); horizontal padding stays at
            // the ToolButton default so both anchors match.
            topPadding: 0
            bottomPadding: 0
            contentItem: CategoryTabContent {
                bar: categoryBar
                label: categoryBar.allLabel
                iconSource: categoryBar.allIcon
                isAnchor: true
                mnemonic: false
                iconSize: categoryBar.anchorIconSize
            }
            checked: !categoryBar.hover.wheelScrolling
                     && !categoryBar.favoritesActive
                     && categoryBar.currentTab === categoryBar.allTab
            onClicked: {
                categoryBar.selectAll()
                tabStrip.scrollToStart()
            }
            onHoveredChanged: hovered ? categoryBar.hover.enter(categoryBar.allTab)
                                      : categoryBar.hover.leave(categoryBar.allTab)

            // Always icon-only, so it needs a tooltip like Favorites.
            PlasmaComponents.ToolTip.text: categoryBar.anchorToolTip(categoryBar.allTab)
            PlasmaComponents.ToolTip.visible: hovered
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

            Accessible.name: i18nd("dev.xarbit.appgrid", "All applications")
            Accessible.role: Accessible.Button
        }
    }

    // -- Scrollable category tabs --
    CategoryTabStrip {
        id: tabStrip
        objectName: "categoryTabStrip"
        bar: categoryBar
        Layout.fillWidth: true
        onContextMenuRequested: name => categoryBar.categoryMenuRequested(name)
        onTabMoved: (name, before) => categoryBar.categoryMoved(name, before)
    }

    // -- Favorites (right) --
    Loader {
        id: favRightLoader
        objectName: "favoritesTabRight"
        active: categoryBar.favoritesShown && !categoryBar.favoritesFirst
        visible: active
        Layout.preferredHeight: categoryBar.buttonHeight
        sourceComponent: Favorites {}
    }
}
