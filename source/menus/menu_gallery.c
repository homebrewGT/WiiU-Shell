#include "SDL_helper.h"
#include "common.h"
#include "dirbrowse.h"
#include "input_helper.h"
#include "menu_gallery.h"
#include "state.h"
#include "touch_helper.h"

void Gallery_DisplayImage(char *path) {
    int selection = browserView.selected;
    SDL_Texture *image = NULL;
    int width = 0, height = 0;
    float zoom = 1.0f;
    TouchInfo touch;
    Touch_Init(&touch);
    bool load = true, redraw = true;
    Uint32 last = SDL_GetTicks(), lastDraw = last;

    while (AppRunning()) {
        if (load) {
            SDL_DestroyTexture(image);
            SDL_LoadImage(RENDERER, &image, path);
            if (!image || SDL_QueryTexture(image, NULL, NULL, &width, &height))
                break;
            if (height > 720) {
                width = width * 720 / height;
                height = 720;
            }
            last = SDL_GetTicks();
            load = false;
            redraw = true;
        }
        Uint32 now = SDL_GetTicks();
        float delta = (now - last) * 0.0005f;
        last = now;
        Input_Update();
        Touch_Process(&touch);
        uint32_t down = Input_KeysDown(), held = Input_KeysHeld();
        if (down & KEY_B)
            break;

        bool tapped = touch.state == TouchEnded && touch.tapType != TapNone;
        bool prev = (down & (KEY_DLEFT | KEY_L)) || (tapped && tapped_inside(touch, 0, 0, 120, 720));
        bool next = (down & (KEY_DRIGHT | KEY_R)) || (tapped && tapped_inside(touch, 1160, 0, 1280, 720));
        if (prev || next) {
            int index = Listing_Next(&listing, selection, FILE_IMAGE, next);
            if (index >= 0 && index != selection && Listing_MakePath(path, cwd, listing.items[index].name)) {
                selection = index;
                load = true;
                continue;
            }
        }
        float oldZoom = zoom;
        if (held & (KEY_DUP | KEY_LSTICK_UP))
            zoom = SDL_min(2.0f, zoom + delta);
        else if (held & (KEY_DDOWN | KEY_LSTICK_DOWN))
            zoom = SDL_max(0.5f, zoom - delta);
        if (!redraw && zoom == oldZoom && now - lastDraw < 1000) {
            SDL_Delay(5);
            continue;
        }
        SDL_Rect rect = {.w = width * zoom, .h = height * zoom};
        rect.x = (1280 - rect.w) / 2;
        rect.y = (720 - rect.h) / 2;
        SDL_ClearScreen(RENDERER, SDL_MakeColour(33, 39, 43, 255));
        SDL_RenderCopy(RENDERER, image, NULL, &rect);
        SDL_RenderPresent(RENDERER);
        redraw = false;
        lastDraw = now;
    }
    SDL_DestroyTexture(image);
    MENU_DEFAULT_STATE = MENU_STATE_HOME;
}
