// The parsers under test. build.sh cuts them verbatim out of upstream's src/ into build/gen/*.inc, so the
// harnesses exercise upstream's code, not a copy. Only the Hyprland-header stand-ins live in shim.hpp.
#pragma once
#include "shim.hpp"

#include "gen/pattern_decl.inc"       // MOD_MASK_SHIFT, GesturePattern, parseGesturePattern decl (ShimTrackpadGestures.hpp)
GestureDirection toHyprgrassDirection(eTrackpadGestureDirection dir);
#include "gen/shim_parser.inc"        // parseFingers .. toHyprgrassDirection (ShimTrackpadGestures.cpp)
#include "gen/lua_parser.inc"         // luaTable* + gesturePatternFromTable (main.cpp)
