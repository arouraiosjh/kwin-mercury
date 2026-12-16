# Packaging

Native packages for the Mercury effect, so that the plugin is always built
against the KWin that is actually installed. Do not ship the prebuilt binary from
`dist/`: it only matches the KWin it was compiled with.

All four packages build from the same source archive - GitHub's own tarball of the
`v<version>` tag. The repository is `kwin-mercury`, so GitHub names the archive
and its top directory `kwin-mercury-<version>` even though the package is
`kwin-effect-mercury`:
`https://github.com/arouraiosjh/kwin-mercury/archive/refs/tags/v<version>/kwin-mercury-<version>.tar.gz`
- and install a single plugin module:

```
/usr/lib64/qt6/plugins/kwin/effects/plugins/mercury.so
```

(the exact directory follows Qt's plugin directory for the distribution).

## Arch Linux

```sh
cd packaging/arch
makepkg -g >> PKGBUILD   # fills in sha256sums from the pushed tag
makepkg -si
```

`sha256sums` ships as `SKIP` because the tag did not exist when the recipe was
written; AUR rejects that, so run `makepkg -g` once before submitting.

`PKGBUILD` builds with `-DCMAKE_INSTALL_LIBDIR=lib`, which is what Arch uses, and
installs the licence to `/usr/share/licenses/kwin-effect-mercury`.

## Fedora (COPR)

```sh
spectool -g -R kwin-effect-mercury.spec
rpmbuild -ba kwin-effect-mercury.spec
```

The spec uses `%cmake` / `%cmake_build` / `%cmake_install` and
`%{_kf6_plugindir}`, so it builds in mock and in COPR without changes.

## Debian / Ubuntu

The tarball is a native source package (`debian/source/format` is
`3.0 (native)`), so the `debian/` directory is expected at the root of the source
tree:

```sh
curl -LO https://github.com/arouraiosjh/kwin-mercury/archive/refs/tags/v4.0.0.tar.gz
tar xf v4.0.0.tar.gz
cd kwin-mercury-4.0.0
cp -r packaging/debian .
dpkg-buildpackage -b -us -uc
```

Verified: this produces `kwin-effect-mercury_4.0.0-1_amd64.deb` containing only
`usr/lib/<multiarch>/qt6/plugins/kwin/effects/plugins/mercury.so` plus the Debian
documentation files.

## NixOS

```nix
# flake.nix
{
  inputs.kwin-effect-mercury.url = "path:/path/to/this/repo";
  outputs = { self, nixpkgs, kwin-effect-mercury, ... }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs {
        inherit system;
        overlays = [ kwin-effect-mercury.overlays.default ];
      };
    in {
      nixosConfigurations.host = nixpkgs.lib.nixosSystem {
        inherit system;
        modules = [
          ./configuration.nix
          kwin-effect-mercury.nixosModules.default
        ];
      };
    };
}
```

Without flakes, add the overlay and the module by hand:

```nix
nixpkgs.overlays = [ (import /path/to/packaging/nix/overlay.nix) ];
imports = [ /path/to/packaging/nix/module.nix ];
```

The module only sets `QT_PLUGIN_PATH`; it does not patch the `kwin` package. If
the effect does not show up in System Settings, check the plugin directory and the
session environment:

```sh
nix-build packaging/nix/default.nix -I nixpkgs=channel:nixos-unstable
find result -name mercury.so
systemctl --user show-environment | grep QT_PLUGIN
```

## After installing

```sh
kwriteconfig6 --file kwinrc --group Plugins --key mercuryEnabled true
qdbus6 org.kde.KWin /KWin reconfigure
```

or enable it in System Settings -> Desktop Effects.
