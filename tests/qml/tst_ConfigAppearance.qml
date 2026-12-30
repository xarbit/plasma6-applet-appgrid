/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The Appearance page: the arrangements as pictures to pick, the icon size
    with its default first, and the preview, which follows each setting.
*/

import QtQuick
import QtTest
import "config_ranges.js" as ConfigRanges
import "../../package/contents/ui/js/constants.js" as Const
import "../../package/contents/ui/js/gridmetrics.js" as GridMetrics
import org.kde.kirigami as Kirigami
import "stubs"

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigAppearance"
    when: windowShown
    width: 700
    height: 900

    ConfigStub {
        id: configStub
        gridColumns: 5
        iconSize: 2
        showCategoryBar: true
        categoryBarDisplay: 2
    }
    function cleanup() { configStub.restore() }

    Component {
        id: pageComponent
        ConfigAppearanceContent {
            configuration: configStub
            ranges: ConfigRanges.ranges
            width: 680
            height: 900
            categoryList: () => ["Games", "Office", "System", "Graphics"].map(name => ({ name: name, icon: "applications-other", key: name }))
        }
    }
    function make(properties) {
        const page = createTemporaryObject(pageComponent, testCase.parent, properties || {})
        verify(page)
        return page
    }

    function test_theArrangementsArePictures() {
        const page = make()
        const one = findChild(page, "arrangement0")
        const sections = findChild(page, "arrangement1")
        const groups = findChild(page, "arrangement2")
        verify(one.chosen && !sections.chosen && !groups.chosen)
        tryVerify(() => one.picture.height > 50)
        fuzzyCompare(one.width, sections.width, 1)
        fuzzyCompare(one.width, groups.width, 1)
        tryVerify(() => one.height === groups.height)
        mouseClick(sections)
        compare(configStub.categoryView, Const.CategoryView.Titles)
        verify(sections.chosen && sections.Accessible.checked && !one.chosen)
        // By keyboard, as radio buttons.
        sections.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Right)
        compare(configStub.categoryView, Const.CategoryView.Folders)
        verify(groups.activeFocus)
        keyClick(Qt.Key_Right)
        compare(configStub.categoryView, Const.CategoryView.Folders, "none after the last")
        keyClick(Qt.Key_Left)
        compare(configStub.categoryView, Const.CategoryView.Titles)
    }

    function test_theIconSizeStartsWithTheDefault() {
        const page = make({ height: 1800 }) // all of it in view
        waitForRendering(page, 200)
        const buttons = [2, 1, 0].map(size => findChild(page, "iconSize" + size))
        verify(buttons[0].x < buttons[1].x && buttons[1].x < buttons[2].x, "Large, Medium, Small")
        verify(buttons[0].checked)
        mouseClick(buttons[2])
        compare(configStub.iconSize, 0)
        compare(buttons.map(b => b.checked), [false, false, true])
        // The one that is on stays on.
        mouseClick(buttons[2])
        compare(buttons.map(b => b.checked), [false, false, true])
        configStub.iconSize = 1
        compare(buttons.map(b => b.checked), [false, true, false])
    }

    // The preview is the launcher's width, and has what the settings say.
    function test_thePreviewFollows() {
        const page = make()
        const preview = findChild(page, "launcherPreview")
        const five = preview.rowWidth
        configStub.gridColumns = 7
        fuzzyCompare(preview.rowWidth, five * 7 / 5, 0.01)
        const wide = preview.rowWidth
        configStub.iconSize = 0
        verify(preview.rowWidth < wide)
        const bar = findChild(preview, "previewBar")
        verify(bar.visible)
        configStub.showCategoryBar = false
        verify(!bar.visible)
        const scrollbar = findChild(preview, "previewScrollbar")
        configStub.showScrollbars = false
        verify(!scrollbar.visible)
        configStub.showScrollbars = true
        verify(scrollbar.visible)
        // Every arrangement, with a menu and without one.
        for (const view of [0, 1, 2]) {
            configStub.categoryView = view
            verify(preview.implicitHeight > 100)
        }
    }

    // The picture is the launcher's height: the rows set, the recents among
    // them, the titles on top (GridMetrics.rowsChrome) - also with the
    // recents on the Favorites tab, which the picture of All does not show.
    function test_theRecentsAreOneOfTheRows_data() {
        return [
            { tag: "flat", view: 0, recents: true, startTab: 0, titles: true, onFavorites: false },
            { tag: "flat, no titles", view: 0, recents: true, startTab: 0, titles: false, onFavorites: false },
            { tag: "sections", view: 1, recents: true, startTab: 0, titles: true, onFavorites: false },
            { tag: "sections, no recents", view: 1, recents: false, startTab: 0, titles: true, onFavorites: false },
            { tag: "sections, recents on Favorites", view: 1, recents: true, startTab: 1, titles: true, onFavorites: true },
            { tag: "folders", view: 2, recents: true, startTab: 0, titles: true, onFavorites: false }
        ]
    }
    function test_theRecentsAreOneOfTheRows(data) {
        configStub.enableUsageHistory = true
        configStub.categoryView = data.view
        configStub.showRecentApps = data.recents
        configStub.startTab = data.startTab
        configStub.showSectionTitles = data.titles
        const page = make()
        const preview = findChild(page, "launcherPreview")
        const apps = findChild(preview, "previewApps")
        compare(preview.look.recentsOnFavorites, data.onFavorites)
        compare(apps.implicitHeight, preview._cellHeight * configStub.gridRows + GridMetrics.rowsChrome({
            recents: data.recents, recentsOnFavorites: data.onFavorites, sections: data.view === 1, titles: data.titles,
            cellHeight: preview._cellHeight,
            titleHeight: findChild(preview, "previewTitleMetric").implicitHeight,
            dividerHeight: findChild(preview, "previewDividerMetric").implicitHeight,
            smallSpacing: Kirigami.Units.smallSpacing, largeSpacing: Kirigami.Units.largeSpacing
        }))
    }

    // The rows drawn end where the picture does, as in the launcher: the
    // recents and their titles, then whole rows of apps; in the sections
    // the first title as the launcher's.
    function test_theRowsDrawnFitThePicture_data() {
        return [{ tag: "flat", view: 0 }, { tag: "folders", view: 2 }, { tag: "sections", view: 1 }]
    }
    function test_theRowsDrawnFitThePicture(data) {
        configStub.enableUsageHistory = true
        configStub.showRecentApps = true
        configStub.categoryView = data.view
        const page = make()
        const preview = findChild(page, "launcherPreview")
        const apps = findChild(preview, "previewApps")
        const recents = findChild(preview, "previewRecents")
        const cell = preview._cellHeight
        // Laid out once the columns have placed their items.
        const drawn = () => {
            const title = data.view === 1 ? findChild(preview, "previewSectionTitle0") : null
            return recents.height + (title ? title.height : 0) + cell * (configStub.gridRows - 1)
        }
        tryVerify(() => apps.implicitHeight === drawn(), 1000, apps.implicitHeight + " for " + drawn())
    }

    // Without the category bar the picture has the favourites' switch in
    // its search field, as the launcher; with the bar, or without
    // favourites, not.
    function test_theFavoritesSwitchInThePicture() {
        configStub.showCategoryBar = false
        configStub.enableFavorites = true
        const page = make()
        const icon = () => findChild(findChild(page, "launcherPreview"), "previewFavoritesSwitch")
        tryVerify(() => icon() && icon().visible, 1000, "the switch")
        compare(icon().source, "bookmarks-symbolic")
        configStub.startTab = 1
        tryCompare(icon(), "source", "applications-all-symbolic", 1000, "starting on the favourites: the way to All")
        configStub.startTab = 0
        configStub.showCategoryBar = true
        tryVerify(() => !icon().visible, 1000, "with the bar, its tab")
        configStub.showCategoryBar = false
        configStub.enableFavorites = false
        tryVerify(() => !icon().visible, 1000, "no favourites, no switch")
    }

    // The bar has the launcher's tabs: the sections have no All (owner,
    // 2026-12-21), the small picture of them neither.
    function test_theBarHasTheLaunchersTabs() {
        const page = make()
        const preview = findChild(page, "launcherPreview")
        const all = findChild(preview, "previewAllTab")
        const favorites = findChild(preview, "previewFavoritesTab")
        for (const view of [0, 1, 2]) {
            configStub.categoryView = view
            compare(all.visible, view !== Const.CategoryView.Titles, "All in arrangement " + view)
            compare(findChild(findChild(page, "arrangement" + view).picture, "previewAllTab").visible, view !== Const.CategoryView.Titles)
        }
        // The last of them is whole.
        tryVerify(() => favorites.x > 0 && favorites.x + favorites.width <= favorites.parent.width + 0.5)
        configStub.categoryView = 0
        configStub.enableAllApps = false
        verify(!all.visible)
        verify(favorites.visible)
        configStub.enableFavorites = false
        verify(!favorites.visible)
    }

    // Of a Panel widget's popup: its own size, not the window's.
    function test_forThePopup() {
        configStub.gridColumns = 9
        const preview = findChild(make({ gridSizeSettings: false }), "launcherPreview")
        compare(preview.look.columns, Const.POPUP_COLUMNS)
        compare(preview.look.rows, Const.POPUP_ROWS)
    }

    // No menu yet: no error, no category - opened in any arrangement. And no
    // icon to animate there: the whole preview does not spin instead.
    function test_withoutCategories_data() { return [{ tag: "grid", view: 0 }, { tag: "sections", view: 1 }, { tag: "groups", view: 2 }] }
    function test_withoutCategories(data) {
        configStub.categoryView = data.view
        const preview = findChild(make({ categoryList: null }), "launcherPreview")
        verify(preview.implicitHeight > 0)
        configStub.hoverAnimation = Const.HoverAnimation.Spin
        wait(60)
        compare(preview.rotation, 0)
    }

    // A category's name comes from a menu file: shown as it is.
    function test_aNameIsNoMarkup() {
        const page = make({ categoryList: () => [{ name: "<b>Games</b>", icon: "x", key: "g" }] })
        const label = findChild(findChild(page, "launcherPreview"), "previewTabLabel")
        compare(label.text, "<b>Games</b>")
        compare(label.textFormat, Text.PlainText)
    }

    // --- where the bars stand (#221) ---

    function topOf(page, name) {
        const item = findChild(findChild(page, "launcherPreview"), name)
        return item.mapToItem(page, 0, 0).y
    }

    // Moved past the line by keyboard: stored, and the preview has it there.
    function test_aBarMovesPastTheLine() {
        const page = make()
        const list = findChild(page, "placementList")
        const keys = () => { const out = []; for (let i = 0; i < list.count; ++i) out.push(list.itemAtIndex(i).key); return out.join(" ") }
        tryVerify(() => list.itemAtIndex(2) !== null)
        compare(keys(), "search categories apps", "beside the search field the actions have no row of their own")
        verify(topOf(page, "previewSearchBar") < topOf(page, "previewApps"))
        const grip = findChild(page, "grip_search")
        grip.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Down)
        compare(configStub.barPlacement, ["categories", "search", "apps", "actions"])
        keyClick(Qt.Key_Down)
        compare(configStub.barPlacement, ["categories", "apps", "search", "actions"])
        verify(grip.activeFocus, "still the same row")
        tryVerify(() => topOf(page, "previewSearchBar") > topOf(page, "previewApps"))
        // At the end it stays.
        keyClick(Qt.Key_Down)
        compare(configStub.barPlacement, ["categories", "apps", "search", "actions"])
        // Compact mode says what it does with it.
        const note = findChild(page, "compactPlacementNote")
        verify(!note.visible)
        configStub.hideGridWhenEmpty = true
        verify(note.visible)
    }

    // In a bar of their own the actions have a row, moved as the others.
    function test_theActionsGetTheirOwnBar() {
        const page = make()
        const list = findChild(page, "placementList")
        tryVerify(() => findChild(page, "actionsPlace") !== null)
        const box = findChild(page, "actionsPlace")
        compare(box.currentIndex, 1, "right of the field")
        verify(!findChild(findChild(page, "launcherPreview"), "previewActionBar").visible)
        box.forceActiveFocus(Qt.TabFocusReason)
        const search = findChild(page, "grip_search")
        keyClick(Qt.Key_Down)
        tryCompare(configStub, "actionsBesideSearch", false)
        tryVerify(() => list.count === 4 && findChild(page, "grip_actions") !== null)
        verify(findChild(findChild(page, "launcherPreview"), "previewActionBar").visible)
        tryVerify(() => topOf(page, "previewActionBar") > topOf(page, "previewApps"))
        compare(findChild(page, "actionsPlace").currentIndex, 2)
        verify(findChild(page, "actionsPlace").activeFocus, "the focus went with it")
        compare(findChild(page, "grip_search"), search, "the other rows are the same")
        const grip = findChild(page, "grip_actions")
        for (let i = 0; i < 3; ++i) {
            grip.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Up)
        }
        compare(configStub.barPlacement, ["actions", "search", "categories", "apps"])
        tryVerify(() => topOf(page, "previewActionBar") < topOf(page, "previewSearchBar"))
        // Switched off, and on again.
        const shown = findChild(page, "showActions")
        shown.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Space)
        compare(configStub.showActions, false)
        verify(!shown.checked)
        verify(!findChild(findChild(page, "launcherPreview"), "previewActionBar").visible)
        keyClick(Qt.Key_Space)
        compare(configStub.showActions, true)
        verify(shown.checked)
        verify(findChild(findChild(page, "launcherPreview"), "previewActionBar").visible)
    }

    // Left of the search field (#244), and back to the right: the preview
    // shows it, and the bar of their own keeps where it stood.
    function test_theActionsLeftOfTheField() {
        const page = make()
        tryVerify(() => findChild(page, "actionsPlace") !== null)
        const box = findChild(page, "actionsPlace")
        const preview = findChild(page, "launcherPreview")
        const leftOf = name => findChild(preview, name).mapToItem(page, 0, 0).x
        box.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Up)
        tryCompare(configStub, "actionsBeforeSearch", true)
        verify(configStub.actionsBesideSearch)
        tryVerify(() => leftOf("previewStrip") < leftOf("previewField"))
        compare(findChild(page, "actionsPlace").currentIndex, 0)
        findChild(page, "actionsPlace").forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Down)
        tryCompare(configStub, "actionsBeforeSearch", false)
        tryVerify(() => leftOf("previewStrip") > leftOf("previewField"))
        // To a bar of their own: before the field is no matter there.
        configStub.actionsBeforeSearch = true
        findChild(page, "actionsPlace").forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_End)
        tryCompare(configStub, "actionsBesideSearch", false)
        tryVerify(() => findChild(page, "actionsPlace")?.currentIndex === 2)
        configStub.actionsBeforeSearch = false
    }

    // Reset and Defaults: read again, after the user changed it here too.
    function test_thePlacementIsReadAgain() {
        // As the window's buffer: no signal of its own, the revision says it.
        const buffer = {}
        for (const key in configStub) {
            if (typeof configStub[key] !== "function")
                buffer[key] = configStub[key]
        }
        const page = make()
        page.configuration = buffer // not as made with: that is a copy
        const list = findChild(page, "placementList")
        const keys = () => { const out = []; for (let i = 0; i < list.count; ++i) out.push(list.itemAtIndex(i)?.key); return out.join(" ") }
        tryVerify(() => keys() === "search categories apps")
        buffer.barPlacement = ["actions", "apps", "search", "categories"]
        buffer.actionsBesideSearch = false
        buffer.showActions = false
        page.revision++
        tryVerify(() => keys() === "actions apps search categories")
        compare(findChild(page, "actionsPlace").currentIndex, 2)
        verify(!findChild(page, "showActions").checked)
        buffer.barPlacement = []
        buffer.actionsBesideSearch = true
        page.revision++
        tryVerify(() => keys() === "search categories apps")
    }

    // Past the line from either side, also where it is the first or the last
    // row: the dragged bar's middle never gets over it there (owner,
    // 2026-12-21: all below the line, none came up again).
    function test_aBarDraggedPastTheLine_data() {
        return [
            { tag: "the actions, up over one bar", order: ["search", "categories", "apps", "actions"], bar: "actions", up: true },
            { tag: "all below, the first up", order: ["apps", "search", "categories", "actions"], bar: "search", up: true },
            { tag: "all below, the last up", order: ["apps", "search", "categories", "actions"], bar: "actions", up: true },
            { tag: "all below, the high row up", order: ["apps", "search", "categories"], beside: true, bar: "search", up: true },
            { tag: "all above, the last down", order: ["search", "categories", "actions", "apps"], bar: "actions", up: false },
            { tag: "all above, the high row down", order: ["categories", "search", "apps"], beside: true, bar: "search", up: false },
        ]
    }
    function test_aBarDraggedPastTheLine(data) {
        configStub.actionsBesideSearch = !!data.beside
        configStub.barPlacement = data.order
        const page = make({ height: 1600 })
        const list = findChild(page, "placementList")
        tryVerify(() => list.itemAtIndex(list.count - 1) !== null)
        waitForRendering(page, 200)
        const grip = findChild(page, "grip_" + data.bar)
        const at = grip.mapToItem(page, 5, 5)
        const way = data.tag.startsWith("the actions") ? list.itemAtIndex(0).height * 1.6 : list.height
        const y = moved => at.y + (data.up ? -moved : moved)
        mousePress(page, at.x, at.y)
        for (let moved = 0; moved <= way; moved += 4)
            mouseMove(page, at.x, y(moved))
        // Held there, and not quite still: it stays past the line.
        wait(50)
        mouseMove(page, at.x, y(way - 2))
        mouseRelease(page, at.x, y(way - 2))
        const stored = configStub.barPlacement
        compare(stored.indexOf(data.bar) < stored.indexOf("apps"), data.up, stored.join(" "))
    }

    // A Panel widget's popup has no compact mode: no word of it there.
    function test_noCompactModeInAPopup() {
        configStub.hideGridWhenEmpty = true
        configStub.barPlacement = ["apps", "search"]
        const page = make()
        verify(findChild(page, "compactPlacementNote").visible)
        page.gridSizeSettings = false
        verify(!findChild(page, "compactPlacementNote").visible)
    }

    // An own bar with every action off: none, as in the launcher.
    function test_noBarWithoutActions() {
        configStub.actionsBesideSearch = false
        configStub.headerActions = ["settings"]
        const page = make()
        const bar = findChild(findChild(page, "launcherPreview"), "previewActionBar")
        tryVerify(() => bar.visible)
        configStub.headerActions = ["updateCheck", "sleep", "restart", "shutdown", "lock", "logout", "switchuser", "hibernate", "settings", "pin"].map(id => id + ":off")
        tryVerify(() => !bar.visible)
    }

    // The tabs as the launcher has them: the favourites first where it
    // starts there, no empty category where it hides them.
    function test_theTabsOfThePreview() {
        const page = make({ categoryList: () => [{ name: "Games", icon: "", key: "Games", empty: true }, { name: "Office", icon: "", key: "Office", empty: false }] })
        const preview = findChild(page, "launcherPreview")
        configStub.hideEmptyCategories = false
        compare(preview.categories.length, 2)
        configStub.hideEmptyCategories = true
        compare(preview.categories.map(c => c.key).join(), "Office")
        verify(findChild(preview, "previewFavoritesTab").visible && !findChild(preview, "previewFavoritesFirst").visible)
        configStub.startTab = 1
        verify(!findChild(preview, "previewFavoritesTab").visible && findChild(preview, "previewFavoritesFirst").visible)
    }
}
