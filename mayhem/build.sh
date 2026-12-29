#!/usr/bin/env bash
#
# mayhem/build.sh — builds, into /mayhem/mayhem/build/ (gitignored):
#   * three libFuzzer harnesses (+ a -standalone reproducer each) with the project's code sanitized
#   * the upstream doctest suite for the gestures library (normal flags) for mayhem/test.sh
# wf-touch (a git submodule upstream, empty in the checkout) comes from the pinned copy the Dockerfile
# caches under /opt/toolchains/deps; nothing is fetched here, so the re-run works offline.
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

WFT=/opt/toolchains/deps/wf-touch-8974eb0f6a65464b63dd03b842795cb441fb6403/src
HLT=/opt/toolchains/deps/hyprland-264cd9e680cbdf243ba23946e6e56c5574e21d93/src/src/input/trackpad
LUAINC=/usr/include/lua5.4
cd "$SRC"
B="$SRC/mayhem/build"
rm -rf "$B"
mkdir -p "$B/gen" "$B/san" "$B/norm"

STD=-std=c++2c
PIDS=()
bg() { "$@" & PIDS+=($!); }
waitall() { local p; for p in "${PIDS[@]}"; do wait "$p"; done; PIDS=(); }
GEST=(Gestures Shared Actions CompletedGesture DragGesture)
WFTSRC=(touch actions math)

# --- parser code cut verbatim from upstream (Hyprland headers are not available; see mayhem/shim.hpp)
sed -n '/^constexpr size_t MOD_MASK_SHIFT/,/^std::expected<GesturePattern, std::string> parseGesturePattern/p' \
    src/ShimTrackpadGestures.hpp > "$B/gen/pattern_decl.inc"
sed -n '/^static std::expected<size_t, std::string> parseFingers/,/^static void printGesture/{/^static void printGesture/!p}' \
    src/ShimTrackpadGestures.cpp > "$B/gen/shim_parser.inc"
{
  sed -n '/^static bool luaTableGetBool/,/^int newBind/{/^int newBind/!p}' src/main.cpp
  sed -n '/^\/\/ If hgGesture is true/,/^int newGesture/{/^int newGesture/!p}' src/main.cpp
} > "$B/gen/lua_parser.inc"
{ echo "inline"; sed -n '/^eTrackpadGestureDirection CTrackpadGestures::dirForString/,/^}/p' "$HLT/TrackpadGestures.cpp"; } > "$B/gen/dir_for_string.inc"
cp "$HLT/GestureTypes.hpp" "$B/gen/GestureTypes.hpp"
for f in pattern_decl dir_for_string shim_parser lua_parser; do [ -s "$B/gen/$f.inc" ] || { echo "extraction of $f failed" >&2; exit 1; }; done

# --- 1) sanitized + SanCov-instrumented objects
FZ="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link -O1 $STD"
INC=(-I"$WFT" -I"$SRC/src" -I"$SRC/src/gestures" -I"$SRC/src/gestures/test" -I"$SRC/mayhem" -I"$B" -I"$LUAINC")
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$B/san/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "${STANDALONE_FUZZ_MAIN:-/opt/mayhem/StandaloneFuzzTargetMain.c}" -o "$B/san/standalone_main.o"
for g in "${GEST[@]}"; do bg $CXX $FZ "${INC[@]}" -c "src/gestures/$g.cpp" -o "$B/san/$g.o"; done
for w in "${WFTSRC[@]}"; do bg $CXX $FZ "${INC[@]}" -c "$WFT/src/$w.cpp" -o "$B/san/wft_$w.o"; done
bg $CXX $FZ "${INC[@]}" -c src/gestures/test/MockGestureManager.cpp -o "$B/san/Mock.o"
for t in fuzz_lua_pattern fuzz_pattern_string fuzz_touch_events; do
  bg $CXX $FZ "${INC[@]}" -c "mayhem/$t/$t.cpp" -o "$B/san/$t.o"
done
waitall

GEST_OBJS=(); for g in "${GEST[@]}"; do GEST_OBJS+=("$B/san/$g.o"); done
WFT_OBJS=();  for w in "${WFTSRC[@]}"; do WFT_OBJS+=("$B/san/wft_$w.o"); done
LINK="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
link() { # <name> <objs...>
  local n=$1; shift
  $CXX $LINK $LIB_FUZZING_ENGINE "$@" "$B/san/lsan_off.o" -o "$B/$n"
  $CXX $LINK "$@" "$B/san/standalone_main.o" "$B/san/lsan_off.o" -o "/mayhem/$n-standalone"
}
link fuzz_pattern_string "$B/san/fuzz_pattern_string.o" "$B/san/CompletedGesture.o" "$B/san/Shared.o" -llua5.4
link fuzz_lua_pattern    "$B/san/fuzz_lua_pattern.o"    "$B/san/CompletedGesture.o" "$B/san/Shared.o" -llua5.4
link fuzz_touch_events   "$B/san/fuzz_touch_events.o" "$B/san/Mock.o" "${GEST_OBJS[@]}" "${WFT_OBJS[@]}"

# --- 2) upstream doctest suite, project's normal flags
NF="-O1 $STD $COVERAGE_FLAGS"
for g in "${GEST[@]}"; do bg $CXX $NF "${INC[@]}" -c "src/gestures/$g.cpp" -o "$B/norm/$g.o"; done
for w in "${WFTSRC[@]}"; do bg $CXX $NF "${INC[@]}" -c "$WFT/src/$w.cpp" -o "$B/norm/wft_$w.o"; done
bg $CXX $NF "${INC[@]}" -c src/gestures/test/MockGestureManager.cpp -o "$B/norm/Mock.o"
bg $CXX $NF "${INC[@]}" -c src/gestures/test/test.cpp -o "$B/norm/test.o"
waitall
$CXX $NF "$B"/norm/*.o $COVERAGE_FLAGS -o "$B/test-gestures"
