# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Standalone Nix flake. Lives at the repo root so it resolves as
# `github:xarbit/plasma6-applet-appgrid` without `?dir=`; the derivation
# sits at `packaging/nix/package.nix`. Install/usage: packaging/nix/README.md.

{
  description = "AppGrid — grid application launcher for KDE Plasma 6";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    {
      # System-independent overlay so downstream flakes get `pkgs.appgrid`.
      overlays.default = final: _prev: {
        appgrid = final.callPackage ./packaging/nix/package.nix { };
      };
    }
    // flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = import nixpkgs { inherit system; };
        appgrid = pkgs.callPackage ./packaging/nix/package.nix { };
      in {
        packages.default = appgrid;
        packages.appgrid = appgrid;

        # Qt tests need an offscreen platform — CI builders have no display.
        # The tests are not wrapped like an installed program, so give them
        # the QML modules of the dependency closure (QtTest's TestCase needs
        # QtQuick.Window, the widgets need Kirigami and Plasma) and a
        # writable HOME for the KSycoca and XDG fixtures (the sandbox HOME
        # is /homeless-shelter).
        checks.default = appgrid.overrideAttrs (old: {
          doCheck = true;
          cmakeFlags = (old.cmakeFlags or [ ]) ++ [ "-DBUILD_TESTING=ON" ];
          preCheck = ''
            export QT_QPA_PLATFORM=offscreen
            export HOME=$TMPDIR
            export XDG_RUNTIME_DIR=$TMPDIR/xdg-runtime
            mkdir -p -m 700 $XDG_RUNTIME_DIR
            # Every output of the inputs, then what they propagate, as the
            # setup hooks do: kirigami is a wrapper that only propagates
            # its outputs.
            seen=":"
            qtPaths() {
              case "$seen" in *":$1:"*) return ;; esac
              seen="$seen$1:"
              [ -d "$1/lib/qt-6/qml" ] && QML_IMPORT_PATH="$QML_IMPORT_PATH:$1/lib/qt-6/qml"
              [ -d "$1/lib/qt-6/plugins" ] && QT_PLUGIN_PATH="$QT_PLUGIN_PATH:$1/lib/qt-6/plugins"
              if [ -f "$1/nix-support/propagated-build-inputs" ]; then
                for dep in $(cat "$1/nix-support/propagated-build-inputs"); do qtPaths "$dep"; done
              fi
            }
            for dep in ${toString (pkgs.lib.concatMap (d: d.all or [ d ])
                (pkgs.lib.closePropagation old.buildInputs))}; do
              qtPaths "$dep"
            done
            # No leading colon: Qt reads ":/nix/..." as a resource path.
            export QML_IMPORT_PATH=$(printf %s "$QML_IMPORT_PATH" | sed "s/^://")
            export QT_PLUGIN_PATH=$(printf %s "$QT_PLUGIN_PATH" | sed "s/^://")
          '';
        });

        devShells.default = pkgs.mkShell {
          inputsFrom = [ appgrid ];
        };
      });
}
