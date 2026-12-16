# AGENTS.md

## Project

`kwin-effect-mercury` is a native C++ KWin effect for KDE Plasma 6. It melts a
window into a bead of liquid metal on minimize and drops it into the task manager
icon. See `README.md` for user-facing documentation.

## Layout

- `src/metadata_mercury.json` — KPlugin metadata embedded into the plugin. `Id`
  must not be set (the file name `mercury.so` defines it); the KCM and `kwinrc`
  use `mercury` / `mercuryEnabled` / `[Effect-mercury]`.
- `src/mercury_main.cpp` — `KWIN_EFFECT_FACTORY_SUPPORTED` registration.
- `src/mercury.h` / `src/mercury.cpp` — `MercuryEffect`, an `OffscreenEffect`
  driven by a `TimeLine`, with `apply()` doing the quad deformation and uniform
  setup. `dropState()` / `meltState()` produce the geometry parameters.
- `src/mercury_shader.h` — fragment shader as a raw string. It must start with
  `#version 140` on the very first line: KWin's `GLShader::prepareSource()`
  rewrites that literal string for GLSL ES 3.00, and a leading newline breaks both
  the rewrite and shader compilation. `meltPosition()` in the shader must stay in
  step with `buildDroplet()` in `mercury.cpp`, otherwise the bead is shaded in the
  wrong place.
- `CMakeLists.txt` — ECM/KDE CMake, `kcoreaddons_add_plugin(... INSTALL_NAMESPACE
  "kwin/effects/plugins")`.
- `packaging/` — PKGBUILD, RPM spec, `debian/`, Nix derivation/overlay/module.

## Build and install

```sh
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

`KDE_INSTALL_USE_QT_SYS_PATHS` puts the plugin in the Qt 6 plugin dir
(`/usr/lib/<triplet>/qt6/plugins/kwin/effects/plugins/mercury.so`).

## KWin effect contract notes

- KWin 6.7 changed `Effect::prePaintScreen()` / `Effect::prePaintWindow()`:
  `std::chrono::milliseconds presentTime` was replaced by `RenderView *view`, and
  `TimeLine::advance(view)` is used instead of `advance(presentTime)`.
  `GLShader::isValid()` was removed at the same time and `generateCustomShader()`
  started returning `nullptr` on failure. `MERCURY_KWIN_6_7_API` selects the
  matching code path.
- Effect plugins are not ABI-stable across KWin releases, so a `.so` must be built
  against the KWin it will run on.
- The shader is written in GLSL 1.40 and must also compile as GLSL ES 3.00
  (KWin rewrites the `#version` line on GLES). Test both after touching it.
- Premultiplied alpha throughout: KWin's blending expects it.
