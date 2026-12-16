{
  lib,
  stdenv,
  cmake,
  kdePackages,
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "kwin-effect-mercury";
  version = "4.0.0";

  # The repository root, one level above packaging/.
  src = lib.cleanSource ../..;

  nativeBuildInputs = [
    cmake
    kdePackages.extra-cmake-modules
  ];

  buildInputs = [
    kdePackages.kwin
    kdePackages.qtbase
    kdePackages.kcoreaddons
    kdePackages.kconfig
  ];

  # These are KWin plugins, not applications: there is nothing to wrap.
  dontWrapQtApps = true;

  meta = {
    description = "Liquid metal minimize effect for KWin 6";
    homepage = "https://github.com/arouraiosjh/kwin-mercury";
    license = lib.licenses.gpl2Plus;
    platforms = lib.platforms.linux;
  };
})
