# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# AppGrid Plasma 6 applet — Nix derivation.
#
# Called from the top-level flake.nix; can also be imported standalone
# via callPackage for users on classic Nix or third-party overlays.

{ lib
, stdenv
, cmake
, gettext
, kdePackages
}:

let
  # Derive the version from CMakeLists.txt so it always matches the
  # checked-out source — no separate bump needed in this file. The same
  # X.Y.Z rule as scripts/version.sh, which Nix cannot run at evaluation.
  cmakeContents = builtins.readFile ../../CMakeLists.txt;
  versionMatch = builtins.match
    ".*project\\(AppGrid VERSION ([0-9]+\\.[0-9]+\\.[0-9]+)[ )].*"
    cmakeContents;
  upstreamVersion = if versionMatch == null
    then throw "package.nix: could not parse VERSION from CMakeLists.txt"
    else builtins.head versionMatch;
in
stdenv.mkDerivation (finalAttrs: {
  pname = "plasma6-applet-appgrid";
  version = upstreamVersion;

  src = lib.cleanSource ../..;

  nativeBuildInputs = [
    cmake
    gettext
    # ECM + wrapQtAppsHook must come from kdePackages — the top-level
    # aliases were Qt5's and were removed from nixpkgs after Plasma 5 EOL.
    kdePackages.extra-cmake-modules
    kdePackages.wrapQtAppsHook
    kdePackages.kpackage
  ];

  buildInputs = with kdePackages; [
    qtbase
    qtdeclarative
    libplasma
    plasma-workspace
    plasma-activities
    plasma-activities-stats
    kpackage
    kio
    kservice
    ki18n
    kconfig
    kcoreaddons
    kwindowsystem
    kiconthemes
    krunner
    kirigami
    # QML the settings pages import: org.kde.kcmutils, and
    # org.kde.draganddrop and org.kde.kquickcontrols (kdeclarative). The
    # wrapper gives the daemon only its inputs' QML paths (review 2026-12-14
    # second round, G3-GLM).
    kcmutils
    kdeclarative
    layer-shell-qt
    # AppStream Qt6 bindings (kdePackages set, not the top-level attr).
    appstream-qt
  ];

  cmakeFlags = [
    "-DCMAKE_BUILD_TYPE=Release"
    "-DAPPGRID_VERSION_OVERRIDE=${finalAttrs.version}"
  ];

  meta = with lib; {
    description = "An application launcher for KDE Plasma that you arrange yourself";
    longDescription = ''
      AppGrid is a grid-style replacement for Kickoff and Kicker with
      unified search, KRunner integration, drag-and-drop favorites
      reordering, multi-select with bulk actions, and support for
      immutable distros via a user-local Universal Package.

      It ships the Plasma applets (add AppGrid through Plasma's "Add
      Widgets" dialog) and the `appgrid` launcher daemon they start,
      which can also be bound to a global shortcut.
    '';
    homepage = "https://appgrid.xarbit.dev";
    # The code GPL-2.0+, the icons CC0 (REUSE.toml).
    license = with licenses; [
      gpl2Plus
      cc0
    ];
    platforms = platforms.linux;
    mainProgram = "appgrid";
  };
})
