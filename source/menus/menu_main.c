#include <string.h>

#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "dirbrowse.h"
#include "input_helper.h"
#include "menu_main.h"
#include "menu_options.h"
#include "menu_settings.h"
#include "menu_scan.h"
#include "state.h"
#include "status_bar.h"
#include "storage.h"
#include "textures.h"
#include "touch_helper.h"

#define MENUBAR_X_BOUNDARY 0
static float menubar_x = -400.0;
enum { SIDE_USAGE, SIDE_BOOKMARKS, SIDE_SETTINGS, SIDE_EXIT, SIDE_COUNT };
enum { SIDE_TOP = 370, SIDE_HEIGHT = 85, SIDE_ICON_X = 52, SIDE_TEXT_X = 100 };
static int sideSelection;

static void openMenuBar(void) {
    Storage_Refresh();
    menubar_x = -400;
    sideSelection = SIDE_SETTINGS;
    MENU_DEFAULT_STATE = MENU_STATE_MENUBAR;
}

static void AnimateMenuBar(float delta_time) {
    menubar_x += 4000.0f * (delta_time * 0.001);

    if (menubar_x > 0)
        menubar_x = MENUBAR_X_BOUNDARY;
}

static void Menu_ControlMenuBar(uint32_t input, TouchInfo touchInfo) {
    if (input & (KEY_MINUS | KEY_B)) {
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
        return;
    }
    if (input & KEY_UP)
        sideSelection = (sideSelection + SIDE_COUNT - 1) % SIDE_COUNT;
    else if (input & KEY_DOWN)
        sideSelection = (sideSelection + 1) % SIDE_COUNT;

    bool activate = input & KEY_A;
    if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
        if (touchInfo.firstTouch.px >= menubar_x + 400) {
            MENU_DEFAULT_STATE = MENU_STATE_HOME;
            return;
        }
        if (tapped_inside(touchInfo, menubar_x + 10, SIDE_TOP, menubar_x + 390, SIDE_TOP + SIDE_COUNT * SIDE_HEIGHT - 1)) {
            sideSelection = (touchInfo.firstTouch.py - SIDE_TOP) / SIDE_HEIGHT;
            activate = true;
        }
    }
    if (activate) {
        if (sideSelection == SIDE_USAGE) {
            MENU_DEFAULT_STATE = MENU_STATE_HOME;
            Menu_Usage();
        } else if (sideSelection == SIDE_BOOKMARKS) {
            MENU_DEFAULT_STATE = MENU_STATE_HOME;
            Menu_Bookmarks();
        } else if (sideSelection == SIDE_EXIT) {
            MENU_DEFAULT_STATE = MENU_STATE_HOME;
            App_RequestExit();
        } else
            MENU_DEFAULT_STATE = MENU_STATE_SETTINGS;
    }
}

