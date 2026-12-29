// hyprgrass.bind pattern strings such as "swipe:3:d" / "edge:l:r" -> GesturePattern
// (src/ShimTrackpadGestures.cpp:parseGesturePattern).
#include "../parser_unit.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    auto result = parseGesturePattern(std::string_view(reinterpret_cast<const char*>(data), size));
    if (result)
        (void)result.value().to_string();
    return 0;
}
