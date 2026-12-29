#include <SDL2/SDL_timer.h>
#include <stdlib.h>

#include "input_helper.h"
#include "touch_helper.h"

#define TAP_MOVEMENT_GAP 20
#define LONG_TAP_MS 600u

void Touch_Init(TouchInfo *touchInfo) {
    *touchInfo = (TouchInfo){0};
}

// A gesture that opened a menu belongs to the previous screen. Swallow
// its remaining motion and release, even when the finger is over a button.
void Touch_Consume(TouchInfo *touchInfo) {
    *touchInfo = (TouchInfo){.consumed = true};
}

void Touch_Process(TouchInfo *touchInfo) {
    TouchPosition currentTouch;
    uint32_t touches = Input_TouchCount();

    if (touchInfo->consumed) {
        touchInfo->consumed = touches != 0;
        return;
    }
    if (touches >= 1)
        Input_TouchPos(&currentTouch, 0);

    // On touch start.
    if (touches == 1 && (touchInfo->state == TouchNone || touchInfo->state == TouchEnded)) {
        touchInfo->state = TouchStart;
        touchInfo->firstTouch = currentTouch;
        touchInfo->prevTouch = currentTouch;
        touchInfo->tapType = TapShort;
        touchInfo->touchStart = SDL_GetTicks();
    }
    // On touch moving.
    else if (touches >= 1 && touchInfo->state != TouchNone) {
        touchInfo->state = TouchMoving;
        touchInfo->prevTouch = currentTouch;

        if (touchInfo->tapType != TapNone && (abs((int)touchInfo->firstTouch.px - (int)currentTouch.px) > TAP_MOVEMENT_GAP || abs((int)touchInfo->firstTouch.py - (int)currentTouch.py) > TAP_MOVEMENT_GAP))
            touchInfo->tapType = TapNone;
        else if (touchInfo->tapType == TapShort && SDL_GetTicks() - touchInfo->touchStart >= LONG_TAP_MS)
            touchInfo->tapType = TapLong;
    }
    // On touch end.
    else
        touchInfo->state = (touchInfo->state == TouchMoving || touchInfo->state == TouchStart) ? TouchEnded : TouchNone;
}