static void Menu_DisplayMenuBar(void) {
    static const struct {
        NavigationIcon icon;
        const char *label;
    } actions[SIDE_COUNT] = {
        [SIDE_USAGE] = {NAV_USAGE, "Storage analyzer"},
        [SIDE_BOOKMARKS] = {NAV_BOOKMARKS, "Bookmarks"},
        [SIDE_SETTINGS] = {NAV_SETTINGS, "Settings"},
        [SIDE_EXIT] = {NAV_EXIT, "Exit"},
    };
    int left = (int)menubar_x;
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_Color muted = config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT;
    SDL_Color highlight = config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT;
    int halfLine = FC_GetLineHeight(Roboto) / 2;

    SDL_DrawRect(RENDERER, left, 0, 400, 720, config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawRect(RENDERER, left + 400, 0, 1, 720, muted);
    SDL_DrawImage(RENDERER, bg_header, left, 0);
    SDL_DrawLabel(Roboto, left + 15, 182 - halfLine, 370, WHITE, SHELL_APP_NAME, false);

    Textures_DrawNavigation(NAV_SD, left + SIDE_ICON_X, 284);
    SDL_DrawLabel(Roboto, left + SIDE_TEXT_X, 269 - halfLine, 282, ink, "External storage", false);
    SDL_DrawLabel(Roboto_small, left + SIDE_TEXT_X, 298 - FC_GetLineHeight(Roboto_small) / 2,
                  282, muted, "sdmc", false);
    SDL_DrawRect(RENDERER, left + 24, 351, 352, 1, highlight);
    for (int i = 0; i < SIDE_COUNT; ++i) {
        int y = SIDE_TOP + i * SIDE_HEIGHT;
        int center = y + SIDE_HEIGHT / 2;
        if (i == sideSelection)
            SDL_DrawRect(RENDERER, left + 10, y, 380, SIDE_HEIGHT, highlight);
        Textures_DrawNavigation(actions[i].icon, left + SIDE_ICON_X, center);
        SDL_DrawLabel(Roboto, left + SIDE_TEXT_X, center - halfLine, 282, ink, actions[i].label, false);
    }
}

static void Menu_ControlHome(uint32_t input, TouchInfo *gesture) {
    const TouchInfo touchInfo = *gesture;
    static BrowserTap lastTap;
    bool dual = Dirbrowse_Split();
    bool tap = touchInfo.state == TouchEnded && touchInfo.tapType != TapNone;
    int x = touchInfo.firstTouch.px, y = touchInfo.firstTouch.py;
    int button = dual ? 102 : FileOptions_HasClipboard() ? 554 : 794;
    if ((input & KEY_L) || (tap && tapped_inside(touchInfo, button, 40, button + 169, 139))) {
        lastTap.pending = false;
        if (!Dirbrowse_ToggleSplit())
            FileOptions_Notify("Not enough memory for a second panel");
        return;
    }
    if (dual && (input & (KEY_LEFT | KEY_RIGHT))) {
        lastTap.pending = false;
        Dirbrowse_Focus((input & KEY_RIGHT) != 0);
        return;
    }
    int listTop = dual ? PANEL_LIST_Y : FILE_LIST_Y;
    int checkEdge = dual ? 62 : 80;
    int hitY = y;
    if (dual && touchInfo.state != TouchNone && y >= FILE_LIST_Y) {
        bool right = x >= PANEL_WIDTH;
        if (right != Dirbrowse_Right() && (touchInfo.state == TouchStart || tap)) {
            Dirbrowse_Focus(right);
            lastTap.pending = false;
        }
        if (right)
            x -= PANEL_WIDTH;
        if (y < listTop) {
            lastTap.pending = false;
            return;
        }
        hitY = FILE_LIST_Y + ((y - listTop) / PANEL_ROW_H) * FILE_ROW_HEIGHT;
    }
    // Cancel before any command can change the folder, selection or screen.
    if (input || touchInfo.tapType != TapShort || x < checkEdge || y < listTop)
        lastTap.pending = false;

    if (FileOptions_HasClipboard() && ((input & KEY_R) ||
        (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
         tapped_inside(touchInfo, 730, 40, 975, 139)))) {
        FileOptions_Paste();
        return;
    }
    if ((input & KEY_PLUS) || (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
                              tapped_inside(touchInfo, 980, 40, 1179, 139))) {
        Menu_Search();
        return;
    }
    if (input & KEY_MINUS) {
        openMenuBar();
        return;
    }

    if (listing.count && (input & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT))) {
        int index = browserView.selected;
        if (input & KEY_LEFT)
            index = 0;
        else if (input & KEY_RIGHT)
            index = listing.count - 1;
        else if (input & KEY_UP)
            index = index ? index - 1 : listing.count - 1;
        else if (input & KEY_DOWN)
            index = (index + 1) % listing.count;
        BrowserView_Select(&browserView, index, listing.count);
    }
    if (input & (KEY_ZL | KEY_ZR))
        FileOptions_SelectAll(input & KEY_ZR);
    else if (input & KEY_X)
        MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
    else if (input & KEY_Y)
        FileOptions_ToggleSelection();
    else if (input & KEY_A)
        Dirbrowse_OpenFile();
    else if (input & KEY_B)
        Dirbrowse_Navigate(true);
    static BrowserView dragStart;
    if (touchInfo.state == TouchStart)
        dragStart = browserView;
    if (input)
        return;

    if (touchInfo.state == TouchMoving && touchInfo.tapType == TapLong &&
        x >= checkEdge && y >= listTop) {
        int index = BrowserView_HitTest(browserView, hitY, listing.count);
        if (index >= 0 && strcmp(listing.items[index].name, "..")) {
            BrowserView_Select(&browserView, index, listing.count);
            Touch_Consume(gesture);
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
        }
    } else if (touchInfo.state == TouchMoving && touchInfo.tapType == TapNone &&
               tapped_inside(touchInfo, 0, listTop, 1280, 719)) {
        int pixels = (int)touchInfo.firstTouch.py - (int)touchInfo.prevTouch.py;
        if (dual)
            pixels = pixels / PANEL_ROW_H * FILE_ROW_HEIGHT;
        browserView = BrowserView_Drag(dragStart, pixels, listing.count);
    } else if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
        if (tapped_inside(touchInfo, (1260 - 64), 58, (1260 - 64) + 64, (58 + 64))) {
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
        } else if (tapped_inside(touchInfo, 20, 66, 68, 114)) {
            openMenuBar();
        } else {
            int index = BrowserView_HitTest(browserView, hitY, listing.count);
            if (index < 0) {
                lastTap.pending = false;
                return;
            }
            BrowserView_Select(&browserView, index, listing.count);

            if (x < checkEdge) {
                FileOptions_ToggleSelection();
            } else if (touchInfo.tapType == TapShort && BrowserView_DoubleTap(&lastTap, index, SDL_GetTicks())) {
                Dirbrowse_OpenFile();
            }
        }
    }
}

