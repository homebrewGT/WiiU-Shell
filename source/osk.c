#include "osk.h"
#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "state.h"
#include <SDL2/SDL_syswm.h>
#include <vpad/input.h>

// SDL's Wii U backend updates nn::swkbd during event pumping and draws it
// over the current window in SDL_RenderPresent.
static bool keyboard(const char *title, const char *initial, char result[256], bool editing) {
    result[0] = 0;
    if (!SDL_HasScreenKeyboardSupport())
        return false;

    Uint8 previous = SDL_EventState(SDL_SYSWMEVENT, SDL_ENABLE);
    SDL_WiiUSetSWKBDInitialText(initial);
    SDL_WiiUSetSWKBDHintText(title);
    SDL_WiiUSetSWKBDShowWordSuggestions(SDL_FALSE);
    SDL_WiiUSetSWKBDShowCopyPasteButtons(editing ? SDL_TRUE : SDL_FALSE);
    SDL_StartTextInput();

    bool collecting = false, accepted = false, overflow = false, closing = false;
    size_t length = 0;
    while (SDL_IsScreenKeyboardShown(WINDOW) && AppRunning()) {
        VPADStatus pad;
        VPADReadError error;
        if (VPADRead(VPAD_CHAN_0, &pad, 1, &error) > 0 && error == VPAD_READ_SUCCESS) {
            VPADTouchData point;
            VPADGetTPCalibratedPoint(VPAD_CHAN_0, &point, &pad.tpNormal);
            pad.tpNormal = point;
            SDL_WiiUSetSWKBDVPAD(&pad);
        }

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (closing)
                continue;
            if (event.type == SDL_SYSWMEVENT && event.syswm.msg->subsystem == SDL_SYSWM_WIIU) {
                switch (event.syswm.msg->msg.wiiu.event) {
                    case SDL_WIIU_SYSWM_SWKBD_OK_START_EVENT:
                        collecting = true;
                        break;
                    case SDL_WIIU_SYSWM_SWKBD_OK_FINISH_EVENT:
                        accepted = collecting && (editing || length) && !overflow;
                        closing = true;
                        break;
                    case SDL_WIIU_SYSWM_SWKBD_CANCEL_EVENT:
                        closing = true;
                        break;
                }
            } else if (collecting && event.type == SDL_TEXTINPUT) {
                // SDL splits confirmed UTF-8 text across multiple events.
                size_t bytes = strlen(event.text.text);
                if (length + bytes >= 256)
                    overflow = true;
                else {
                    memcpy(result + length, event.text.text, bytes + 1);
                    length += bytes;
                }
            }
            if (closing)
                SDL_StopTextInput();
        }
        SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
        SDL_RenderPresent(RENDERER);
    }
    if (!closing)
        SDL_StopTextInput();
    SDL_EventState(SDL_SYSWMEVENT, previous);
    return accepted;
}

bool OSK_Display(const char *title, const char *initial, char result[256]) {
    return keyboard(title, initial, result, false);
}

bool OSK_Edit(const char *title, const char *initial, char result[256]) {
    return keyboard(title, initial, result, true);
}
