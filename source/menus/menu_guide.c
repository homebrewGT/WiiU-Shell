#include "common.h"
#include "config.h"
#include "controls.h"
#include "menu_guide.h"
#include "state.h"
#include "status_bar.h"
#include "touch_helper.h"

typedef struct {
    PadButton key;
    const char *label;
} Shortcut;

static const Shortcut pages[][12] = {
    {
        {PAD_VERTICAL, "Highlight a file or folder"}, {PAD_HORIZONTAL, "Jump to first or last"},
        {PAD_A, "Open highlighted item"}, {PAD_B, "Go up a folder or back"},
        {PAD_X, "Open Actions"}, {PAD_Y, "Mark or unmark item"},
        {PAD_ZL, "Select all (up to 256)"}, {PAD_ZR, "Clear marks"},
        {PAD_L, "Split or return to one panel"}, {PAD_R, "Paste in the active folder"},
        {PAD_PLUS, "Search this folder"}, {PAD_MINUS, "Open sidebar and settings"}
    },
    {
        {PAD_A, "Edit from the reader"}, {PAD_PLUS, "Find in the reader"},
        {PAD_ZL, "Smaller reader text"}, {PAD_ZR, "Larger reader text"},
        {PAD_A, "Edit underlined text"}, {PAD_X, "Insert at the cursor"},
        {PAD_Y, "Line tools and Save a copy"}, {PAD_PLUS, "Save changes"},
        {PAD_ZL, "Undo"}, {PAD_ZR, "Redo"},
        {PAD_L, "Previous page"}, {PAD_R, "Next page"}
    }
};

static void drawGuide(int page) {
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_Color accent = config_dark_theme ? SDL_MakeColour(91, 217, 204, 255) : STATUS_BAR_LIGHT;
    SDL_Color panel = config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT;
    SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawRect(RENDERER, 0, 0, 1280, 40, config_dark_theme ? STATUS_BAR_DARK : STATUS_BAR_LIGHT);
    SDL_DrawText(RENDERER, Roboto_small, 34, 7, WHITE, SHELL_APP_NAME);
    StatusBar_DisplayTime();
    SDL_DrawRect(RENDERER, 0, 40, 1280, 94, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);
    SDL_DrawText(RENDERER, Roboto_large, 46, 66, WHITE, page ? "Reading and editing" : "GamePad controls");
    SDL_DrawText(RENDERER, Roboto, 1140, 70, WHITE, page ? "2 / 2" : "1 / 2");
    if (page) {
        SDL_DrawText(RENDERER, Roboto_small, 64, 145, accent, "READER");
        SDL_DrawText(RENDERER, Roboto_small, 64, 314, accent, "EDITOR");
        SDL_DrawRect(RENDERER, 56, 303, 1168, 1, panel);
    }
    SDL_DrawRect(RENDERER, 638, 155, 2, page ? 428 : 380, panel);
    for (int i = 0; i < 12; ++i) {
        const Shortcut *s = &pages[page][i];
        int x = 52 + (i % 2) * 624, cy = 182 + i / 2 * 65;
        if (page)
            cy = i < 4 ? 202 + i / 2 * 62 : 368 + (i / 2 - 2) * 62;
        Pad_Draw(s->key, x + 36, cy, 48);
        SDL_DrawLabel(Roboto, x + 92, cy - FC_GetLineHeight(Roboto) / 2, 471, ink, s->label, false);
    }
    if (page) {
        SDL_DrawLabel(Roboto_small, 56, 600, 1168, ink, "Tap to position the cursor. Drag to scroll. Reopen this guide in Settings > GamePad controls.", false);
    } else {
        SDL_DrawLabel(Roboto_small, 56, 563, 1168, accent, "Tap once to highlight, twice to open, or hold for Actions. Tap a checkbox to mark an item.", false);
        Pad_Hint(PAD_HORIZONTAL, 54, 613, 1156, Roboto_small, ink,
                 "Switch panels in split view. Copy and Move focus the other panel. Check the path before pasting.");
    }
    SDL_DrawRect(RENDERER, 0, 646, 1280, 74, panel);
    Pad_Hint(PAD_B, 46, 683, 252, Roboto, ink, "Close");
    if (page)
        Pad_Hint(PAD_L, 764, 683, 220, Roboto, ink, "Previous");
    Pad_Hint(PAD_A, 1030, 683, 221, Roboto, accent, page ? "Done" : "Next");
    SDL_RenderPresent(RENDERER);
}

void Menu_Guide(void) {
    TouchInfo touch = {0};
    int page = 0;
    bool redraw = true;
    Uint32 last = 0;
    while (AppRunning()) {
        if (redraw || SDL_GetTicks() - last >= 1000) {
            drawGuide(page);
            redraw = false;
            last = SDL_GetTicks();
        }
        Input_Update();
        Touch_Process(&touch);
        uint32_t k = Input_KeysDown();
        bool tap = touch.state == TouchEnded && touch.tapType != TapNone && touch.firstTouch.py >= 646;
        int x = touch.firstTouch.px;
        bool accept = (k & KEY_A) || (tap && x >= 990);
        if ((k & KEY_B) || (tap && x < 320) || (accept && page)) {
            if (!config_guide_seen) {
                config_guide_seen = true;
                Config_Save(config_dark_theme, config_sort_by);
            }
            break;
        }
        if (!page && (accept || (k & (KEY_R | KEY_RIGHT)))) {
            page = 1;
            redraw = true;
        } else if (page && ((k & (KEY_L | KEY_LEFT)) || (tap && x >= 736 && x < 990))) {
            page = 0;
            redraw = true;
        } else
            SDL_Delay(5);
    }
}
