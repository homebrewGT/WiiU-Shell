#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "osk.h"
#include "SDL_helper.h"
#include "common.h"
#include "controls.h"
#include "config.h"
#include "menu_text.h"
#include "menu_editor.h"
#include "state.h"
#include "status_bar.h"
#include "text_reader.h"
#include "textures.h"
#include "touch_helper.h"
#include "utils.h"

#define BODY_WIDTH 1184
#define BODY_Y 158
#define FOOTER 644

typedef struct {
    char query[256];
    uint32_t hit;
    bool found;
    const char *status, *editError;
} ReaderSearch;

static Uint32 pollTime, drawTime;

static bool findProgress(uint32_t pos, uint32_t size, bool positioning) {
    Uint32 now = SDL_GetTicks();
    if (now - pollTime < 16)
        return true;
    pollTime = now;
    if (!AppRunning())
        return false;
    Input_Update();
    if (Input_KeysDown() & KEY_B)
        return false;
    if (now - drawTime >= 100) {
        drawTime = now;
        SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
        SDL_DrawTextf(RENDERER, Roboto, 340, 340, config_dark_theme ? WHITE : BLACK,
                      "%s   %u%%", positioning ? "Formatting text" : "Searching",
                      (unsigned)((uint64_t)pos * 100 / size));
        Pad_Hint(PAD_B, 790, 356, 270, Roboto, config_dark_theme ? WHITE : BLACK, "Cancel");
        SDL_RenderPresent(RENDERER);
    }
    return true;
}

static void findInReader(TextReader *r, ReaderSearch *search, bool previous) {
    if (previous && (!search->found || search->hit <= r->starts[0])) {
        search->status = "No earlier match";
        return;
    }
    uint32_t start = !search->found ? r->starts[0] :
                     previous ? search->hit - 1 : search->hit + 1;
    drawTime = pollTime = SDL_GetTicks();
    FindResult result = Text_Find(r, search->query, start, previous, findProgress, &search->hit);
    switch (result) {
        case FIND_MATCH:
            search->found = true;
            search->status = NULL;
            break;
        case FIND_NONE:
            search->status = !search->found ? "No match" :
                             previous ? "No earlier match" : "No later match";
            break;
        case FIND_CANCELED: search->status = "Search canceled"; break;
        case FIND_ERROR: search->status = "Search failed"; break;
    }
}

// The three UI fonts are shared. Keep an extra size only while reading.
static FC_Font *bodyFont;

static FC_Font *fontForSize(int size) {
    switch (size) {
        case TEXT_SMALL: return Roboto_small;
        case TEXT_MEDIUM: return Roboto;
        case TEXT_LARGE: return Roboto_large;
        default: return LoadSystemFont(config_text_points[size]);
    }
}

static void releaseBodyFont(FC_Font *font) {
    if (font && font != Roboto_small && font != Roboto && font != Roboto_large)
        FC_FreeFont(font);
}

static int glyphWidth(const char *glyph) {
    static int cache[TEXT_SIZE_COUNT][128];
    int *ascii = cache[config_text_size];
    unsigned char c = (unsigned char)glyph[0];
    if (c >= 128)
        return FC_GetWidth(bodyFont, "%s", glyph);
    if (!ascii[c])
        ascii[c] = FC_GetWidth(bodyFont, "%s", glyph);
    return ascii[c];
}

