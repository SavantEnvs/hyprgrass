// Touch event stream -> gesture recognizer (src/gestures/Gestures.cpp over wf-touch), driven through the
// IGestureManager entry points the plugin itself calls: onTouchDown / onTouchUp / onTouchMove.
//
// The first bytes choose which gestures are registered and the handler mode. The rest is a script of
// operations: finger down (lowest free slot), finger up (one of the fingers that are down), finger move.
// The stream is a valid libinput-style sequence by construction (no up/move of an absent finger, time never
// goes backwards), which is the contract of the compositor's touch events.
#include "MockGestureManager.hpp"
#include <fuzzer/FuzzedDataProvider.h>
#include <iostream>
#include <sstream>
#include <vector>

static std::ostringstream* g_sink;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    // The mock manager logs every event to stdout; keep the fuzzer's output readable and fast.
    static std::ostringstream sink;
    g_sink = &sink;
    std::cout.rdbuf(sink.rdbuf());
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    g_sink->str("");
    FuzzedDataProvider fdp(data, size);

    static constexpr float sensitivity       = 1.0f;
    static constexpr int64_t timeout         = 400;
    static constexpr long edgeMargin         = 10;
    const float sens                         = fdp.ConsumeBool() ? sensitivity : 0.5f + fdp.ConsumeIntegralInRange<int>(0, 30) / 10.0f;

    auto gm = [&] {
        switch (fdp.ConsumeIntegralInRange<int>(0, 3)) {
            case 0: return CMockGestureManager::newDragHandler();
            case 1: return CMockGestureManager::newCompletedGestureOnlyHandler();
            case 2: return CMockGestureManager::newBothHandler();
            default: return CMockGestureManager::newNonConsumingHandler();
        }
    }();

    const uint8_t mask = fdp.ConsumeIntegral<uint8_t>();
    if (mask & 1)  gm.addMultiFingerGesture(SWIPE_THRESHOLD, SWIPE_INCORRECT_DRAG_TOLERANCE, &sens, &timeout);
    if (mask & 2)  gm.addMultiFingerTap(SWIPE_INCORRECT_DRAG_TOLERANCE, &sens, &timeout);
    if (mask & 4)  gm.addLongPress(SWIPE_INCORRECT_DRAG_TOLERANCE, &sens, &timeout);
    if (mask & 8)  gm.addEdgeSwipeGesture(SWIPE_THRESHOLD, SWIPE_INCORRECT_DRAG_TOLERANCE, &sens, &timeout, &edgeMargin);
    if (mask & 16) gm.addPinchGesture(PINCH_THRESHOLD, &sens, &timeout);
    if ((mask & 31) == 0)
        return -1; // nothing registered: no recognizer to drive

    constexpr int kSlots = 6;
    bool down[kSlots]    = {};
    uint32_t now         = 1000;
    int nDown            = 0;

    while (fdp.remaining_bytes() >= 5) {
        const int op = fdp.ConsumeIntegralInRange<int>(0, 5);
        now += fdp.ConsumeIntegralInRange<uint32_t>(0, 600);
        const double x = fdp.ConsumeIntegralInRange<int>(-100, 2000);
        const double y = fdp.ConsumeIntegralInRange<int>(-100, 1200);
        const uint8_t pick = fdp.ConsumeIntegral<uint8_t>();

        auto nth = [&](int n) { // n-th finger that is down
            for (int i = 0; i < kSlots; i++)
                if (down[i] && n-- == 0)
                    return i;
            return -1;
        };

        if (op <= 1 && nDown < kSlots) { // touch down
            int slot = 0;
            while (down[slot]) slot++;
            down[slot] = true; nDown++;
            gm.onTouchDown({wf::touch::EVENT_TYPE_TOUCH_DOWN, now, slot, {x, y}});
        } else if (op == 2 && nDown > 0) { // touch up
            const int slot = nth(pick % nDown);
            down[slot] = false; nDown--;
            gm.onTouchUp({wf::touch::EVENT_TYPE_TOUCH_UP, now, slot, {x, y}});
        } else if (nDown > 0) { // motion
            const int slot = nth(pick % nDown);
            gm.onTouchMove({wf::touch::EVENT_TYPE_MOTION, now, slot, {x, y}});
        }
        gm.resetTestResults();
        if (nDown == 0)
            gm.sentWindowCancel = false;
    }
    return 0;
}
