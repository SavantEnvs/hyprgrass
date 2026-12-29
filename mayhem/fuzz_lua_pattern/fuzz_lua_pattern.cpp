// hyprgrass.bind / hyprgrass.gesture Lua pattern tables -> GesturePattern (src/main.cpp:gesturePatternFromTable).
// The bytes build the Lua table a user's config would pass: each field is absent, an integer, a float, a
// boolean, a string (a keyword or arbitrary bytes), a table or a function, so the argument-type error paths
// of the two upstream fixes (75cd8055b0, d0cade2571) are reachable.
#include "../parser_unit.hpp"
#include <fuzzer/FuzzedDataProvider.h>

extern "C" {
#include <lauxlib.h>
}

static const char* const kWords[] = {
    "swipe", "edge",  "longpress", "pinch",    "tap",     "left",    "right",   "up",
    "down",  "horizontal", "vertical", "swipe", "pinchin", "pinchout", "zoomin", "zoomout",
};

static int dummyFn(lua_State*) {
    return 0;
}

static void pushValue(lua_State* L, FuzzedDataProvider& fdp) {
    switch (fdp.ConsumeIntegralInRange<int>(0, 8)) {
        case 0: lua_pushinteger(L, fdp.ConsumeIntegral<int64_t>()); break;
        case 1: lua_pushnumber(L, fdp.ConsumeFloatingPoint<double>()); break;
        case 2: lua_pushboolean(L, fdp.ConsumeBool()); break;
        case 3: lua_pushinteger(L, fdp.ConsumeIntegralInRange<int>(0, 12)); break;
        case 4: lua_createtable(L, 0, 0); break;
        case 5: lua_pushcfunction(L, dummyFn); break;
        case 6: {
            std::string s = fdp.ConsumeRandomLengthString(24);
            lua_pushlstring(L, s.data(), s.size());
            break;
        }
        default: {
            const char* w = kWords[fdp.ConsumeIntegralInRange<size_t>(0, sizeof(kWords) / sizeof(kWords[0]) - 1)];
            lua_pushstring(L, w);
        }
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    FuzzedDataProvider fdp(data, size);
    lua_State* L = luaL_newstate();
    if (!L)
        return -1;

    const bool hg   = fdp.ConsumeBool();
    const bool asTable = fdp.ConsumeIntegralInRange<int>(0, 15) != 0;
    if (asTable) {
        lua_createtable(L, 0, 4);
        for (const char* key : {"kind", "fingers", "direction", "origin"}) {
            if (fdp.ConsumeIntegralInRange<int>(0, 5) == 0)
                continue; // absent field
            pushValue(L, fdp);
            lua_setfield(L, -2, key);
        }
    } else {
        pushValue(L, fdp); // not a table at all
    }

    auto result = gesturePatternFromTable(L, -1, hg);
    if (result)
        (void)result.value().to_string();
    else
        (void)result.error().size();

    lua_close(L);
    return 0;
}
