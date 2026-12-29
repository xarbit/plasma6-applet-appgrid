<!--
SPDX-FileCopyrightText: 2026 AppGrid Contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Notes for AI coding agents

You are working on AppGrid, an application launcher for KDE Plasma, in
C++ and QML on Qt 6 and KDE Frameworks 6. Read
[CONTRIBUTING.md](CONTRIBUTING.md) first - its build, test, style and
"AI-assisted code" sections apply to you as they do to a person. This
file only adds what tools tend to get wrong.

## Where things are

| Path | What |
|---|---|
| `src/apps/` | the app model, filtering, sorting, search ranking, default apps |
| `src/search/` | KRunner results and the unified search |
| `src/menu/` | editing the application menu (menu file, `.directory` files, saved states) |
| `src/favorites/` | the favorites store: groups, files, web links |
| `src/usage/` | Recently Used and Most Used from KActivities |
| `src/state/` | settings, the config shared by all variants, the hand-over from 1.9 |
| `src/standalone/` | the `appgrid` daemon and the settings window process |
| `src/plugin/` | the two Plasma widgets, kept thin |
| `src/system/`, `src/core/`, `src/common/`, `src/ui/`, `src/dbus/` | system actions and update check, the controller, shared helpers, C++ for the UI, D-Bus interfaces |
| `package/contents/ui/` | the QML: `views/`, `widgets/`, `controllers/`, `config/` (settings pages), `js/` |
| `package/contents/config/main.xml` | every setting with its default |
| `tests/` | C++ tests; `tests/qml/` for the QML ones |
| `docs/` | how things work and why |

Before changing a part, read its doc: [architecture](docs/architecture.md),
[search](docs/search-pipeline.md), [usage](docs/usage.md),
[favorites](docs/favourites.md), [menu editing](docs/menu-editing.md),
[freedesktop specs](docs/freedesktop.md), [memory](docs/memory.md). They
record decisions; a change that goes against one needs a reason.

## Branches

- `main` is where development happens; new work goes there.
- `maintenance/<series>` branches take bug fixes for older releases only.
- Base your pull request on `main`, unless it belongs on a
  `maintenance/<series>` branch.
- Fixing a bug on `main`? Check whether the maintained `maintenance/<series>`
  branch has it too, and if so, provide the fix there as well, in its own
  pull request.
- Translations only go into `main`, never into a maintenance branch.

## Build and test

```sh
cmake --preset ci && cmake --build --preset ci
DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/bus LC_ALL=C \
  QT_QPA_PLATFORM=offscreen ctest --test-dir build-ci --output-on-failure
```

- Always set `QT_QPA_PLATFORM=offscreen` for tests and test binaries.
  Without it they open windows on the user's live desktop.
- CI runs the tests in the C locale; run them with `LC_ALL=C`, or a
  translated string or a locale-aware sort passes for you and fails there.
- Never touch the user's running session: no restarting plasmashell,
  no writing to the real config, favorites or activity database. Tests
  that need KActivities or KRunner run on a private bus
  (`tests/run-with-activities.sh`).
- A new test has to fail without the change it covers: break the code,
  watch the test fail, put the code back.

## Before a pull request

Run what CI runs, and fix it locally:

- `clang-format -i` on changed C++ files; `clang-tidy` and `cppcheck`
  clean (see CONTRIBUTING.md for the clang-tidy command)
- Qt 6's `qmllint` on changed QML (`/usr/lib/qt6/bin/qmllint`)
- `codespell --ignore-words-list='growin,te'`, `reuse lint`
- user-facing strings in `i18nd("dev.xarbit.appgrid", ...)`; after a
  string change, `bash scripts/Messages.sh --merge`

## Review before every commit

Review your own change before each commit, not just before the pull
request - with a different model than the one that wrote it where you can.
Go through the diff and check:

- **Style.** It follows CONTRIBUTING.md and the code around it: KDE
  idioms, Kirigami and Plasma components, `Kirigami.Units` for sizes,
  comments that say why.
- **Nothing duplicated.** Search for an existing helper, model or
  component before writing a new one, and use it. Two ways to do the same
  thing is a bug waiting to happen.
- **The right place.** Logic lives in C++, the UI in QML. Put the change
  in the module that owns it (see "Where things are"), not wherever it was
  quickest to reach. If no module fits, say so in the pull request
  instead of inventing one.
