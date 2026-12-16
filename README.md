

https://github.com/user-attachments/assets/eca63850-a34d-406a-8126-bc137da2ce17

# Mercury — a liquid-metal minimize effect for KWin 6

When a window is minimized it melts: the top edge sags, the slab is folded onto a
disc, and the result is a bead of liquid metal that drops into the window's task
manager icon. Restoring the window plays the same thing backwards.

It is a native C++ KWin effect (`OffscreenEffect` + custom GLSL shader), not a
JavaScript effect, so it runs entirely inside the compositor's paint loop.

![preview](docs/preview-mercury.png)

## Features

- The window **melts**: the top edge drops faster than the bottom one while the
  sides bulge, and the whole slab is folded onto a disc with a Shirley-Chiu
  square-to-disc mapping, so the rectangle turns into a round bead without
  folding its interior.
- While the bead is still attached it stretches vertically into a teardrop, then
  it lets go and falls into the icon while surface tension shrinks it.
- The bead is shaded as a **sphere of liquid metal**: a hard horizon, a reflected
  ceiling light in the top half, the light strip of the panel below in the
  underside, a hot spot, a hard specular dot and a Fresnel rim. The window's own
  colours bleed into the chrome, so the bead still looks like the window it came
  from.
- The shader rebuilds the same deformation the vertex mesh applies
  (`meltPosition()`), which tells it where each fragment lands on screen. That is
  what lets the bead be shaded as a sphere while the rest of the window is still a
  window, and what makes the metal spread outwards from the bead.
- The drop is aimed at the gap **just above** the icon published by the task
  manager (`EffectWindow::iconGeometry()`), not at its centre. If the icon
  geometry is not published, the effect falls back to the nearest panel (half a
  panel height above it), then to the bottom of the work area.
- The reverse animation plays on unminimize; toggling minimize/unminimize
  mid-animation reverses it smoothly.
- If the shader cannot be compiled, the effect logs a warning and falls back to a
  plain fade instead of leaving the window stuck.

## Requirements

- KDE Plasma 6 / KWin 6.3 or newer (developed against 6.3.6)
- Qt 6.7+
- KDE Frameworks 6.0+ (`CoreAddons`, `Config`)
- Extra CMake Modules (ECM) 6.0+
- KWin development headers (`kwin-dev` on Debian/Ubuntu, `kwin-devel` on Fedora,
  `kwin` on Arch)
- A C++20 compiler and CMake 3.16+

KWin 6.7 changed the pre-paint effect hooks (`RenderView` instead of
`presentTime`) and removed `GLShader::isValid()`. CMake detects the installed
KWin version and compiles the matching variant, so the same source builds against
6.3 up to the current releases. A plugin binary is only loadable by the KWin
version it was built against, so always build on the target machine.

The effect needs the OpenGL compositing backend; it is not available with the
QPainter backend (KWin will report it as unsupported).

## Build and install

