// Stand-ins for the Hyprland headers that src/main.cpp and src/ShimTrackpadGestures.cpp include.
// The Hyprland headers are not packaged for the base image and need a compositor-sized dependency tree
// (hyprutils, aquamarine, hyprlang, glaze, ...). Only the names the extracted parser code uses are
// declared here; the parser code itself is cut verbatim from upstream's sources by build.sh.
#pragma once
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <charconv>

extern "C" {
#include <lua.h>
}

#include "gestures/CompletedGesture.hpp"
#include "gestures/Shared.hpp"

namespace Hyprutils::Utils {
struct CScopeGuard {
    std::function<void()> fn;
    explicit CScopeGuard(std::function<void()> f) : fn(std::move(f)) {}
    ~CScopeGuard() {
        fn();
    }
};
} // namespace Hyprutils::Utils

// Hyprland's own enum, fetched at the pinned rev (see mayhem/Dockerfile) and copied to build/gen by build.sh.
#include "gen/GestureTypes.hpp"
#include <algorithm>
#include <ranges>
#include <cctype>

namespace Input::Trackpad {
struct CTrackpadGestures {
    eTrackpadGestureDirection dirForString(const std::string_view& s);
};
} // namespace Input::Trackpad
// dirForString itself is Hyprland's, cut verbatim from its TrackpadGestures.cpp by build.sh (as upstream does,
// defined at global scope under a using-directive).
using namespace Input::Trackpad;
#include "gen/dir_for_string.inc"

namespace Input::Trackpad {
inline CTrackpadGestures* gestures() {
    static CTrackpadGestures g;
    return &g;
}
} // namespace Input::Trackpad

struct ShimTrackpadGestures {
    static bool isPinch(eTrackpadGestureDirection dir);
    static bool isSingleDirection(eTrackpadGestureDirection dir);
    static bool isSinglePinchDirection(eTrackpadGestureDirection dir);
};
