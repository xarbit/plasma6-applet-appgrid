<p align="center">
  <img src="images/appgrid-logo.svg" alt="" width="96" />
</p>

<h1 align="center">AppGrid</h1>

<p align="center"><b>An application launcher for KDE Plasma that you arrange yourself</b></p>

<p align="center">
  <img src="images/badges/plasma.svg" alt="KDE Plasma 6.8+" />
  <img src="images/badges/license.svg" alt="License: GPL-2.0-or-later" />
  <img src="https://badgen.net/github/release/xarbit/plasma6-applet-appgrid" alt="Latest release" />
  <a href="https://github.com/xarbit/plasma6-applet-appgrid/actions/workflows/build.yml"><img src="https://github.com/xarbit/plasma6-applet-appgrid/actions/workflows/build.yml/badge.svg?branch=main" alt="Build" /></a>
  <img src="https://raw.githubusercontent.com/xarbit/plasma6-applet-appgrid/badges/downloads.svg" alt="GitHub downloads" />
  <a href="https://www.bestpractices.dev/projects/18884"><img src="https://www.bestpractices.dev/projects/18884/badge" alt="OpenSSF Best Practices" /></a>
  <a href="https://scorecard.dev/viewer/?uri=github.com/xarbit/plasma6-applet-appgrid"><img src="https://raw.githubusercontent.com/xarbit/plasma6-applet-appgrid/badges/scorecard.svg" alt="OpenSSF Scorecard" /></a>
</p>

<p align="center">
  <a href="#install"><b>Install</b></a> (Plasma 6.8+, Wayland; 1.9.x for older) · <a href="https://appgrid.xarbit.dev">Website</a> · <a href="https://appgrid.xarbit.dev/docs/">Documentation</a>
</p>

<p align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/dark/hero.webp">
  <img src="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/light/hero.webp" alt="AppGrid on a Plasma desktop: in the middle, on the panel and compact" width="860">
</picture>
</p>

**Use it your way.** In the middle of the screen, as a popup from the panel, or as a search bar that opens up when you type: pick whichever suits the way you work. Replace your launcher widget with it, and the <kbd>Meta</kbd> key opens AppGrid. Plasma already comes with Kickoff, Kicker and Application Dashboard, and they are good launchers. AppGrid is one more choice next to them, for those who want to arrange their launcher themselves.

**Why AppGrid?** I started with Linux on KDE, back in the 3.x days. I've hopped between many desktops and systems since, but my heart has always been with KDE. Back when KDE 4 started, I followed the KDE Raptor menu project closely, a new launcher planned for KDE 4: it had good ideas, and I was curious what they would come up with. Sadly it never saw the light of day. What I wanted most from my desktop was a different way to start my apps. I've never been a fan of clicking through nested menus to find one, or of crowding my favorites into a taskbar or onto the desktop. Today I realize what I wanted was something in the middle of the screen, where my eyes already are: easy to use, simple but nice to look at, with all my apps easy to access and a search that knows what I want to start after just a few keys.

So in March 2026 I built one for myself, as a small side project: 1.0.0 was a proof of concept, basic and pragmatic. I didn't expect anyone else to use it: it was made to solve my own problems. Then people did and told me what they needed, and I learned how complex a good launcher is.

The upcoming AppGrid 2.0 is what grew out of that: the idea thought through again, with what you asked for built in, while still keeping its identity: simple.

**Make it yours.** Put the search bar, the category tabs and the action bar above or below the apps, in any order, or the actions next to the search. Choose the icon size, the grid size and which rows are shown. Every change shows in a live preview as you make it.

<table>
<tr>
<td width="50%">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/dark/window/launcher-01-all-apps.png">
  <img src="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/light/window/launcher-01-all-apps.png" alt="The launcher as it comes" width="100%">
</picture><br>
<b>Out of the box</b><br>
The search on top, the category tabs below it, the actions beside the search.