- **Complete.** Renames done everywhere, patterns finished across the
  boundary files, no stale comments or debug output left.
- **No dead code.** Remove what your change leaves unused - functions,
  includes, properties, QML components, settings - and don't leave code
  commented out. Git keeps the history.
- **Only what you meant.** No unrelated edits folded in, no APIs that
  don't exist, no code you didn't intend to change.
- **Tested.** The tests and checks above pass, and a new test fails
  without your change.

## Common tasks

- **Adding a setting:** add the entry to `package/contents/config/main.xml`,
  read it in `package/contents/ui/controllers/ConfigCache.qml`, and add it
  to `tests/qml/stubs/ConfigStub.qml`. `tests/test_configkeys.cpp` fails
  when one of them is missing.
- **Trying a QML change:** the QML is built into the `.so` and the
  `appgrid` binary, so rebuild first. `appgrid --replace` restarts the
  daemon with the new build; the Plasma widgets need plasmashell
  restarted. Both change the running session: do them only when the user
  asked for it, and otherwise leave them to the person whose session it is.
- **Adding a file:** start it with the SPDX header the other files have
  (`SPDX-FileCopyrightText` and `SPDX-License-Identifier`), or
  `reuse lint` fails. Files that can't carry one go in `REUSE.toml`.

## Pitfalls

Things that have bitten this project before:

- **No raw string literals (`R"(...)"`) in test files with `Q_OBJECT`.**
  Qt 6's moc silently skips the whole file, and its tests never run.
- **Nothing before `<?xml ...?>`** in XML files, not even a comment.
- **No apostrophes inside `bash -c '...'`** in CI workflows: the quote
  ends the script early, without an error.
- **Don't name a parameter like an accessor** (`setLimit(int limit)`
  with a `limit()` getter): CI's cppcheck flags it as shadowing.
- **Never write or sync a Plasma applet's `config()` in its
  constructor.** It resets the user's panel settings.
- **Don't read `KActivities::Consumer` at construction.** It returns
  placeholder activities until `serviceStatus()` is `Running`; acting on
  them wipes per-activity state.
- **No `qt_add_qml_module` on `appgrid_core`.** The types are registered
  at runtime (see `cmake/AppGridTargets.cmake`); a module registered from
  a static initializer crashed plasmashell.
- **KRunner tests run real runners** once a query is set: restrict them
  with `setAllowedRunners()` to a runner that doesn't exist, and use a
  private session bus.
- **Private buses:** export the `XDG_*_HOME` variables before
  `dbus-run-session`, not inside it, and stop the services it started
  afterwards. A leftover `kactivitymanagerd` has locked the real
  favorites database before.
- **Daemon smoke tests:** set `QT_FORCE_STDERR_LOGGING=1`, or Qt logs to
  the journal and stderr looks clean.
- **A setting missing from an old config takes the default.** No special
  cases that keep an old look for upgraders.
- **Kirigami: use the public Control API only**, never a style's
  internals such as `Chip.labelItem` - the union style doesn't have them.

## Conventions

- Commits: Conventional Commits (`fix(search): ...`), body wrapped at 72
  columns, explaining why. Reference issues as `Refs #N`, never
  `Closes #N`.
- Comments explain the why. No review IDs or tool names in code
  comments.
- Search: everything comes from the apps' own `.desktop` files. No
  hardcoded word, synonym or app-name lists, and no learned query memory.
- Plasma native: use what Plasma and Kirigami offer (theme, units,
  menus, animations) instead of working around it.
- Keep the change focused; finish the pattern you start (rename
  everywhere, remove dead code you leave behind).
- `CHANGELOG.md` is generated from the commits by `scripts/changelog.sh`.
  Don't edit it by hand; write a good commit message instead.
- Translations belong to the translators. Touch `po/` only through
  `bash scripts/Messages.sh --merge`; don't fill in, invent or "fix"
  translations.
- `main` is Wayland only and uses the newest Qt, KDE Frameworks and Plasma
  APIs it targets. No X11 code, no fallbacks or shims for older versions -
  the maintenance branches cover those.
- No new dependency without asking first. Use what Qt, KDE Frameworks and
  Plasma offer; a new library needs a reason and an entry in
  `packaging/deps.toml`.
- When you change how something behaves, update its doc in `docs/` in the
  same change.
- Say in the pull request that an AI tool helped, and which.
