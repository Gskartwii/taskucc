{
  localSystem ? "x86_64-unknown-linux-gnu",
  crossSystem ? "x86_64-unknown-linux-musl",
}: let
  inputs = import ./nix/tamal/default.nix {
    system = localSystem;
  };
  pkgsImport = import inputs.nixpkgs;
  systems = (pkgsImport {}).lib.systems;
  pkgsBase = pkgsImport {
    inherit localSystem;
    crossSystem =
      (systems.elaborate crossSystem)
      // {
        isStatic = true;
      };
  };
in (pkgsBase.extend (final: prev:
    with final; {
      tasku-m2 = callPackage ./nix/tasku-m2.nix {
        srcFiles = common.src;
      };
      tasku-gcc = callPackage ./nix/tasku-gcc.nix {
        srcFiles = common.src;
      };
      tasku-tasku = callPackage ./nix/tasku-tasku.nix {
        stdenv = pkgsStatic.stdenv;
        srcFiles = common.src;
      };
      tinycc-tasku = callPackage ./nix/tinycc.nix {
        stdenv = pkgsStatic.stdenv;
        srcFiles = common.src;
      };
      common = callPackage ./nix/common.nix {};
      tasku-both = symlinkJoin {
        name = "tasku";
        paths = [tasku-m2 tasku-gcc.debug];
      };
      tasku-test = targetPackages.callPackage ./test {};
    }))