void Menu_Main(void) {
    TouchInfo touchInfo;
    Touch_Init(&touchInfo);

    Dirbrowse_PopulateFiles(false);
    Uint32 lastDraw = SDL_GetTicks(), nextRepeat = 0;
    bool redraw = true;
    while (AppRunning()) {
        Uint32 now = SDL_GetTicks();
        Input_Update();
        Touch_Process(&touchInfo);
        uint32_t input = Input_KeysDown();
        uint32_t vertical = Input_KeysHeld() & (KEY_UP | KEY_DOWN);
        if (input & (KEY_UP | KEY_DOWN))
            nextRepeat = now + 320;
        else if (vertical && MENU_DEFAULT_STATE == MENU_STATE_HOME && SDL_TICKS_PASSED(now, nextRepeat)) {
            input |= vertical;
            nextRepeat = now + 75;
        }

        if (input || touchInfo.state != TouchNone) {
            switch (MENU_DEFAULT_STATE) {
                case MENU_STATE_HOME: Menu_ControlHome(input, &touchInfo); break;
                case MENU_STATE_OPTIONS: Menu_ControlOptions(input, touchInfo); break;
                case MENU_STATE_DELETE_DIALOG: Menu_ControlDeleteDialog(input, touchInfo); break;
                case MENU_STATE_MENUBAR: Menu_ControlMenuBar(input, touchInfo); break;
            }
            redraw = true;
        }
        if (MENU_DEFAULT_STATE == MENU_STATE_SETTINGS) {
            Menu_DisplaySettings();
            Touch_Init(&touchInfo);
            redraw = true;
            continue;
        }
        if (MENU_DEFAULT_STATE == MENU_STATE_MENUBAR && menubar_x < 0) {
            AnimateMenuBar(SDL_min(now - lastDraw, 17));
            redraw = true;
        }

        // Keep polling input while idle. Refresh the clock and battery once a second.
        if (!redraw && now - lastDraw < 1000) {
            SDL_Delay(5);
            continue;
        }
        lastDraw = now;
        redraw = false;
        SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
        SDL_DrawRect(RENDERER, 0, 0, 1280, 40, config_dark_theme ? STATUS_BAR_DARK : STATUS_BAR_LIGHT);
        SDL_DrawRect(RENDERER, 0, 40, 1280, 100, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);
        StatusBar_DisplayTime();
        FileOptions_DisplayNotice();
        Dirbrowse_DisplayFiles();
        switch (MENU_DEFAULT_STATE) {
            case MENU_STATE_OPTIONS: Menu_DisplayOptions(); break;
            case MENU_STATE_DELETE_DIALOG: Menu_DisplayDeleteDialog(); break;
            case MENU_STATE_MENUBAR: Menu_DisplayMenuBar(); break;
        }
        SDL_RenderPresent(RENDERER);
    }
    Dirbrowse_CloseSplit();
    Storage_Shutdown();
    FileOptions_Shutdown();
}
