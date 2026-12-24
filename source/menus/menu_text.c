#include <stdlib.h>
#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "menu_text.h"
#include "state.h"
#include "status_bar.h"
#include "text_reader.h"
#include "textures.h"
#include "touch_helper.h"
#include "utils.h"

#define BODY_WIDTH 1184
#define BODY_Y 158
#define FOOTER 644

static int glyphWidth(const char *glyph) {
    static int ascii[128];
    unsigned char c = (unsigned char)glyph[0];
    if (c >= 128)
        return FC_GetWidth(Roboto, "%s", glyph);
    if (!ascii[c])
        ascii[c] = FC_GetWidth(Roboto, "%s", glyph);
    return ascii[c];
}

static void drawReader(const TextReader *r, const char *name, bool ok, int step) {
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_Color accent = config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR;
    SDL_Color panel = config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT;
    SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawRect(RENDERER, 0, 0, 1280, 40, config_dark_theme ? STATUS_BAR_DARK : STATUS_BAR_LIGHT);
    SDL_DrawRect(RENDERER, 0, 40, 1280, 100, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);
    StatusBar_DisplayTime();
    SDL_DrawImage(RENDERER, icon_back, 40, 66);
    SDL_DrawLabel(Roboto_large, 120, 90 - FC_GetLineHeight(Roboto_large) / 2, 944, WHITE, name, false);
    SDL_DrawText(RENDERER, Roboto_small, 1120, 90 - FC_GetLineHeight(Roboto_small) / 2, WHITE, "Read only");
    SDL_DrawRect(RENDERER, 0, FOOTER, 1280, 720 - FOOTER, panel);
    SDL_DrawText(RENDERER, Roboto, 44, 682 - FC_GetLineHeight(Roboto) / 2, ink, "B   Back");
    if (!ok || !r->count) {
        SDL_DrawText(RENDERER, Roboto, 48, BODY_Y, ink,
                     ok ? "This file is empty." : "Could not read this file.");
    } else {
        for (int i = 0; i < r->count; ++i)
            SDL_DrawText(RENDERER, Roboto, 48, BODY_Y + i * step, ink, r->lines[i]);
        int y = 682 - FC_GetLineHeight(Roboto_small) / 2;
        SDL_DrawText(RENDERER, Roboto_small, 242, y, ink, "Up / Down   Scroll");
        if (r->end == r->size)
            SDL_DrawText(RENDERER, Roboto_small, 592, y, ink, "End of file");
        else
            SDL_DrawTextf(RENDERER, Roboto_small, 592, y, ink, "%u%%",
                          (unsigned)((uint64_t)r->end * 100 / r->size));
        SDL_DrawRect(RENDERER, 0, FOOTER, (int)((uint64_t)r->end * 1280 / r->size), 4, accent);
        SDL_DrawText(RENDERER, Roboto, 940, 682 - FC_GetLineHeight(Roboto) / 2, r->top ? accent : ink, "<  Prev");
        SDL_DrawText(RENDERER, Roboto, 1116, 682 - FC_GetLineHeight(Roboto) / 2, r->end < r->size ? accent : ink, "Next  >");
    }
    SDL_RenderPresent(RENDERER);
}

void Menu_ReadText(const char *path) {
    int step = FC_GetLineHeight(Roboto) + 7;
    int rows = SDL_clamp((FOOTER - BODY_Y) / step, 1, TEXT_ROWS);
    TextReader *r = malloc(sizeof(*r));
    bool ok = r && Text_Open(r, path, rows, BODY_WIDTH, glyphWidth);
    TouchInfo touch = {0};
    Uint32 lastDraw = 0, repeat = 0;
    bool redraw = true;
    int dragY = 0;
    while (AppRunning()) {
        Input_Update();
        Touch_Process(&touch);
        uint32_t input = Input_KeysDown();
        bool tap = touch.state == TouchEnded && touch.tapType != TapNone;
        if ((input & KEY_B) || (tap && (tapped_inside(touch, 0, 40, 114, 139) ||
                                       tapped_inside(touch, 0, FOOTER, 200, 720))))
            break;

        Uint32 now = SDL_GetTicks();
        uint32_t held = Input_KeysHeld() & (KEY_UP | KEY_DOWN);
        if (input & (KEY_UP | KEY_DOWN))
            repeat = now + 320;
        else if (held && SDL_TICKS_PASSED(now, repeat)) {
            input |= held;
            repeat = now + 75;
        }
        int delta = 0;
        if ((input & (KEY_LEFT | KEY_L)) || (tap && tapped_inside(touch, 888, FOOTER, 1079, 720)))
            delta = -rows;
        else if ((input & (KEY_RIGHT | KEY_R)) || (tap && tapped_inside(touch, 1080, FOOTER, 1280, 720)))
            delta = rows;
        else if (input & KEY_UP)
            delta = -1;
        else if (input & KEY_DOWN)
            delta = 1;
        else if (touch.state == TouchStart)
            dragY = touch.firstTouch.py;
        else if (touch.state == TouchMoving && touch.tapType == TapNone &&
                 tapped_inside(touch, 0, 140, 1280, FOOTER - 1)) {
            delta = (dragY - (int)touch.prevTouch.py) / step;
            dragY -= delta * step;
        }
        if (ok && ((delta < 0 && r->top) || (delta > 0 && r->end < r->size))) {
            ok = Text_Scroll(r, delta);
            redraw = true;
        }
        if (redraw || now - lastDraw >= 1000) {
            drawReader(r, Utils_Basename(path), ok, step);
            lastDraw = now;
            redraw = false;
        } else
            SDL_Delay(5);
    }
    if (r) {
        Text_Close(r);
        free(r);
    }
}
