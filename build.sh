#!/bin/bash
# Build the DFA-minimisation benchmarks, all against the same DFA tables.
#
#   libfsm     : compiled from source with clang -O3 -DNDEBUG
#   topling-ark: prebuilt release archives (clang-23 LTO) of the local checkout
#   hyperscan  : ue2::minimize_hopcroft() from the local Hyperscan build
#   openfst    : fst::Minimize() from the Ubuntu libfst22 package (no root:
#                the .deb files are downloaded and unpacked into build/openfst)
set -euo pipefail
cd "$(dirname "$0")"

LIBFSM_SRC=${LIBFSM_SRC:-/home/leipeng/osc/libfsm}
ARK=${ARK:-/data/osc/topling-ark}
BOOST=${BOOST:-/data/osc/boost_1_77_0}
HS=${HS:-/data/osc/hyperscan}
FST_PREFIX=${FST_PREFIX:-$PWD/build/openfst}
CC=${CC:-clang}
CXX=${CXX:-clang++}
OPT=${OPT:--O3}
DEFS=${DEFS:--DNDEBUG}
# Use the local patched minimise.c (see patched/minimise.c: partial-DFA
# correctness fix). PATCH_LIBFSM=0 builds the upstream file instead.
PATCH_LIBFSM=${PATCH_LIBFSM:-1}

ARK_LIB=${ARK_LIB:-$ARK/build/Linux-x86_64-clang-23.0-bmi2-1/lib_static}
mkdir -p build/libfsm build/bin

# ---- build libfsm static library -------------------------------------------
objs=()
for f in "$LIBFSM_SRC"/src/libfsm/*.c "$LIBFSM_SRC"/src/libfsm/pred/*.c "$LIBFSM_SRC"/src/libfsm/walk/*.c "$LIBFSM_SRC"/src/libfsm/vm/*.c "$LIBFSM_SRC"/src/libfsm/print/*.c "$LIBFSM_SRC"/src/libfsm/cost/*.c "$LIBFSM_SRC"/src/adt/*.c; do
    rel=${f#"$LIBFSM_SRC"/src/}
    b=${rel%.c}; b=${b//\//_}
    src=$f
    if [ "${b##*_}" = minimise ] && [ "$PATCH_LIBFSM" != 0 ]; then src=patched/minimise.c; fi
    o=build/libfsm/$b.o
    if [ ! -f "$o" ] || [ "$src" -nt "$o" ] || [ "${b##*_}" = minimise ]; then
        if ! $CC $OPT $DEFS -std=c99 -I"$LIBFSM_SRC/include" -I"$LIBFSM_SRC/src" -I"$LIBFSM_SRC/src/libfsm" \
                -c "$src" -o "$o" 2>build/libfsm/$b.log; then
            # lexer.c needs the generated lexer internals; not used here.
            if [ "${b##*_}" = lexer ]; then rm -f "$o"; continue; fi
            echo "FAILED: $f" >&2; tail -5 build/libfsm/$b.log >&2; exit 1
        fi
        rm -f build/libfsm/$b.log
    fi
    objs+=("$o")
done
rm -f build/libfsm.a
ar rcs build/libfsm.a "${objs[@]}"

# ---- heap tracker ----------------------------------------------------------
$CC -O2 -fPIC -shared src/memtrack.c -o build/libmemtrack.so

# ---- benchmark binaries ----------------------------------------------------
$CXX $OPT $DEFS -std=gnu++17 -Isrc -I"$LIBFSM_SRC/include" \
    src/bench_libfsm.cpp build/libfsm.a -o build/bin/bench_libfsm -ldl

$CXX $OPT $DEFS -std=gnu++17 -fno-stack-protector -Isrc \
    -I"$ARK/src" -I"$ARK/3rdparty/re2" -I"$ARK/3rdparty/zstd" -I"$BOOST" \
    src/bench_ark.cpp -o build/bin/bench_ark -flto -fuse-ld=lld \
    -Wl,--start-group \
    "$ARK_LIB/libterark-fsa-clang-23.0-r.a" \
    "$ARK_LIB/libterark-core-clang-23.0-r.a" \
    -Wl,--end-group -lpthread -ldl 2>build/ark-link.log || {
        tail -20 build/ark-link.log >&2; exit 1; }

$CXX $OPT $DEFS -std=gnu++17 -Isrc src/gen_dfa.cpp   -o build/bin/gen_dfa
$CXX $OPT $DEFS -std=gnu++17 -Isrc src/gen_words.cpp -o build/bin/gen_words

# ---- hyperscan -------------------------------------------------------------
# Linked against the existing release build of the local Hyperscan checkout
# (compiled with g++, so this TU is also compiled with g++).
if [ -f "$HS/build/lib/libhs.a" ]; then
    g++ $OPT $DEFS -std=gnu++17 -Isrc -I"$HS/build" -I"$HS/src" -I"$BOOST" \
        src/bench_hyperscan.cpp -o build/bin/bench_hyperscan \
        "$HS/build/lib/libhs.a" -lpthread -ldl
else
    echo "skip hyperscan: $HS/build/lib/libhs.a not found" >&2
fi

# 32-bit state-id experiment: separate build tree configured with
# -DHS_32BIT_DFA (see hyperscan-32bit-evidence.md).  Never link this harness
# against $HS/build, whose raw_dfa layout is the stock 16-bit one.
if [ -f "$HS/build32/lib/libhs.a" ]; then
    g++ $OPT $DEFS -DHS_32BIT_DFA -std=gnu++17 -Isrc -I"$HS/build32" -I"$HS/src" -I"$BOOST" \
        src/bench_hyperscan.cpp -o build/bin/bench_hyperscan32 \
        "$HS/build32/lib/libhs.a" -lpthread -ldl
else
    echo "skip hyperscan32: $HS/build32/lib/libhs.a not found" >&2
fi

# ---- openfst (download the distro package, no root needed) -----------------
if [ ! -f "$FST_PREFIX/usr/include/fst/minimize.h" ]; then
    mkdir -p build/fstdeb
    ( cd build/fstdeb && apt-get download libfst-dev libfst22 >/dev/null )
    dpkg-deb -x build/fstdeb/libfst-dev_*.deb "$FST_PREFIX"
    dpkg-deb -x build/fstdeb/libfst22_*.deb "$FST_PREFIX"
fi
FST_LIBDIR=$FST_PREFIX/usr/lib/x86_64-linux-gnu
# OpenFST 1.7.9 headers do not compile with clang + libstdc++-14 (unique_ptr
# assignment); Ubuntu ships them for g++, which is what we use here.
g++ $OPT $DEFS -std=gnu++17 -Isrc -I"$FST_PREFIX/usr/include" \
    src/bench_openfst.cpp -o build/bin/bench_openfst \
    -L"$FST_LIBDIR" -lfst -lpthread

cat > build/bin/run_openfst <<EOF
#!/bin/sh
LD_LIBRARY_PATH=$FST_LIBDIR\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH} exec "\$(dirname "\$0")/bench_openfst" "\$@"
EOF
chmod +x build/bin/run_openfst

echo "built: build/bin/{gen_dfa,gen_words,bench_libfsm,bench_ark,bench_hyperscan,bench_openfst,run_openfst} build/libmemtrack.so"