static void drawReader(const TextReader *r, const char *name, bool ok, int step, const ReaderSearch *search) {
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_Color accent = config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR;
    SDL_Color panel = config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT;
    SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawRect(RENDERER, 0, 0, 1280, 40, config_dark_theme ? STATUS_BAR_DARK : STATUS_BAR_LIGHT);
    SDL_DrawRect(RENDERER, 0, 40, 1280, 100, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);
    StatusBar_DisplayTime();
    SDL_DrawImage(RENDERER, icon_back, 40, 66);
    if (search->query[0]) {
        SDL_DrawLabel(Roboto_small, 120, 51, 480, WHITE, name, false);
        char label[320];
        snprintf(label, sizeof(label), "%s   %s", search->status ? search->status : "Find", search->query);
        SDL_DrawLabel(Roboto, 120, 89, 480, WHITE, label, false);
    } else
        SDL_DrawLabel(Roboto_large, 120, 90 - FC_GetLineHeight(Roboto_large) / 2, 480, WHITE, name, false);
    if (ok)
        Pad_Hint(PAD_A, 632, 90, 152, Roboto, WHITE, "Edit");
    char sizeLabel[32];
    Pad_Draw(PAD_ZL, 827, 90, 36);
    Pad_Draw(PAD_ZR, 1009, 90, 36);
    snprintf(sizeLabel, sizeof(sizeLabel), "%d pt", config_text_points[config_text_size]);
    SDL_DrawLabel(Roboto, 886, 90 - FC_GetLineHeight(Roboto) / 2, 96, WHITE, sizeLabel, false);
    if (ok && r->count)
        Pad_Hint(PAD_PLUS, 1080, 90, 196, Roboto, WHITE, "Find");
    SDL_DrawRect(RENDERER, 0, FOOTER, 1280, 720 - FOOTER, panel);
    Pad_Hint(PAD_B, 34, 682, 161, Roboto, ink, "Back");
    if (search->editError)
        SDL_DrawLabel(Roboto_small, 224, 669, 1020, ink, search->editError, false);
    if (!ok || !r->count) {
        SDL_DrawText(RENDERER, Roboto, 48, BODY_Y, ink,
                     ok ? "This file is empty." : "Could not read this file.");
    } else {
        uint32_t hitEnd = search->hit + strlen(search->query);
        for (int i = 0; i < r->count; ++i) {
            int y = BODY_Y + i * step;
            if (search->found && r->starts[r->top + i] < hitEnd && r->starts[r->top + i + 1] > search->hit) {
                SDL_DrawRect(RENDERER, 32, y - 2, BODY_WIDTH + 32, step, panel);
                SDL_DrawRect(RENDERER, 32, y - 2, 6, step, accent);
                TextSpan span = r->spans[i];
                if (span.right > span.left)
                    SDL_DrawRect(RENDERER, 48 + span.left, y + step - 5, span.right - span.left, 3, accent);
            }
            SDL_DrawText(RENDERER, bodyFont, 48, y, ink, r->lines[i]);
        }
        if (search->editError) {
            SDL_RenderPresent(RENDERER);
            return;
        }
        int y = 682 - FC_GetLineHeight(Roboto_small) / 2;
        if (search->query[0]) {
            Pad_Hint(PAD_Y, 218, 682, 165, Roboto_small, accent, "Prev hit");
            Pad_Hint(PAD_X, 405, 682, 165, Roboto_small, accent, "Next hit");
        } else
            Pad_Hint(PAD_VERTICAL, 224, 682, 350, Roboto_small, ink, "Scroll");
        if (r->end == r->size)
            SDL_DrawText(RENDERER, Roboto_small, 592, y, ink, "End of file");
        else
            SDL_DrawTextf(RENDERER, Roboto_small, 592, y, ink, "%u%%",
                          (unsigned)((uint64_t)r->end * 100 / r->size));
        SDL_DrawRect(RENDERER, 0, FOOTER, (int)((uint64_t)r->end * 1280 / r->size), 4, accent);
        Pad_Hint(PAD_L, 907, 682, 165, Roboto, r->top ? accent : ink, "Prev");
        Pad_Hint(PAD_R, 1097, 682, 175, Roboto, r->end < r->size ? accent : ink, "Next");
    }
    SDL_RenderPresent(RENDERER);
}

