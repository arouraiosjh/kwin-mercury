{
  description = "Liquid metal minimize effect for KWin 6";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" ];
      forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f (import nixpkgs { inherit system; }));
    in
    {
      overlays.default = final: prev: {
        kwin-effect-mercury = final.callPackage ./packaging/nix/default.nix { };
      };

      nixosModules.default = import ./packaging/nix/module.nix;

      packages = forAllSystems (pkgs: rec {
        kwin-effect-mercury = pkgs.callPackage ./packaging/nix/default.nix { };
        default = kwin-effect-mercury;
      });
    };
}
