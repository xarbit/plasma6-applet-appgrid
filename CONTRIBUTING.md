# Contributing

Thanks for considering a contribution. This document covers building from
source, the patch workflow, and the bits of style we care about.

## Build

Build deps: `packaging/deps.toml` lists every one, with its name for Arch,
Fedora and Debian. On Arch:

```sh
sudo pacman -S --needed $(python3 -c "import re, tomllib; t = tomllib.load(open('packaging/deps.toml', 'rb')); print(' '.join(re.split('[<>=]', c[k])[0] for c in t.values() for k in ('arch', 'arch-make') if k in c))")
```

Configure + build the plasmoid:

```sh
cmake --preset release      # see CMakePresets.json for other presets
cmake --build build
```

Install via `makepkg -si` from the bundled `PKGBUILD`, or to a user prefix:
configure with it, `cmake --preset release -DCMAKE_INSTALL_PREFIX=$HOME/.local`,
then `cmake --install build`. (A `--prefix` given only at install time moves
the relative paths but not the absolute ones a /usr configure fixes, such as
the autostart entry's `/etc/xdg/autostart`.) The
QML is compiled into the applet `.so` (no loose plasmoid package on disk), so a
rebuild is needed to pick up QML changes, and a restart of what runs it: the
`appgrid` daemon keeps its QML (`appgrid --replace`), plasmashell its applets.
Then in Plasma: *Add Widgets → AppGrid Launcher* (or *AppGrid Launcher Popup*).

## Run the tests

```sh
cmake --preset tests
cmake --build build-tests
QT_QPA_PLATFORM=offscreen ctest --test-dir build-tests
```

Tests cover the C++ models (search ranking, filter, sort, runner filter,
unified search, plugin helpers, …) and a QtQuickTest harness for the QML
controllers under `tests/qml/`. New behaviour should land with coverage.

- CI runs the tests in the C locale; run them with `LC_ALL=C` too, or a
  translated string or a locale-aware sort can pass here and fail there.
- Tests that need the session bus - kactivitymanagerd, KRunner, the
  daemon's and the widget's D-Bus surfaces - skip on their own and run
  again as `<name>_privatebus`: `tests/run-with-activities.sh` starts them
  on a private session bus with a throwaway home, so they never touch your
  session's launcher, favourites or usage (needs `dbus-run-session`).
- A new test should fail without the change it covers: break the code,
  watch it fail, put the code back.

### Before a release

`scripts/qa/` runs what the unit tests cannot, each in a KWin and on a
session bus of its own, never in your session:

- `sanitizers.sh` - every test under AddressSanitizer and UBSan (a build of
  its own; long).
- `daemon-scenarios.sh <appgrid>` - the daemon typed in, searched and walked
  through, its warnings counted.
- `settings-window.sh <appgrid>` - the settings window, every page at three
  sizes, its warnings counted (your widget style, Union or Breeze).
- `upgrade-from-1.9.sh` - a 1.9 panel layout upgraded by a real plasmashell,
  with the installed AppGrid: widget, settings, shortcut and position kept.
- `universal.sh <tarball>` - the universal package installed into a scratch
  home, both widgets, the daemon and the settings run from it (checked in
  /proc), then uninstalled with nothing left but the settings.

## Style

- C++: `clang-format -i` and `clang-tidy` are enforced by CI; the
  config files live at the repo root. Running `clang-format -i
  src/<file>` before pushing saves a CI round-trip.
- QML: `/usr/lib/qt6/bin/qmllint -I /usr/lib/qt6/qml package/contents/ui/<file>.qml`
  (the Qt 6 checker CI runs; a bare `qmllint` on PATH may be Qt 5's
  syntax-only one, which reports nothing). The config sits at
  `.qmllint.ini`.
- Comments: try to explain the *why* — the hidden constraint, the bug
  fix, the invariant — and skip restating *what* the code already
  says. Short over long; multi-paragraph docstrings on internal
  helpers usually aren't pulling their weight.
- Identifiers: descriptive names work best; underscores are reserved
  for private state-flag properties (`_snapHeight`, `_gridRevealed`).
- KDE-flavoured idioms: prefer Kirigami / PlasmaComponents over raw
  Qt Quick Controls where a themed equivalent exists, and try to use
  `Kirigami.Units` for sizing and spacing so the launcher scales with
  the user's theme.

## Commit messages

Conventional-Commits style — the CI changelog generator (`git-cliff`) groups
by type:

```
<type>(<scope>): <subject>

<body — wrap at 72 cols, explain the why>
```

Common types: `feat`, `fix`, `refactor`, `perf`, `docs`, `chore`,
`build`, `ci`, `polish`, `test`. Scope is the affected module (e.g.
`search`, `config`, `ui`, `packaging`). Issue references in the
subject (`fix(search): … (#151)`) when applicable.

## Pull requests

- Fork → branch → push → PR against `main` (stable bugs against
  `maintenance/<series>`).
- Try to keep PRs focused; unrelated cleanups tend to land more
  smoothly in their own PR.
- New behaviour and bug fixes come with a test that fails without them.
- CI gates the merge: clang-format, clang-tidy, codespell, qmllint,
  cppcheck, tests. Failures block — fix locally before pushing.
- User-facing strings should be wrapped in
  `i18nd("dev.xarbit.appgrid", …)` (or `i18ndc(...)` with a
  translator context).
- Pre-built packages, screenshots, and local-only notes are already
  gitignored (`*.pkg.tar.zst`, `notes/`, `result/`, …) — please keep
  it that way.

## Translations

AppGrid's texts live in one catalogue per language,
`po/<lang>/dev.xarbit.appgrid.po`, made from the template
`po/dev.xarbit.appgrid.pot`. No programming needed, and every
contributor is credited on the app's About page.

Translations go into `main` only, not into a `maintenance/<series>`
branch: base your pull request on `main`.

**Improve a language that is there**

1. Open `po/<lang>/dev.xarbit.appgrid.po` in a PO editor: Lokalize
   (KDE's own) or Poedit; a text editor works too.
2. Fill in the empty entries, and look at the ones marked *fuzzy*:
   their English changed, and the old translation is offered as a
   guess. AppGrid does not use it until you confirm it (remove the
   fuzzy mark).
3. Check the file, which catches a broken placeholder or a typo in
   the syntax:
   ```sh
   msgfmt --check -o /dev/null po/<lang>/dev.xarbit.appgrid.po
   ```
4. Open a pull request titled `po: Update <Language> translation`.

**Start a new language**

```sh
mkdir po/<lang>
msginit -i po/dev.xarbit.appgrid.pot -o po/<lang>/dev.xarbit.appgrid.po -l <lang>
```

`<lang>` is the language code, with the country where it matters:
`fr`, `pt_BR`, `zh_TW`. Then as above, titled
`po: Add <Language> translation`; the build picks the new folder up
by itself.

**Good to know**

- `%1`, `%2` … are filled in by AppGrid. Keep every one, in whatever
  order your language needs.
- The context next to a text says where it shows: `@action:button` is
  a button and wants a short word, `@info:tooltip` can be a sentence.
- Keep the `…` (one character) where the English has it: it means a
  dialog follows.
- Fill in every plural form; how many there are comes from the
  catalogue's `Plural-Forms` header.
- Leave the `.pot` and the English alone: they are made from the code
  (`scripts/Messages.sh`). An English text that is wrong or unclear is
  worth an issue.

**See it in AppGrid**

Build and install as above, then start the launcher in your language,
in place of the one running:

```sh
LANGUAGE=<lang> appgrid --replace
```

**Releases**

Before a release the texts freeze, and translators get a few weeks
with them; the dates are in the release's tracking issue. Languages
nobody looks after may be translated with AI for a release: a person
checking them, even a few strings, is very welcome.

## Reporting bugs / requesting features

Please use the issue templates under
[`.github/ISSUE_TEMPLATE/`](.github/ISSUE_TEMPLATE/). They prompt for
the things triage almost always needs — AppGrid version (Settings →
About, in 1.9 `i:` in the search bar), Plasma version, distro, install method, and reproducer
steps. Triage labels follow `bug`, `enhancement`, `upstream-limitation`,
`regression`, `needs-info`.

## AI-assisted code

AI-assisted contributions are welcome — any assistant, commercial,
open, or local. AI is here, and it isn't going anywhere.

To be straight about it: I work in the field and use AI at work and
on personal projects. I don't trust the output, and I'd suggest
you don't either. It's a tool — a very helpful one — and like any
tool it can be used well or poorly. Just be honest about where it
helped.

The same goes for AppGrid itself: it is written with AI help, from
several Claude models, Mistral, GLM and DeepSeek. Our reviews run with
more than one of them, because one model's blind spot is often
another's find. None of that replaces the checks below or a person
reading the change.

We don't vibe-code here — the usual software-engineering practices
still apply. The bar for an AI-assisted patch is the same as for any
other patch:

- **Understand it.** If you can't walk a reviewer through why each
  non-trivial line is there, please take another pass before sending
  it. "The model wrote it" isn't enough on its own.
- **See it through.** Finish what you start — loose ends are easy
  to miss in a review. When you decouple, finish the pattern across
  the boundary files; when you rename, rename everywhere; when you
  refactor or remove, sweep for dead code (unused includes, orphan
  helpers, comments referring to what you just deleted).
- **Test it.** New behaviour should ship with coverage. CI runs
  clang-format, clang-tidy, codespell, cppcheck, qmllint, ctest and
  the QtQuickTest harness — running the same set locally saves a
  CI round-trip:
  ```sh
  cmake --preset ci && cmake --build --preset ci
  # clang-tidy: strip the gcc-only flags clang doesn't grok (a gcc
  # build adds both; CI builds with clang), then run
  sed -i -e 's/-mno-direct-extern-access//g' -e 's/-Wlogical-op//g' build-ci/compile_commands.json
  run-clang-tidy -p build-ci -quiet -warnings-as-errors='*' 'src/.*\.cpp'
  ctest --preset ci
  ```
- **Follow the style above.** KDE idioms, comments that explain the
  *why* and stay current, named properties over magic numbers, no
  dead or stale code.
- **Have another model review it.** When you review your own change,
  use a different model than the one that helped write it, and more
  than one where you can. Models tend to agree with themselves; a
  second one catches what the first was sure about.
- **Skim the diff before sending it.** Models sometimes invent APIs,
  leave debug prints, fold in unrelated edits, or quietly tweak code
  you didn't intend to change. Easier to catch yourself than in a
  review.

The same goes for translations: a machine translation is a fine start,
but please read it through in your language before you send it, and say
in the pull request that a tool helped.

Tools are great when they help. Either way, the patch carries your
name. As the project grows we're trying to keep the codebase coherent
and the patterns clean — your care helps a lot.

## License

By contributing you agree your changes are licensed under GPL-2.0-or-later,
matching the project license.
