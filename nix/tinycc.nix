{
  stdenv,
  lib,
  srcFiles,
  buildPackages,
  tasku-gcc,
  fetchgit,
  musl,
}: let
  tinycc-src = fetchgit {
    url = "https://github.com/tinycc/tinycc.git";
    rev = "a338258d309c888bde96b2d1f206299231a54ddf";
    hash = "sha256-R1Kyycihw5rKu+vv/GzEMPAdaApW0lrIESjrbnEa2Dg=";
  };
in
  stdenv.mkDerivation {
    pname = "tinycc-tasku";
    version = "unstable";
    nativeBuildInputs = [tasku-gcc.debug];
    src = tinycc-src;

    dontConfigure = true;

    buildPhase = ''
      echo "CC tcc.c"

      tasku-gcc \
        -S -c -o tcc.s \
        tcc.c \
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
        -DCONFIG_TCC_SEMLOCK=0

      echo "AS tcc.c"
      tasku-gcc -c tcc.o tcc.s

      echo "LD tcc"
      $CC -o tcc tcc.o
    '';

    doCheck = false;

    installPhase = ''
      mkdir -p $out/bin/
      mv tcc $out/bin/tcc
    '';
  }
