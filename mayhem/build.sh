#!/usr/bin/env bash
# mayhem/build.sh — builds VPhysics-Jolt's fuzz harnesses (+ standalone reproducers) and its
# functional self-test. Upstream builds with Valve's VPC inside a Source SDK tree (build.md); this
# compiles the same source list (vphysics_jolt/vphysics_jolt_inc.vpc) directly against the pinned
# SDK 2013 linux64 prepared by mayhem/Dockerfile under /opt/toolchains/deps.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
cd "$SRC"
. "$SRC/mayhem/sdk_flags.sh"

B="$SRC/mayhem/build"          # gitignored (mayhem/.gitignore)
mkdir -p "$B/jolt" "$B/compat" "$B/fuzz" "$B/test" "$B/bin"

# compile_all <outdir> <flags...> -- <sources...>: one object per source, in parallel; fails if any fails.
compile_all() {
  local out="$1"; shift; local flags=()
  while [ "$1" != "--" ]; do flags+=("$1"); shift; done; shift
  printf '%s\n' "$@" | OUT="$out" xargs -P"$MAYHEM_JOBS" -I{} sh -c '
    f="$1"; shift; o="$OUT/$(printf %s "$f" | sed "s|^$SRC/||; s|^/opt/toolchains/deps/||; s|/|_|g; s|\.cpp$|.o|")"
    exec "$CXX" "$@" -c "$f" -o "$o"' _ {} "${flags[@]}"
}
export -f compile_all; export SRC CXX

# 1) Jolt Physics (upstream's submodule joltphysics/src): a third-party dependency, built
#    uninstrumented with upstream's settings (joltphysics_settings.vpc), like apt libraries.
JOLT="$SRC/joltphysics/src"
[ -f "$JOLT/Jolt/Jolt.h" ] || { echo "joltphysics/src submodule missing (git submodule update --init)" >&2; exit 1; }
mapfile -t JOLT_SRCS < <(find "$JOLT/Jolt" -name '*.cpp' | LC_ALL=C sort)
compile_all "$B/jolt" -std=c++17 -O2 -g -gdwarf-3 -msse4.1 -msse4.2 -fPIC -DNDEBUG $JOLT_DEFS -I"$JOLT" -- "${JOLT_SRCS[@]}"
rm -f "$B/libJolt.a"; ar rcs "$B/libJolt.a" "$B"/jolt/*.o

# 2) The module is written against the pre-2025 IPhysicsEnvironment, which lacked PreSave/PostSave;
#    shadow vphysics_interface.h with those two pure virtuals removed (cbase.h includes it first).
sed '/virtual void PreSave() = 0;/d; /virtual void PostSave() = 0;/d' "$SDK/public/vphysics_interface.h" > "$B/compat/vphysics_interface.h.tmp"
mv "$B/compat/vphysics_interface.h.tmp" "$B/compat/vphysics_interface.h"
# public/vcollide_parse.h includes "vphysics_interface.h" from its own directory first; shadow it
# (verbatim) too so that include resolves to the copy above.
cp -f "$SDK/public/vcollide_parse.h" "$B/compat/vcollide_parse.h"

# The module's own asserts stay on: SDK_DEFS carries -DNDEBUG (fine for the uninstrumented tier1/
# mathlib deps), so it is dropped here and -DRELEASEASSERTS turns on tier0's DBGFLAG_ASSERT, which
# VJoltAssert (Assert) needs; the harnesses abort on a failed Assert (vjolt_fuzz_common.h).
# -DJPH_NO_DEBUG keeps Jolt's headers in their NDEBUG configuration, matching libJolt.a's layouts.
MOD_DEFS="${SDK_DEFS/ -DNDEBUG/} -DRELEASEASSERTS -DJPH_NO_DEBUG"
COMMON="$SDK_CXXFLAGS -include $SRC/mayhem/harnesses/sdk_preinclude.h $MOD_DEFS $JOLT_DEFS -I$B/compat $SDK_INC -I$JOLT -I$SRC/vphysics_jolt -I$SRC/mayhem/harnesses"
mapfile -t MOD_SRCS < <(ls "$SRC"/vphysics_jolt/*.cpp | LC_ALL=C sort; echo "$SDK/public/collisionutils.cpp"; echo "$SDK/public/filesystem_helpers.cpp")
LIBS=("$B/libJolt.a" "$SDK_DIR/lib/libtier1.a" "$SDK_DIR/lib/libmathlib.a" -L"$B/bin" -lvstdlib -ltier0 -ldl -lpthread -lm -Wl,--disable-new-dtags,-rpath,'$ORIGIN')
# The prebuilt libs have no SONAME: -L/-l keeps NEEDED relative, and a DT_RPATH (not RUNPATH) of
# $ORIGIN also resolves libvstdlib's own dependency on libtier0.
# libtier0/libvstdlib are closed-source prebuilt SDK binaries: they sit next to the binaries.
cp -f "$SDK/lib/public/linux64/libtier0.so" "$SDK/lib/public/linux64/libvstdlib.so" "$B/bin/"

# 3) Fuzz build: the module instrumented with the sanitizers + libFuzzer coverage, DWARF 3.
FUZZ_FLAGS="$COMMON -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
compile_all "$B/fuzz" $FUZZ_FLAGS -- "${MOD_SRCS[@]}"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$B/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/harnesses/engine_globals.cpp" -o "$B/fuzz/engine_globals.o"
for h in fuzz_vcollide fuzz_keyparser fuzz_surfaceprops fuzz_geometry; do
  $CXX $FUZZ_FLAGS -c "$SRC/mayhem/harnesses/$h.cpp" -o "$B/$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$B/$h.o" "$B"/fuzz/*.o "$B/lsan_off.o" "${LIBS[@]}" -o "$B/bin/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link "$B/standalone_main.o" "$B/$h.o" "$B"/fuzz/*.o "$B/lsan_off.o" "${LIBS[@]}" -o "$B/bin/$h-standalone"
done

# 4) Self-test (mayhem/test.sh runs it): the module with normal flags, no sanitizers.
compile_all "$B/test" $COMMON -O1 $COVERAGE_FLAGS -- "${MOD_SRCS[@]}" "$SRC/mayhem/harnesses/engine_globals.cpp"
$CXX $COMMON -O1 $COVERAGE_FLAGS "$SRC/mayhem/harnesses/vjolt_selftest.cpp" "$B"/test/*.o "${LIBS[@]}" $COVERAGE_FLAGS -o "$B/bin/vjolt_selftest"
echo "built: $(ls "$B/bin" | tr '\n' ' ')"