</td>
<td width="50%">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/dark/layouts.webp">
  <img src="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/light/layouts.webp" alt="The same launcher in six layouts of its bars" width="100%">
</picture><br>
<b>Your layout</b><br>
36 ways to arrange the search, category and action bars: above the grid, below it, or some of each.

</td>
</tr>
<tr>
<td width="50%">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/dark/clips/menu.webp">
  <img src="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/light/clips/menu.webp" alt="Edit the menu in the launcher" width="100%">
</picture><br>
<b>Edit the menu in the launcher</b><br>
Move, rename and group apps and categories.

</td>
<td width="50%">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/dark/clips/folders.webp">
  <img src="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/light/clips/folders.webp" alt="Favorites with folders" width="100%">
</picture><br>
<b>Favorites in groups</b><br>
Drag apps in and out.

</td>
</tr>
<tr>
<td width="50%">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/dark/arrangements.webp">
  <img src="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/light/arrangements.webp" alt="The same apps as one grid, in sections by category, and in groups" width="100%">
</picture><br>
<b>Grid, sections or groups</b><br>
One grid, sections by category, or your own groups.

</td>
<td width="50%">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/dark/clips/search.webp">
  <img src="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/light/clips/search.webp" alt="Search beyond apps" width="100%">
</picture><br>
<b>Search beyond apps</b><br>
Files, settings, calculations and more, with completion as you type.

</td>
</tr>
<tr>
<td width="50%">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/dark/window/launcher-08-context-menu.png">
  <img src="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/light/window/launcher-08-context-menu.png" alt="Everything at a right-click" width="100%">
</picture><br>
<b>Everything at a right-click</b><br>
Pin to Task Manager, add to the desktop, hide, or act on several apps at once.

</td>
<td width="50%">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/dark/settings.webp">
  <img src="https://raw.githubusercontent.com/xarbit/appgrid.xarbit.dev/main/src/assets/screenshots/2.0/light/settings.webp" alt="The settings: appearance, actions, favorites, optional features, search and hidden apps" width="100%">
</picture><br>
<b>Settings with a live preview</b><br>
Where you change the look, a preview shows it as you go.

</td>
</tr>
</table>

---

## Install

> [!NOTE]
> AppGrid 2.x requires Plasma 6.8 or newer, on Wayland only. On older Plasma or on X11, use AppGrid 1.9.x.

Packages from the AppGrid project, built from this repository by its CI:

| Distro | Command |
|---|---|
| <img src="images/badges/arch.svg" alt="Arch Linux and derivatives (AUR)"> | `yay -S plasma6-applets-appgrid` |
| <img src="images/badges/ubuntu.svg" alt="Ubuntu (Launchpad PPA)"> | AppGrid 1.9.x for now. 2.0 needs Plasma 6.8, which no Ubuntu release ships yet. `sudo add-apt-repository ppa:xarbit/plasma-applet-appgrid && sudo apt install plasma-applet-appgrid` |
| <img src="images/badges/fedora.svg" alt="Fedora (Copr)"> | `sudo dnf copr enable scujas/plasma-applet-appgrid && sudo dnf install plasma-applet-appgrid` |
| <img src="images/badges/universal.svg" alt="Immutable distros (universal package)"> <br><sub>KDE Linux, Kinoite, Bazzite, Aurora, Kalpa</sub> | Universal `~/.local/` tarball — see [INSTALL.TXT](packaging/universal/INSTALL.TXT) |
| <img src="images/badges/nixos.svg" alt="Nix and NixOS (flake)"> | Flake — see [packaging/nix/README.md](packaging/nix/README.md) |

