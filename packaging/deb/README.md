# Debian / Ubuntu packaging

`debian/` here is not a complete source package on its own: `debian/changelog`
is deliberately not kept in the tree. It carries the version and the Ubuntu
series, which differ per upload, so the release workflow
(`.github/workflows/publish.yml`, job `launchpad`) writes it for each series
before building.

To build a package locally, do what that job does:

```sh
cp -r packaging/deb/debian debian
dch --create --package plasma-applet-appgrid \
    --newversion "$(grep -oP 'project\(AppGrid VERSION \K[0-9.]+' CMakeLists.txt)" \
    --distribution UNRELEASED "Local build."
dpkg-buildpackage -us -uc -b
```

`debian/rules` reads the upstream version back from that changelog entry.
