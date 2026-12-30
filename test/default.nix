{
  buildPackages,
  stdenv,
  bashNonInteractive,
  which,
  tasku-m2,
  tasku-gcc,
  tasku-tasku,
  binutils,
  diffutils,
  stdenvNoCC,
  fetchgit,
  fetchFromGitHub,
  lib,
  newScope,
  pv,
  runCommand,
  coreutils,
  musl,
  python3,
}: let
  tinycc-src = fetchgit {
    url = "https://github.com/tinycc/tinycc.git";
    rev = "a338258d309c888bde96b2d1f206299231a54ddf";
    hash = "sha256-R1Kyycihw5rKu+vv/GzEMPAdaApW0lrIESjrbnEa2Dg=";
  };
in
  lib.makeScope newScope (self:
    with self; {
      # We want cc and binutils to target targetPlatform so we can link with
      # the output of our taskucc.
      unit-test = stdenv.mkDerivation {
        pname = "taskucc-unit-test";
        version = "0.1.0";
        dontUnpack = true;

        nativeBuildInputs = [which tasku-m2 tasku-gcc.debug tasku-tasku.tasku-tasku-gcc];

        buildPhase = ''
          cd ${./.}
          ok=true
          echo "=== TASKU-M2 ==="
          if ! ./run.sh tasku-m2; then
            ok=false
          fi
          echo "=== TASKU-GCC ==="
          if ! ./run.sh tasku-gcc; then
            ok=false
          fi
          echo "=== TASKU-STAGE2 ==="
          if ! ./run.sh tasku-tasku; then
            ok=false
          fi
          cp ./compile/run-target-unit-tests.sh "$out/bin/target-compile-test"
          if ! $ok; then
            exit 1
          fi
        '';

        # LSAN breaks under qemu-user
        env =
          {
            TACC_TARGET = stdenv.hostPlatform.system;
          }
          // lib.optionalAttrs stdenv.buildPlatform.isRiscV {
            ASAN_OPTIONS = "detect_leaks=0";
          };
      };
      target-unit-test =
        (derivationStrict {
          name = "taskucc-run-target-unit-test-${stdenv.hostPlatform.system}";
          system = stdenv.hostPlatform.system;
          builder = lib.getExe bashNonInteractive;
          args = [
            (lib.getExe' unit-test "target-compile-test")
          ];
          PATH = lib.makeBinPath [
            coreutils
            (diffutils.overrideAttrs {
              # unfortunately gnulib tests can fail under pkgsStatic
              doCheck = false;
            })
          ];
          outputs = ["out"];
        })
        // {
          name = "taskucc-run-target-unit-test-${stdenv.hostPlatform.system}";
          type = "derivation";
        };
      compare-tinycc-preprocess = stdenvNoCC.mkDerivation {
        pname = "compare-tinycc-preprocess";
        version = "0.1.0";
        dontUnpack = true;
        nativeBuildInputs = [pv tasku-m2 tasku-gcc.debug tasku-tasku.tasku-tasku-gcc];

        # LSAN breaks under qemu-user
        env = lib.optionalAttrs stdenv.buildPlatform.isRiscV {
          ASAN_OPTIONS = "detect_leaks=0";
        };

        buildPhase = ''
          ok=true

          file=${tinycc-src}/tcc.c
          for mode in -E -dA; do
            flags="\
              $mode \
              $file \
              -I ${lib.getDev musl}/include \
              -I ${../tasku-libc/include} \
              -DONE_SOURCE \
              -DTCC_TARGET_X86_64=1 \
              -DBOOTSTRAP=1 \
              -DCONFIG_TCCDIR=\"\" \
              -DCONFIG_SYSROOT=\"\" \
              -DCONFIG_TCC_CRTPREFIX=\"{B}\" \
              -DCONFIG_TCC_ELFINTERP=\"\" \
              -DCONFIG_TCC_LIBPATHS=\"{B}\" \
              -DCONFIG_TCC_SYSINCLUDEPATHS=\"\" \
              -DTCC_LIBGCC=\"libc.a\" \
              -DTCC_LIBTCC1=\"libtcc1.a\" \
              -DCONFIG_TCCBOOT=1 \
              -DCONFIG_TCC_STATIC=1 \
              -DCONFIG_USE_LIBGCC=1 \
              -DTCC_VERSION=\"0.9.28\" \
              -DCONFIG_TCC_SEMLOCK=0"

            echo "$flags"
            if ! timeout 5 tasku-gcc $flags | pv -r  > tasku-gcc-test; then
              ok=false
              echo "tasku-gcc $mode failed on $file"
              continue
            fi
            if ! timeout 20 tasku-m2 $flags | pv -r > tasku-m2-test; then
              ok=false
              echo "tasku-m2 $mode failed on $file; timeout"
              continue
            fi
            if ! timeout 20 tasku-tasku $flags | pv -r > tasku-tasku-test; then
              ok=false
              echo "tasku-tasku $mode failed on $file; timeout"
              continue
            fi
            if ! diff -q tasku-gcc-test tasku-m2-test; then
              ok=false
              echo "mismatch found across gcc and m2"
              continue
            fi
            if ! diff -q tasku-gcc-test tasku-tasku-test; then
              ok=false
              echo "mismatch found across gcc and taskucc"
              continue
            fi
          done
          echo "$bn: ok"
          if $ok; then
            touch "$out"
          else
            exit 1
          fi
        '';
      };

      stage-compare = stdenvNoCC.mkDerivation {
        pname = "taskucc-stage-compare";
        version = "0.1.0";
        dontUnpack = true;
        nativeBuildInputs = [coreutils];

        buildPhase = ''
          STAGE2=${lib.getExe tasku-tasku.tasku-tasku-gcc}
          STAGE2A=${lib.getExe tasku-tasku.tasku-tasku-m2}
          STAGE3=${lib.getExe tasku-tasku.tasku-tasku-tasku}
          ok=true

          if ! cmp --silent "$STAGE2" "$STAGE2A"; then
            ok=false
            echo "$STAGE2 (stage2-gcc) != $STAGE2A (stage2-m2)"
          fi
          if ! cmp --silent "$STAGE2" "$STAGE3"; then
            ok=false
            echo "$STAGE2 (stage2-gcc) != $STAGE3 (stage3)"
          fi

          if ! "$ok"; then
            echo "FAIL"
            exit 1
          fi
          echo "PASS"
          touch "$out"
        '';
      };

      isoc = stdenv.mkDerivation {
        pname = "taskucc-isoc";
        version = "0.1.0";
        nativeBuildInputs = [tasku-gcc.debug python3];
        src = fetchFromGitHub {
          owner = "c-testsuite";
          repo = "c-testsuite";
          rev = "5c7275656d751de0e68b2d340a95b5681858ed07";
          hash = "sha256-bKfdr7veh+UJvvlumm7vxRyP5uO9uelZziBsp30HbgU=";
        };
        patchPhase = ''
          cp ${./isoc-run.sh} runners/single-exec/taskucc
          substituteInPlace runners/single-exec/taskucc \
            --replace-fail '@includes@' ${../tasku-libc/include}
          patchShebangs single-exec scripts/lib-exec/* scripts/*
        '';
        dontConfigure = true;
        buildPhase = ''
          ./single-exec taskucc | tee results
        '';
        installPhase = ''
          mkdir -p $out/share/
          cp results $out/share/c-testuite-results
        '';
      };
    })