```sh
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

The plugin is installed as `kwin/effects/plugins/mercury.so` inside the Qt 6
plugin directory. `KDE_INSTALL_USE_QT_SYS_PATHS` is honoured, so on multiarch
distributions it ends up in e.g.
`/usr/lib/x86_64-linux-gnu/qt6/plugins/kwin/effects/plugins/mercury.so`.

Restart the compositor after installing, or just log out and back in:

```sh
kwin_wayland --replace &   # Wayland session
# or, on X11:
kwin_x11 --replace &
```

## Enable

System Settings -> Desktop Effects -> **Mercury** (Window Open/Close Animation).

Or from a terminal:

```sh
kwriteconfig6 --file kwinrc --group Plugins --key mercuryEnabled true
qdbus6 org.kde.KWin /KWin reconfigure     # Plasma 6
```

The effect is in the `toplevel-open-close-animation` exclusive category, the same
one as **Scale**, so enabling Mercury automatically disables Scale and any other
minimize-animation effect.

The effect ships disabled by default (`"EnabledByDefault": false` in
`src/metadata_mercury.json`). Set it to `true` if you want it enabled as soon as
it is installed.

## Configuration

Settings live in `~/.config/kwinrc`, group `[Effect-mercury]`. They are read when
the effect is (re)configured, so run `qdbus6 org.kde.KWin /KWin reconfigure` after
editing.

```ini
[Effect-mercury]
Duration=520
Stretch=1.0
Shine=0.9
BeadSize=0.55
```

| Key        | Default | Range      | Meaning |
| ---------- | ------- | ---------- | ------- |
| `Duration` | `520`   | 1–10000 ms | Animation length, scaled by the global animation speed. |
| `Stretch`  | `1.0`   | 0.0–1.0    | How far the bead travels towards the icon. `0` keeps it under the window. |
| `Shine`    | `0.9`   | 0.0–3.0    | Strength of the specular highlights. |
| `BeadSize` | `0.55`  | 0.05–1.0   | Radius of the bead, relative to the shorter side of the window. |

## How it works

1. `MercuryEffect` derives from `KWin::OffscreenEffect`. On a minimize/unminimize
   it calls `redirect(window)`, which makes KWin paint the window (frame,
   decoration and shadow) into an offscreen texture instead of directly to the
   screen, and keeps it visible with an `EffectWindowVisibleRef` even while it is
   minimized.
2. A `KWin::TimeLine` drives the animation; `prePaintWindow()` advances it with
   the frame delta and `postPaintScreen()` unredirects the window when it is done.
   Interrupting the animation reverses the timeline instead of restarting it.
3. `apply()` receives the offscreen quad and replaces it with a 32x32 vertex mesh
   deformed into the bead (`buildDroplet()`). Each grid point is interpolated
   between its melted position and its position on the disc by `merge`, stretched
   vertically by `neck` while the drop is still attached, and pushed radially by
   `dropState()`, which walks the centre of the bead from the window towards the
   icon and shrinks the radius as it falls.
4. Because the effect asks for `PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS`, KWin
   paints the screen with the generic path, which hands each window an infinite
   paint region, so the bead may extend outside the window's own geometry without
   being clipped.
5. The fragment shader (`src/mercury_shader.h`) receives the bead centre, radius,
   `melt`, `merge` and `neck`, rebuilds the deformation with `meltPosition()` and
   shades whatever falls inside the bead as a sphere. The result stays
   premultiplied so KWin's blending works unchanged.
6. The shader uses KWin's `saturation.glsl` and `colormanagement.glsl` includes and
   the `MapTexture | Modulate | AdjustSaturation | TransformColorspace` traits, so
   window opacity, saturation and colour management keep working during the
   animation. Both GLSL 1.40 (desktop GL) and GLSL ES 3.00 are supported.

## Portability

The effect is an ordinary KWin plugin module, so **any distribution that ships
Plasma 6 can build it from source**. What it needs:

| Distribution | Install the build dependencies with |
| ------------ | ----------------------------------- |
| Arch / Manjaro / EndeavourOS | `pacman -S --needed base-devel cmake kwin qt6-base extra-cmake-modules kcoreaddons kconfig` |
| Fedora / Nobara | `dnf install cmake gcc-c++ kwin-devel qt6-qtbase-devel extra-cmake-modules kf6-kcoreaddons-devel kf6-kconfig-devel` |
| openSUSE Tumbleweed / Slowroll | `zypper install cmake gcc-c++ kwin6-devel qt6-base-devel extra-cmake-modules kf6-kcoreaddons-devel kf6-kconfig-devel` |
| Debian / Ubuntu / KDE neon | `apt install cmake g++ kwin-dev qt6-base-dev extra-cmake-modules libkf6coreaddons-dev libkf6config-dev` |
| NixOS | needs a derivation, see `packaging/nix` |

Native packages for Arch, Fedora, Debian/Ubuntu and NixOS live in `packaging/`,
with the build instructions in `packaging/README.md`.

### Why the prebuilt `.so` is not universal

The plugin is compiled against the KWin headers of the machine that builds it.
KWin's effect API is not frozen across releases: the pre-paint hooks alone changed
signature in KWin 6.7, which is why this project has a `MERCURY_KWIN_6_7_API`
compile-time switch. So a binary built on Plasma 6.8 is not guaranteed to load on
6.3, or the other way round. **Build on the machine that will run it**, and
rebuild after a Plasma upgrade. The prebuilt binary attached to the release is x86_64 only; on
ARM (Raspberry Pi, Pinebook) build from source as well.

### NixOS

`/usr` does not exist there and KWin's plugin directory is read-only, so the
effect has to go into the KWin package itself, for example with an overlay that
adds this repository as a `buildInputs` entry of `kdePackages.kwin` or as a
`QT_PLUGIN_PATH` entry of the session. The `install.sh` script will not work;
`packaging/nix` has a derivation, an overlay and a NixOS module.

### Immutable systems (Silverblue, Kinoite, Bazzite, SteamOS)

`/usr` is read-only, so either layer an RPM (`rpm-ostree install ...`) or build the
effect into a custom image. Alternatively, point `QT_PLUGIN_PATH` at a directory
that contains `kwin/effects/plugins/mercury.so` inside your home directory; KWin
finds plugins through Qt's plugin search path, so this works without touching
`/usr` - but it is untested here, so treat it as an experiment.

## Troubleshooting

Check whether KWin loaded the effect:

```sh
journalctl --user -b | grep -i mercury
```

You should see the version line `kwin-effect-mercury 4.0.0 loaded` (or
`Effect is not supported: "mercury"` if the compositor is not using OpenGL), and
one `mercury: <caption> icon <rect> target <point> frame <rect>` line per
minimize. The `icon` rect is what the task manager published; if it is empty the
effect uses the `target` it resolved instead.

If no version line appears, KWin is still running the old plugin - it only loads
effects at startup, so restart the compositor. To see shader compilation
problems, enable debug output for the effect:

```sh
QT_LOGGING_RULES="kwin_effect_mercury.debug=true" kwin_wayland --replace
```

If the shader fails to compile, the effect logs a warning and falls back to a
plain fade.

## Uninstall

```sh
sudo rm /usr/lib/*/qt6/plugins/kwin/effects/plugins/mercury.so
kwriteconfig6 --file kwinrc --group Plugins --key mercuryEnabled --delete
qdbus6 org.kde.KWin /KWin reconfigure
```

## Verification status

- Builds cleanly against KWin 6.3.6 / Qt 6.8.2 / KF6 6.13 on Debian 13.
- The shader was compiled, linked and rendered with the exact uniform contract
  used by the effect in an OpenGL 4.5 core context and compiled as GLSL ES 3.00
  (Mesa llvmpipe), frame by frame from `p = 0.10` to `p = 0.90`.
- The Debian package was built and inspected; it contains only `mercury.so` and
  the Debian documentation files.
- On-screen verification in a real Plasma session has not been possible in the
  build container (no GPU/DRM device, so KWin falls back to the QPainter
  compositor, which does not support OpenGL effects).

## License

GPL-2.0-or-later. See `LICENSE`.