void Menu_ReadText(const char *path) {
    bodyFont = fontForSize(config_text_size);
    if (!bodyFont) {
        config_text_size = TEXT_MEDIUM;
        bodyFont = Roboto;
    }
    int initialSize = config_text_size;
    int step = FC_GetLineHeight(bodyFont) + 7;
    int rows = SDL_clamp((FOOTER - BODY_Y) / step, 1, TEXT_ROWS);
    TextReader *r = malloc(sizeof(*r));
    bool ok = r && Text_Open(r, path, rows, BODY_WIDTH, glyphWidth);
    TouchInfo touch = {0};
    Uint32 lastDraw = 0, repeat = 0;
    bool redraw = true;
    ReaderSearch search = {0};
    int dragY = 0;
    while (AppRunning()) {
        Input_Update();
        Touch_Process(&touch);
        uint32_t input = Input_KeysDown();
        bool tap = touch.state == TouchEnded && touch.tapType != TapNone;
        if ((input & KEY_B) || (tap && (tapped_inside(touch, 0, 40, 114, 139) ||
                                       tapped_inside(touch, 0, FOOTER, 200, 720))))
            break;

        if (tap || input)
            search.editError = NULL;
        if (ok && ((input & KEY_A) || (tap && tapped_inside(touch, 610, 40, 784, 139)))) {
            uint32_t pos = r->starts[r->top];
            if (search.found && search.hit >= pos && search.hit < r->end)
                pos = search.hit;
            Text_Close(r);
            search = (ReaderSearch){0};
            search.editError = Menu_EditText(path, false, &pos);
            ok = Text_Open(r, path, rows, BODY_WIDTH, glyphWidth);
            pollTime = drawTime = SDL_GetTicks();
            if (ok && pos && Text_Seek(r, pos, findProgress) == FIND_ERROR)
                ok = false;
            Touch_Init(&touch);
            redraw = true;
            continue;
        }
        if (tap && tapped_inside(touch, 785, 40, 858, 139))
            input |= KEY_ZL;
        if (tap && tapped_inside(touch, 975, 40, 1049, 139))
            input |= KEY_ZR;
        bool cycle = tap && tapped_inside(touch, 859, 40, 974, 139);
        if (ok && (cycle || (input & (KEY_ZL | KEY_ZR)))) {
            int old = config_text_size;
            int size = cycle ? (old + 1) % TEXT_SIZE_COUNT :
                       SDL_clamp(old + ((input & KEY_ZR) ? 1 : -1), 0, TEXT_SIZE_COUNT - 1);
            FC_Font *candidate = size != old ? fontForSize(size) : NULL;
            if (candidate) {
                FC_Font *previousFont = bodyFont;
                bodyFont = candidate;
                config_text_size = size;
                int newStep = FC_GetLineHeight(bodyFont) + 7;
                int newRows = SDL_clamp((FOOTER - BODY_Y) / newStep, 1, TEXT_ROWS);
                pollTime = drawTime = SDL_GetTicks();
                if (Text_Reflow(r, newRows, BODY_WIDTH, glyphWidth, findProgress) == FIND_MATCH) {
                    releaseBodyFont(previousFont);
                    rows = newRows;
                    step = newStep;
                } else {
                    releaseBodyFont(candidate);
                    bodyFont = previousFont;
                    config_text_size = old;
                }
                redraw = true;
            }
        }

        bool find = (input & KEY_PLUS) || (tap && tapped_inside(touch, 1050, 40, 1279, 139));
        bool previous = (input & KEY_Y) || (tap && tapped_inside(touch, 201, FOOTER, 389, 719));
        bool next = (input & KEY_X) || (tap && tapped_inside(touch, 390, FOOTER, 579, 719));
        if (ok && r->count && (find || (search.query[0] && (previous || next)))) {
            if (find) {
                char query[256];
                if (OSK_Display("Find in file", search.query, query)) {
                    search = (ReaderSearch){0};
                    r->hitStart = r->hitEnd = 0;
                    strcpy(search.query, query);
                    findInReader(r, &search, false);
                }
            } else
                findInReader(r, &search, previous);
            Touch_Init(&touch);
            redraw = true;
            continue;
        }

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
            drawReader(r, Utils_Basename(path), ok, step, &search);
            lastDraw = now;
            redraw = false;
        } else
            SDL_Delay(5);
    }
    if (r) {
        Text_Close(r);
        free(r);
    }
    releaseBodyFont(bodyFont);
    bodyFont = NULL;
    if (config_text_size != initialSize)
        Config_Save(config_dark_theme, config_sort_by);
}
