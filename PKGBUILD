# Maintainer: Jason Scurtu <code@xarbit.dev>
#
# Builds the working tree this file sits in (no source=; pkgver() reads the
# version from CMakeLists.txt), for local and development installs. Release +
# IPO are deliberate here. The packages published to users come from
# packaging/aur/PKGBUILD*.in, which follow Arch practice (CMAKE_BUILD_TYPE=None,
# makepkg.conf's flags); the dependency lists of all four are the same.
pkgname=plasma6-applets-appgrid
pkgver=2.0.0
pkgrel=1
pkgdesc="A modern application launcher for KDE Plasma"
arch=('x86_64')
url="https://appgrid.xarbit.dev"
license=('GPL-2.0-or-later' 'CC0-1.0') # the icons are CC0 (REUSE.toml); both are Arch common licenses
provides=('appgrid')
conflicts=('appgrid')
replaces=('appgrid')
options=('!debug' 'lto')
install='packaging/aur/plasma6-applets-appgrid.install'
depends=(
    'plasma-workspace>=6.8'
    'libplasma>=6.8'
    'qt6-base'
    'qt6-declarative'
    'layer-shell-qt'
    'kservice'
    'ki18n'
    'kio'
    'krunner'
    'kirigami'
    'kiconthemes'
    'ksvg'
    'kdeclarative'
    'kcoreaddons'
    'kconfig'
    'kcompletion'
    'kjobwidgets'
    'kwidgetsaddons'
    'kwindowsystem'
    'kcmutils'
    'plasma-activities'
    'plasma-activities-stats'
    'appstream-qt'
    'hicolor-icon-theme'
    'libx11'
    'libglvnd'
    'glibc'
    'libgcc'
    'libstdc++'
)
makedepends=(
    'cmake'
    'extra-cmake-modules'
    'gettext'
)
source=()

pkgver() {
    sh "$startdir/scripts/version.sh" "$startdir"
}

build() {
    cmake -B build -S "$startdir" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr \
        -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON
    cmake --build build -j$(nproc)
}

package() {
    DESTDIR="$pkgdir" cmake --install build
}
