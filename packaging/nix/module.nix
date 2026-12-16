# NixOS: makes KWin find the effects. Import it next to your Plasma module.
{ pkgs, ... }:

{
  # KWin discovers its effects through Qt's plugin search path, so pointing
  # QT_PLUGIN_PATH at the package is enough - no patching of the kwin package.
  environment.sessionVariables.QT_PLUGIN_PATH = [
    "${pkgs.kwin-effect-mercury}/lib/qt-6/plugins"
  ];
}
