# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Test)
include(ECMAddTests)

# StubAppModel, the fake app list the model tests filter, sort and group.
add_library(appgrid_teststubs STATIC stubappmodel.h)
target_link_libraries(appgrid_teststubs PUBLIC appgrid_core)

# Each test is one source file linked against the launcher core.
ecm_add_tests(
    test_activityscope.cpp
    test_appactionid.cpp
    test_appfiltermodel.cpp
    test_appidsmodels.cpp
    test_appresolver.cpp
    test_documentinfo.cpp
    test_webicons.cpp
    test_appletmigration.cpp
    test_appmodel.cpp
    test_appranking.cpp
    test_appurl.cpp
    test_appsearch.cpp
    test_appstreamresolver.cpp
    test_appmodel_assembly.cpp
    test_appmodel_helpers.cpp
    test_categoryrefresh.cpp
    test_categorylayout.cpp
    test_categoryqueries.cpp
    test_categoryrows.cpp
    test_configkeys.cpp
    test_discoverbackends.cpp
    test_favoriteid.cpp
    test_favoritekey.cpp
    test_favoritesstore.cpp
    test_favoritesfolderlogic.cpp
    test_favoritesgroupedmodel.cpp
    test_filter.cpp
    test_frecency_scoring.cpp
    test_hiddenapps.cpp
    test_launchstatestore.cpp
    test_menudocument.cpp
    test_menuedits.cpp
    test_menustore.cpp
    test_menurebuild.cpp
    test_menurebuildexit.cpp
    test_menutree.cpp
    test_menutreeedit.cpp
    test_menuscanner.cpp
    test_menuwalk.cpp
    test_menuspec.cpp
    test_sharedsettings.cpp
    test_newappstracker.cpp
    test_installsource.cpp
    test_configcleanup.cpp
    test_defaultappsresolver.cpp
    test_launchservice.cpp
    test_localsystem.cpp
    test_plasmoidclient.cpp
    test_plasmoidbus.cpp
    test_buspresence.cpp
    test_searchselection.cpp
    test_plasmaactions.cpp
    test_updatescript.cpp
    test_appfields.cpp
    test_runner_filter.cpp
    test_runnerresults.cpp
    test_runnerservice.cpp
    test_search_ranking.cpp
    test_searchterms.cpp
    test_sort.cpp
    test_systemactions.cpp
    test_unified_search.cpp
    LINK_LIBRARIES appgrid_teststubs appgrid_core Qt6::Test
)
# What a test includes itself it links itself: the core keeps its own
# libraries PRIVATE (the review 2026-12-14 follow-up on over-linking).
target_link_libraries(test_appfiltermodel KF6::IconThemes)
target_link_libraries(test_appmodel_helpers KF6::I18n)
target_link_libraries(test_runnerservice KF6::Runner)
target_link_libraries(test_unified_search KF6::Runner)
target_link_libraries(test_documentinfo KF6::KIOCore)
target_link_libraries(test_launchservice KF6::KIOGui)
target_link_libraries(test_plasmaactions PW::KWorkspace Qt6::Qml)
target_link_libraries(test_updatescript Qt6::Qml)
# The update script and its stand-in Plasma, read from the source tree.
target_compile_definitions(test_updatescript PRIVATE APPGRID_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# Settings key parity reads the QML sources directly.
target_compile_definitions(test_configkeys PRIVATE APPGRID_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
# The favourite-id table it shares with tst_FavoriteId.
target_compile_definitions(test_appurl PRIVATE APPGRID_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
# The install-source keys it shares with tst_InstallSource.
target_compile_definitions(test_installsource PRIVATE APPGRID_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# The update checker is only built into universal packages, but tested (and
# so compiled, linted and warned on) in every build: CI builds the distro
# configuration (review 2026-12-13, D3-GLM). Its own sources, as the core
# holds them only in a universal build.
find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Network)
if(APPGRID_UNIVERSAL_BUILD)
    ecm_add_test(test_updatechecker.cpp LINK_LIBRARIES appgrid_core Qt6::Test)
else()
    ecm_add_test(test_updatechecker.cpp ${CMAKE_SOURCE_DIR}/src/system/updatechecker.cpp ${CMAKE_SOURCE_DIR}/src/system/updatechecker.h
        TEST_NAME test_updatechecker
        LINK_LIBRARIES appgrid_core Qt6::Network Qt6::Test)
endif()

# PopupSizePolicy belongs to the panel applet, not the core.
ecm_add_test(test_popup_size_policy.cpp ${CMAKE_SOURCE_DIR}/src/plugin/popupsizepolicy.cpp
    TEST_NAME test_popup_size_policy
    LINK_LIBRARIES Qt6::Test Qt6::Core)
target_include_directories(test_popup_size_policy PRIVATE ${CMAKE_SOURCE_DIR}/src)

# AppGridStandalone belongs to the daemon. Its D-Bus surface is called
# through the adaptor generated from the interface XML.
set(TEST_STANDALONE_SOURCES test_standalone.cpp ${CMAKE_SOURCE_DIR}/src/standalone/appgridstandalone.cpp)
qt_add_dbus_adaptor(TEST_STANDALONE_SOURCES ${APPGRID_DBUS_STANDALONE_XML} standalone/appgridstandalone.h AppGridStandalone standaloneadaptor StandaloneAdaptor)
ecm_add_test(${TEST_STANDALONE_SOURCES}
    TEST_NAME test_standalone
    LINK_LIBRARIES appgrid_core KF6::KIOGui Qt6::Test)
target_include_directories(test_standalone PRIVATE ${CMAKE_SOURCE_DIR}/src/standalone ${CMAKE_CURRENT_BINARY_DIR})
# Its bus test claims the daemon's service name: on a private bus, never the
# user's session bus (where it would compete with a running launcher).
find_program(DBUS_RUN_SESSION dbus-run-session)
# Without it the tests on a private bus - the favourites write path, the
# daemon client, the upgrades - are not added at all: say so (review
# 2026-12-14, C7-DS).
if(NOT DBUS_RUN_SESSION)
    message(WARNING "dbus-run-session not found: the private-bus tests (favourites, standalone client, upgrades) are skipped")
endif()
if(DBUS_RUN_SESSION)
    # The daemon the tests start, under a name of its own (a link to it):
    # "appgrid-test" in a process list, not the owner's "appgrid" - nor hit
    # by his `pkill -x appgrid`.
    set(APPGRID_TEST_DAEMON ${CMAKE_BINARY_DIR}/bin/appgrid-test)
    add_custom_command(OUTPUT ${APPGRID_TEST_DAEMON}
                       COMMAND ${CMAKE_COMMAND} -E create_symlink $<TARGET_FILE_NAME:appgrid> ${APPGRID_TEST_DAEMON}
                       DEPENDS appgrid
                       VERBATIM)
    add_custom_target(appgrid_test_daemon ALL DEPENDS ${APPGRID_TEST_DAEMON})
    # Through run-with-activities.sh: a throwaway XDG home too, and every
    # service the bus activated (kactivitymanagerd on the user's real
    # favourites database, otherwise) is stopped afterwards.
    add_test(NAME test_standalone_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_standalone>)
    # The settings process, one at a time, and no daemon for it.
    # It claims the settings' name: built here, run on the private bus only.
    add_executable(test_settingsprocess test_settingsprocess.cpp ${CMAKE_SOURCE_DIR}/src/standalone/settingsprocess.cpp
        ${CMAKE_SOURCE_DIR}/src/standalone/settingswindow.cpp)
    target_link_libraries(test_settingsprocess PRIVATE appgrid_core KF6::WindowSystem KF6::I18nQml Qt6::Widgets Qt6::Test)
    set_target_properties(test_settingsprocess PROPERTIES AUTOMOC ON)
    add_test(NAME test_settingsprocess_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_settingsprocess>)
    add_test(NAME login_start COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh sh ${CMAKE_CURRENT_SOURCE_DIR}/login-start.sh ${APPGRID_TEST_DAEMON})
    set_tests_properties(login_start PROPERTIES TIMEOUT 60)
    add_test(NAME settings_process COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh sh ${CMAKE_CURRENT_SOURCE_DIR}/settings-process.sh ${APPGRID_TEST_DAEMON})
    set_tests_properties(settings_process PROPERTIES TIMEOUT 60)
    # The daemon itself, stopped while it starts up.
    add_test(NAME daemon_quits_at_start COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh sh ${CMAKE_CURRENT_SOURCE_DIR}/daemon-quits-at-start.sh ${APPGRID_TEST_DAEMON})
    set_tests_properties(daemon_quits_at_start PROPERTIES TIMEOUT 60)
    add_test(NAME test_plasmoidbus_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_plasmoidbus>)
    # The wrapper clears what an interrupted run left running.
    add_test(NAME run_with_activities_reaps COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities-reaps.sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh)
endif()

# The plasmoid's way to the daemon must never wait on it (D2): a fake daemon
# on a private bus.
ecm_add_test(test_standaloneclient.cpp LINK_LIBRARIES appgrid_core Qt6::Test)
if(APPGRID_DBUS_ACTIVATION)
    target_compile_definitions(test_standaloneclient PRIVATE APPGRID_DBUS_ACTIVATION)
endif()
if(DBUS_RUN_SESSION)
    add_test(NAME test_standaloneclient_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_standaloneclient>)
    # The daemon itself, replacing one that does not let go of its name.
    add_test(NAME daemon_replace_forwards COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh sh ${CMAKE_CURRENT_SOURCE_DIR}/daemon-replace-forwards.sh
                                                  ${APPGRID_TEST_DAEMON} $<TARGET_FILE:test_standaloneclient>)
    set_tests_properties(daemon_replace_forwards PROPERTIES TIMEOUT 60)
    # And one that does: it is asked to quit (review 2026-12-15, D3-OP).
    add_test(NAME daemon_replace_takes_over COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh sh ${CMAKE_CURRENT_SOURCE_DIR}/daemon-replace-takes-over.sh
                                                    ${APPGRID_TEST_DAEMON} $<TARGET_FILE:test_standaloneclient>)
    set_tests_properties(daemon_replace_takes_over PROPERTIES TIMEOUT 60)
endif()

# The scope settling and the cross-launcher reload need a session bus (and
# the scope kactivitymanagerd): the plain runs skip those cases.
if(DBUS_RUN_SESSION)
    foreach(_t test_activityscope test_launchstatestore test_plasmoidclient test_buspresence test_documentinfo)
        add_test(NAME ${_t}_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:${_t}>)
        set_tests_properties(${_t}_privatebus PROPERTIES TIMEOUT 120)
    endforeach()
endif()

# A favourites reorder through the real controller reaches appgridrc.
ecm_add_test(test_controllerpersist.cpp LINK_LIBRARIES appgrid_core Qt6::Test)
if(DBUS_RUN_SESSION)
    add_test(NAME test_controllerpersist_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_controllerpersist>)
    set_tests_properties(test_controllerpersist_privatebus PROPERTIES TIMEOUT 120)
endif()

ecm_add_test(test_appgridconfigbase.cpp LINK_LIBRARIES appgrid_core Qt6::Test)

# The upgrades from 1.9.x and from a 2.0 pre-release, end to end, against a
# real controller on a private bus.
ecm_add_test(test_upgrade.cpp LINK_LIBRARIES appgrid_core Plasma::Activities Qt6::Test)
if(DBUS_RUN_SESSION)
    add_test(NAME test_upgrade_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_upgrade>)
    set_tests_properties(test_upgrade_privatebus PROPERTIES TIMEOUT 120)
endif()

# A save says so on the session bus, and the settings follow it at once: on a
# private bus, under the same test home as the plain run.
if(DBUS_RUN_SESSION)
    add_test(NAME test_sharedsettings_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_sharedsettings>)
    set_tests_properties(test_sharedsettings_privatebus PROPERTIES TIMEOUT 120 RESOURCE_LOCK qttest-home)
endif()

# The favourites model against a real kactivitymanagerd: the wrapper gives it
# a private bus and a throwaway XDG home (the plain run skips).
# RunnerService's query timing queries KRunner (with no runner allowed):
# on a private bus all the same.
if(DBUS_RUN_SESSION)
    add_test(NAME test_runnerservice_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_runnerservice>)
    # Test mode too, under the same home: the same lock as the plain run.
    set_tests_properties(test_runnerservice_privatebus PROPERTIES TIMEOUT 120 RESOURCE_LOCK qttest-home)
endif()

# The usage views (used apps, frecency) against a real kactivitymanagerd.
find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Sql)
ecm_add_test(test_usageproviders.cpp LINK_LIBRARIES appgrid_core Plasma::Activities Plasma::ActivitiesStats Qt6::Sql Qt6::Test)
if(DBUS_RUN_SESSION)
    add_test(NAME test_usageproviders_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_usageproviders>)
    set_tests_properties(test_usageproviders_privatebus PROPERTIES TIMEOUT 120)
endif()
ecm_add_test(test_favoritesmodel.cpp LINK_LIBRARIES appgrid_core Plasma::Activities Plasma::ActivitiesStats Qt6::Test)
# Two launchers in two processes on one KActivities and appgridrc (#243):
# the test starts itself again as the other.
ecm_add_test(test_favoritesdrift.cpp LINK_LIBRARIES appgrid_core Plasma::ActivitiesStats Qt6::Test)
if(DBUS_RUN_SESSION)
    add_test(NAME test_favoritesdrift_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_favoritesdrift>)
    set_tests_properties(test_favoritesdrift_privatebus PROPERTIES TIMEOUT 180)
endif()
if(DBUS_RUN_SESSION)
    add_test(NAME test_favoritesmodel_privatebus COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/run-with-activities.sh $<TARGET_FILE:test_favoritesmodel>)
    set_tests_properties(test_favoritesmodel_privatebus PROPERTIES TIMEOUT 120)
endif()

# The daemon's command line and settings autosave, also daemon-only.
ecm_add_test(test_standaloneoptions.cpp
    ${CMAKE_SOURCE_DIR}/src/standalone/standaloneoptions.cpp
    ${CMAKE_SOURCE_DIR}/src/standalone/configautosave.cpp
    TEST_NAME test_standaloneoptions
    LINK_LIBRARIES appgrid_core KF6::I18n Qt6::Test)
target_include_directories(test_standaloneoptions PRIVATE ${CMAKE_SOURCE_DIR}/src/standalone)
# Its window's placement, daemon-only too.
ecm_add_test(test_windowconfigurator.cpp
    ${CMAKE_SOURCE_DIR}/src/standalone/windowconfigurator.cpp
    TEST_NAME test_windowconfigurator
    LINK_LIBRARIES appgrid_core LayerShellQt::Interface PW::KWorkspace Qt6::Test)
ecm_add_test(test_loginstart.cpp ${CMAKE_SOURCE_DIR}/src/standalone/loginstart.cpp
    TEST_NAME test_loginstart
    LINK_LIBRARIES appgrid_core KF6::CoreAddons Qt6::Gui Qt6::Test)
set_tests_properties(test_loginstart PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
ecm_add_test(test_hiddenwindowtrim.cpp
    ${CMAKE_SOURCE_DIR}/src/standalone/hiddenwindowtrim.cpp
    TEST_NAME test_hiddenwindowtrim
    LINK_LIBRARIES appgrid_core Qt6::Quick Qt6::Qml Qt6::Test)
ecm_add_test(test_iconshadow.cpp LINK_LIBRARIES appgrid_core Qt6::Quick Qt6::Test)

# --- clang-format check ---
# Mirrors the CI clang-format step so `ctest --preset ci` fails locally
# before CI does. Skipped when clang-format isn't on PATH (distro-package
# CI runners install it; user dev shells usually have it too).
find_program(CLANG_FORMAT_EXECUTABLE NAMES clang-format)
if(CLANG_FORMAT_EXECUTABLE)
    add_test(
        NAME format_check
        # Outside a git checkout (a release tarball) git lists nothing, which
        # passed without checking a file: fall back to the tree itself.
        # Paths go in as arguments, not quoted into the script: an apostrophe
        # in one broke it (review 2026-12-15, G17-SO).
        COMMAND bash -c
            "{ git ls-files 'src/*.cpp' 'src/*.h' 'tests/*.cpp' 'tests/*.h' 2>/dev/null | grep . \
             || find src tests \\( -name '*.cpp' -o -name '*.h' \\) -not -path '*/build*'; } \
             | xargs -r \"$1\" --dry-run -Werror"
            format_check ${CLANG_FORMAT_EXECUTABLE}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    )
endif()

# Issue #103: no QIcon::setThemeName in AppGrid's code. It sets a global
# override that keeps the process (plasmashell, for the widgets) from
# following an icon-theme change; follow KIconLoader::iconChanged instead.
# Not observable in a unit test, so a check of the source: it was a test in
# test_appmodel that read one file (review 2026-12-15, A9-SO). Comment
# lines do not count.
add_test(NAME no_icon_theme_override
    COMMAND bash -c "! grep -rnE --include='*.cpp' --include='*.h' --exclude-dir='build*' 'setThemeName *\\(' src | grep -vE ':[0-9]+: *(//|\\*)'"
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# The release notes are a version's CHANGELOG.md section: one released
# version's comes out whole, a prefix of it matches none (review
# 2026-12-15, G3-SO).
add_test(NAME release_notes_cut
    COMMAND sh ${CMAKE_SOURCE_DIR}/scripts/release-notes.sh 1.9.7 ${CMAKE_SOURCE_DIR}/CHANGELOG.md)
set_tests_properties(release_notes_cut PROPERTIES
    PASS_REGULAR_EXPRESSION "Keep an auto-hide panel hidden on Meta"
    FAIL_REGULAR_EXPRESSION "## \\[")
add_test(NAME release_notes_need_the_version
    COMMAND sh ${CMAKE_SOURCE_DIR}/scripts/release-notes.sh 1.9 ${CMAKE_SOURCE_DIR}/CHANGELOG.md)
set_tests_properties(release_notes_need_the_version PROPERTIES WILL_FAIL TRUE)

# The desktop entries AppGrid installs follow the Desktop Entry spec: the
# launcher's, the shortcut's and the autostart entry as configured (review
# 2026-12-15, G13-SO). CI installs desktop-file-utils.
find_program(DESKTOP_FILE_VALIDATE_EXECUTABLE NAMES desktop-file-validate)
if(DESKTOP_FILE_VALIDATE_EXECUTABLE)
    add_test(NAME desktop_entries_valid
        COMMAND ${DESKTOP_FILE_VALIDATE_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/dev.xarbit.appgrid.desktop
                ${CMAKE_SOURCE_DIR}/dev.xarbit.appgrid.kglobalaccel.desktop
                ${CMAKE_BINARY_DIR}/dev.xarbit.appgrid.autostart.desktop)
else()
    # A check left out says so: it vanished from the test count unseen
    # (review 2026-12-22, G9). The same for the ones below.
    message(STATUS "Test desktop_entries_valid not registered: desktop-file-validate not found")
endif()

# Both script checks below run on python3. Found before the first of them:
# found after it, a fresh configure (CI's) registered no qml_names_check,
# only a second one did (review 2026-12-14 second round, G1-DS = G1-GLM).
find_program(PYTHON3_EXECUTABLE NAMES python3)

# No QML name may resolve to nothing - a removed id, a typo - with only the
# i18n globals qmllint does not know let through (review 2026-12-14).
find_program(QMLLINT_EXECUTABLE NAMES qmllint qmllint6 HINTS "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}" /usr/lib/qt6/bin)
if(PYTHON3_EXECUTABLE AND QMLLINT_EXECUTABLE)
    add_test(NAME qml_names_check
        COMMAND ${PYTHON3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/check_qml_names.py ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/qml
                ${QMLLINT_EXECUTABLE} "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_QML}")
    set_tests_properties(qml_names_check PROPERTIES TIMEOUT 600)
else()
    message(STATUS "Test qml_names_check not registered: python3 or qmllint not found")
endif()

# The packaging recipes list what packaging/deps.toml gives each (review
# 2026-12-14, R2-DS (G)).
if(PYTHON3_EXECUTABLE)
    add_test(NAME deps_check COMMAND ${PYTHON3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/check_deps.py ${CMAKE_SOURCE_DIR})
    # No text dimmed below the contrast floor (review 2026-12-14 second
    # round, F15-DS).
    add_test(NAME text_contrast_check COMMAND ${PYTHON3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/check_text_contrast.py ${CMAKE_SOURCE_DIR})
    # Discover's release history: the metainfo lists the newest release
    # (review 2026-12-14 second round, G13-DS).
    add_test(NAME release_list_check COMMAND ${PYTHON3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/check_release_list.py ${CMAKE_SOURCE_DIR})
endif()

# Both applets load into one plasmashell: neither may register a QML module
# from a static initializer (the second registration aborts plasmashell).
find_program(NM_EXECUTABLE nm)
if(NM_EXECUTABLE AND TARGET dev.xarbit.appgrid.launcher AND TARGET dev.xarbit.appgrid.panel)
    # The shared core too: since it is a library of its own, a registration
    # in it would no longer show in the applets.
    add_test(NAME applets_register_no_static_qml_module
        COMMAND sh -c "! ${NM_EXECUTABLE} -CD \"$1\" \"$2\" \"$3\" | grep -q QQmlModuleRegistration" sh
                $<TARGET_FILE:dev.xarbit.appgrid.launcher> $<TARGET_FILE:dev.xarbit.appgrid.panel> $<TARGET_FILE:appgrid_core>)
else()
    message(STATUS "Test applets_register_no_static_qml_module not registered: nm or an applet target not found")
endif()

# X-Plasma-API-Minimum-Version is the plasmoid API (6.0 for all of Plasma 6),
# not the Plasma release: Plasma's widget explorer greys out an applet asking
# for a newer API ("Unsupported Widget"). The Plasma 6.8 floor lives in the
# build, the packages and the AppStream <requires>.
add_test(NAME applets_declare_the_plasma6_api
    COMMAND ${CMAKE_COMMAND}
        -DFILES=${CMAKE_SOURCE_DIR}/metadata.json.in|${CMAKE_SOURCE_DIR}/metadata-panel.json.in
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_plasma_api.cmake)

# --- Translated .desktop files and metainfo (msgfmt) ---
if(GETTEXT_MSGFMT_EXECUTABLE)
    add_test(NAME test_translated_files
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/translatedfiles/test.sh
            ${GETTEXT_MSGFMT_EXECUTABLE} ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}/translatedfiles)
else()
    message(STATUS "Test test_translated_files not registered: msgfmt not found")
endif()

# --- Universal installer (packaging/universal, Python) ---
find_package(Python3 3.11 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME test_universal_installer
        COMMAND ${Python3_EXECUTABLE} -m unittest -v tests/universal/test_installer.py
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
else()
    message(WARNING "Python 3.11 or newer not found: the universal installer's tests are skipped")
endif()

# --- QML tests (QtQuickTest) ---

find_package(Qt6 ${QT_MIN_VERSION} OPTIONAL_COMPONENTS QuickTest Quick Qml Widgets)

if(Qt6QuickTest_FOUND)
    # The tests load the components and JS libraries straight from package/
    # by relative path, so they always run against the shipped files.
    add_executable(tst_qml qml/main.cpp)
    # appgrid_teststubs: StubAppModel, the apps under the real category rows.
    target_link_libraries(tst_qml PRIVATE appgrid_teststubs appgrid_core Qt6::QuickTest Qt6::Quick Qt6::Qml Qt6::Widgets Qt6::Core KF6::I18n KF6::I18nQml)
    target_include_directories(tst_qml PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(tst_qml PRIVATE
        QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
    # The daemon's window bundle, as the daemon loads it (tst_StandaloneWindow).
    appgrid_add_standalone_qml(tst_qml)
    add_test(NAME tst_qml COMMAND tst_qml)
    # Headless wherever ctest runs (review 2026-12-13, E10-GLM); the language
    # is pinned for every test below.
    set_tests_properties(tst_qml PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # The settings window once more under Plasma's own style, where a scroll
    # bar takes room: binding loops through it show there only (review
    # 2026-12-22). Where the style is installed.
    find_file(APPGRID_DESKTOP_STYLE_QMLDIR qmldir PATHS "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_QML}/org/kde/desktop" NO_DEFAULT_PATH)
    if(APPGRID_DESKTOP_STYLE_QMLDIR)
        add_test(NAME tst_qml_settings_desktop_style COMMAND tst_qml -input ${CMAKE_CURRENT_SOURCE_DIR}/qml/tst_ConfigWindow.qml)
        set_tests_properties(tst_qml_settings_desktop_style PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=org.kde.desktop")
    else()
        message(STATUS "Test tst_qml_settings_desktop_style not registered: the org.kde.desktop style not found")
    endif()

    # A cell's gestures under real window input (QTest through the window
    # system), which the QML TestCase's mouse helpers do not reproduce.
    ecm_add_test(test_cellgestures.cpp LINK_LIBRARIES appgrid_core Qt6::Quick Qt6::Qml Qt6::Test)
    target_compile_definitions(test_cellgestures PRIVATE
        APPGRID_UI_DIR="${CMAKE_SOURCE_DIR}/package/contents/ui")
    # A settings list's handle under real window input: its cursor while dragged.
    ecm_add_test(test_reordergrip.cpp LINK_LIBRARIES Qt6::Quick Qt6::Qml Qt6::Test)
    target_compile_definitions(test_reordergrip PRIVATE
        APPGRID_UI_DIR="${CMAKE_SOURCE_DIR}/package/contents/ui")
    set_tests_properties(test_reordergrip PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
else()
    # Loud: the whole QML suite is gone (CI checks tst_qml is built; review
    # 2026-12-13, G18-DS).
    message(WARNING "Qt6QuickTest not found - the QML tests are not built")
endif()

# These tests switch QStandardPaths into test mode, so they share one home
# (~/.qttest: its applications directory and KSycoca cache). Run in parallel,
# one deleted or rewrote what another had just written, and they failed at
# random (review 2026-12-13, A15). One lock runs them one at a time; the rest
# stay parallel.
set_tests_properties(
    test_appidsmodels test_appmodel test_categoryrefresh test_launchservice test_launchstatestore test_menuwalk test_menuspec test_menustore test_menurebuild test_menurebuildexit test_menutreeedit
    test_newappstracker test_runnerservice test_sharedsettings test_systemactions
    PROPERTIES RESOURCE_LOCK qttest-home)
if(TEST test_updatechecker)
    set_tests_properties(test_updatechecker PROPERTIES RESOURCE_LOCK qttest-home)
endif()

# Every test in English whatever the machine's language: tests that compare a
# text compare the source string, not an installed translation (review
# 2026-12-13, E1). Modified, not set, so a test's own environment stays.
get_property(_appgrid_tests DIRECTORY PROPERTY TESTS)
set_property(TEST ${_appgrid_tests} APPEND PROPERTY ENVIRONMENT_MODIFICATION "LANGUAGE=set:en_US")
# Never the owner's desktop: a plain `ctest` drew windows on the live Wayland
# session, and the tests' KConfigWatchers, Notify writes and activity
# consumers reached the live session bus (review 2026-12-15, G2-SO, C3-OP).
# Offscreen, and a session bus that is not there; a test that needs a bus
# runs on its own private one (run-with-activities.sh sets its own address).
set_property(TEST ${_appgrid_tests} APPEND PROPERTY ENVIRONMENT_MODIFICATION
    "QT_QPA_PLATFORM=set:offscreen"
    "DBUS_SESSION_BUS_ADDRESS=set:unix:path=${CMAKE_CURRENT_BINARY_DIR}/no-session-bus")
# Name order follows the locale's collation (localeAwareCompare): the sort
# tests run under one, whatever the machine's (review 2026-12-14, B10-DS).
set_property(TEST test_sort test_search_ranking APPEND PROPERTY ENVIRONMENT_MODIFICATION "LC_ALL=set:C.UTF-8")