<a href="https://repology.org/project/plasma-appgrid/versions"><img src="https://repology.org/badge/tiny-repos/plasma-appgrid.svg" alt="Packaged in this many repositories (Repology)" /></a> Packaged by distributions and the community: see [Repology](https://repology.org/project/plasma-appgrid/versions).

After the first install, log out and back in (or restart plasmashell) so Plasma finds the widgets. Then right-click the panel launcher → **Show Alternatives** → **AppGrid Launcher** (or **AppGrid Launcher Popup**).

> [!TIP]
> Upgrading from 1.x keeps your favorites, folders, hidden apps and settings.

Full per-distro guide with download links, checksums, and step-by-step terminal commands: **[appgrid.xarbit.dev/#install](https://appgrid.xarbit.dev/#install)**.

<details>
<summary><b>Community packages</b>: openSUSE, Gentoo, Fedora (Terra)</summary>

Thanks to the people who package AppGrid for these distros! Their packages are built and maintained by them, **not** by the AppGrid project, so I can't vouch for what they ship. Please report packaging problems to the linked package, not here.

| Distro | Source | Maintainer |
|---|---|---|
| **openSUSE** | [OBS package](https://build.opensuse.org/package/show/home:JMarcosHP01/plasma6-applet-appgrid) | [@JMarcosHP01](https://github.com/JMarcosHP01) |
| **Gentoo** | [Overlay](https://github.com/mnalmahmud/mnalmahmud-overlay) | [@mnalmahmud](https://github.com/mnalmahmud) |
| **Fedora** (Terra) | [Terra package](https://github.com/terrapkg/packages/blob/frawhide/anda/desktops/kde/plasma6-applet-appgrid/plasma6-applet-appgrid.spec) | [@hilltty](https://github.com/hilltty) |

If you maintain an AppGrid package for a distro not listed here, open an issue and we will add you.

</details>

<details>
<summary><b>Build from source</b></summary>

Requires Plasma 6.8+ (Wayland) and the KDE Frameworks 6 development headers; for older Plasma 6 releases, use AppGrid 1.9.x — see [`PKGBUILD`](PKGBUILD) for the Arch list, or [`packaging/`](packaging/) for the Fedora spec and Ubuntu `debian/` packaging.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j$(nproc)
sudo cmake --install build
systemctl --user restart plasma-plasmashell.service   # without systemd: kquitapp6 plasmashell && kstart plasmashell
```

Arch users can build a proper pacman package with `makepkg -sf` and install via `sudo pacman -U plasma6-applets-appgrid-*.pkg.tar.zst`.

</details>

---

## Documentation

Full docs live on the website: **[appgrid.xarbit.dev/docs](https://appgrid.xarbit.dev/docs/)**.

<details>
<summary>Everything in the docs</summary>

- **[Build from source](https://appgrid.xarbit.dev/docs/#build-from-source)** + **[Dependencies (per distro)](https://appgrid.xarbit.dev/docs/#dependencies-per-distro)** + **[CMake build options](https://appgrid.xarbit.dev/docs/#cmake-build-options)**
- **[Configuration reference](https://appgrid.xarbit.dev/docs/#configuration-reference)** — every setting with default + effect
- **[Plasmoid variants & IDs](https://appgrid.xarbit.dev/docs/#plasmoid-variants--ids)** · **[Favorites storage](https://appgrid.xarbit.dev/docs/#favorites-storage)** · **[Universal package internals](https://appgrid.xarbit.dev/docs/#universal-package-internals)** · **[Update checker internals](https://appgrid.xarbit.dev/docs/#update-checker--technical)** · **[Versioning scheme](https://appgrid.xarbit.dev/docs/#versioning-scheme)**
- **[State file locations](https://appgrid.xarbit.dev/docs/#state-file-locations)** · **[Running the test suite](https://appgrid.xarbit.dev/docs/#running-the-test-suite)** · **[Translations workflow](https://appgrid.xarbit.dev/docs/#translations)**
- **[Help & troubleshooting](https://appgrid.xarbit.dev/docs/#help--troubleshooting)** — 1.7.x upgrade, distro ↔ universal switching, logs / debugging, bug-reporting
- **[Troubleshooting in depth](docs/troubleshooting.md)** — Recently Used or Most Used standing still (KActivities), favorites not kept, the launcher not opening, more detail in the log
- **[Command line and shortcuts](docs/command-line.md)** — `appgrid`, `--compact`, `--configure`, and the shortcuts for the launcher and its search bar

</details>

---

## Contributing

Every contributor, whether code or a translation, is credited on the app's About page.

- **Questions & ideas** — [Discussions](https://github.com/xarbit/plasma6-applet-appgrid/discussions)
- **Bugs** — [open an issue](https://github.com/xarbit/plasma6-applet-appgrid/issues) with steps to reproduce and your Plasma version (AppGrid's settings → About → *Copy* gives your system info)
- **Translations** — `.po` files live in [`po/`](po/); add or improve a language and open a PR
- **Security** — please report privately, see [SECURITY.md](SECURITY.md)
- **Code** — fork, branch, PR, as [CONTRIBUTING.md](CONTRIBUTING.md) describes. Keep changes focused; test against both AppGrid Launcher and AppGrid Launcher Popup

We follow the [KDE Community Code of Conduct](https://kde.org/code-of-conduct/).

**Is this AI slop?** Fair question these days. Yes, I use AI tools while building AppGrid. Without them, a project of this size and pace wouldn't be possible for a single developer - and with everything else going on in life, I probably wouldn't have started it at all. But I wouldn't call it slop. I review and decide every change, and nothing lands without passing over a hundred test suites and the same checks [CONTRIBUTING.md](CONTRIBUTING.md#ai-assisted-code) asks of any contributor. A new test has to fail without the change it covers. And AppGrid isn't just me and a tool: people report bugs, test release candidates, send code and translate it into their languages - you'll find them in the [contributors](#contributors) below and on the About page in the app. Slop doesn't come with all that, or with a maintainer who cares about the structure of the code, its quality and the process, and argues about every change that wants to come in :) Try it and judge for yourself - and if you still think it is, that's fine too.

---

## Contributors

Thanks to everyone who helped make AppGrid, with code, translations, packaging, testing and ideas.

<a href="https://github.com/xarbit/plasma6-applet-appgrid/graphs/contributors">
  <img src="https://contrib.rocks/image?repo=xarbit/plasma6-applet-appgrid" alt="AppGrid's contributors" />
</a>

---

## Acknowledgments

AppGrid stands on the work of the KDE community.

**Built with KDE Frameworks 6 & Plasma** — KGlobalAccel, KRunner, KIO, KIconThemes, KCoreAddons, KWindowSystem, Plasma::Applet/PlasmaQuick, PlasmaActivities, LayerShellQt. Without these, none of this exists.

**Inspired by launchers everywhere.** The good ideas of other desktops and systems, plus ideas of its own, made for Plasma and shaped by its community: quick to search, pleasant to look at, and yours to arrange.

Thanks to the Plasma team, the Frameworks maintainers, and every contributor whose work AppGrid builds on.

---

## Star history

If AppGrid makes your day a little easier, a star helps others find it.

<a href="https://star-history.com/#xarbit/plasma6-applet-appgrid&Date">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://api.star-history.com/svg?repos=xarbit/plasma6-applet-appgrid&type=Date&theme=dark">
    <img src="https://api.star-history.com/svg?repos=xarbit/plasma6-applet-appgrid&type=Date" alt="AppGrid's GitHub stars over time" width="600">
  </picture>
</a>

---

## License

[GPL-2.0-or-later](https://spdx.org/licenses/GPL-2.0-or-later.html); the icons [CC0-1.0](https://spdx.org/licenses/CC0-1.0.html) (see [REUSE.toml](REUSE.toml)).

---

<p align="center">
  <img src="images/appgrid-logo.svg" alt="" width="40"><br>
  <sub>Made for KDE Plasma, by the AppGrid community</sub><br>
  <sub>AppGrid is an independent, unofficial project. It is not made, supported or endorsed by KDE. Names such as KDE and Plasma only say what AppGrid works with. KDE® is a registered trademark of KDE e.V.</sub>
</p>
