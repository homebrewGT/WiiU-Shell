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
#include "textures.h"
#include "touch_helper.h"

#define MENUBAR_X_BOUNDARY 0
static float menubar_x = -400.0;
enum { SIDE_BOOKMARKS, SIDE_SETTINGS, SIDE_EXIT, SIDE_COUNT };
static int sideSelection;

static void openMenuBar(void) {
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
        if (tapped_inside(touchInfo, menubar_x + 10, 455, menubar_x + 390, 709)) {
            sideSelection = (touchInfo.firstTouch.py - 455) / 85;
            activate = true;
        }
    }
    if (activate) {
        if (sideSelection == SIDE_BOOKMARKS) {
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
    SDL_DrawRect(RENDERER, menubar_x, 0, 400, 720, config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawRect(RENDERER, menubar_x + 400, 0, 1, 720, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT);
    SDL_DrawImage(RENDERER, bg_header, menubar_x, 0);
    SDL_DrawLabel(Roboto, menubar_x + 15, 182 - FC_GetLineHeight(Roboto) / 2, 370, WHITE, SHELL_APP_NAME, false);
    SDL_DrawImage(RENDERER, config_dark_theme ? icon_sd_dark : icon_sd, menubar_x + 20, 254);
    SDL_DrawText(RENDERER, Roboto, menubar_x + 100, 254, config_dark_theme ? WHITE : BLACK, "External storage");
    SDL_DrawText(RENDERER, Roboto_small, menubar_x + 100, 284, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "sdmc");
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_DrawRect(RENDERER, menubar_x + 10, 455 + 85 * sideSelection, 380, 85,
                 config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    SDL_DrawImageScale(RENDERER, config_dark_theme ? icon_dir_dark : icon_dir, menubar_x + 20, 465, 64, 64);
    SDL_DrawLabel(Roboto, menubar_x + 100, 497 - FC_GetLineHeight(Roboto) / 2, 282, ink, "Bookmarks", false);
    SDL_DrawImage(RENDERER, config_dark_theme ? icon_settings_dark : icon_settings, menubar_x + 20, 550);
    SDL_DrawText(RENDERER, Roboto, menubar_x + 100, 582 - FC_GetLineHeight(Roboto) / 2, ink, "Settings");
    SDL_DrawText(RENDERER, Roboto, menubar_x + 100, 667 - FC_GetLineHeight(Roboto) / 2, ink, "Exit");
    // Door and arrow, aligned with the Settings icon.
    int x = (int)menubar_x + 32;
    SDL_DrawRect(RENDERER, x, 647, 4, 40, ink);
    SDL_DrawRect(RENDERER, x, 647, 22, 4, ink);
    SDL_DrawRect(RENDERER, x, 683, 22, 4, ink);
    SDL_DrawRect(RENDERER, x + 12, 665, 32, 4, ink);
    thickLineRGBA(RENDERER, x + 32, 655, x + 44, 667, 4, ink.r, ink.g, ink.b, 255);
    thickLineRGBA(RENDERER, x + 32, 679, x + 44, 667, 4, ink.r, ink.g, ink.b, 255);
}

static void Menu_HandleMultiSelect(void) {
    File *file = Dirbrowse_GetFileIndex(browserView.selected);
    char path[512];
    if (!file || !Listing_MakePath(path, cwd, file->name))
        return;

    if (strcmp(cwd, multi_select_dir))
        FileOptions_ResetSelection();
    int index = Dirbrowse_SelectionIndex(file);
    if (index >= 0) {
        --multi_select_index;
        memmove(multi_select_paths[index], multi_select_paths[multi_select_index], sizeof(multi_select_paths[0]));
    } else if (multi_select_index < MAX_SELECTED) {
        strcpy(multi_select_dir, cwd);
        strcpy(multi_select_paths[multi_select_index++], path);
    }
}

static void Menu_ControlHome(uint32_t input, TouchInfo *gesture) {
    const TouchInfo touchInfo = *gesture;
    static BrowserTap lastTap;
    // Cancel before any command can change the folder, selection or screen.
    if (input || touchInfo.tapType != TapShort || touchInfo.firstTouch.px <= 80 ||
        touchInfo.firstTouch.py < FILE_LIST_Y)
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
    if (input & KEY_X)
        MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
    else if (input & KEY_Y)
        Menu_HandleMultiSelect();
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
        touchInfo.firstTouch.px > 80 && touchInfo.firstTouch.py >= FILE_LIST_Y) {
        int index = BrowserView_HitTest(browserView, touchInfo.firstTouch.py, listing.count);
        if (index >= 0 && strcmp(listing.items[index].name, "..")) {
            BrowserView_Select(&browserView, index, listing.count);
            Touch_Consume(gesture);
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
        }
    } else if (touchInfo.state == TouchMoving && touchInfo.tapType == TapNone &&
               tapped_inside(touchInfo, 0, FILE_LIST_Y, 1280, 719)) {
        int pixels = (int)touchInfo.firstTouch.py - (int)touchInfo.prevTouch.py;
        browserView = BrowserView_Drag(dragStart, pixels, listing.count);
    } else if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
        if (tapped_inside(touchInfo, (1260 - 64), 58, (1260 - 64) + 64, (58 + 64))) {
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
        } else if (tapped_inside(touchInfo, 20, 66, 68, 114)) {
            openMenuBar();
        } else {
            int index = BrowserView_HitTest(browserView, touchInfo.firstTouch.py, listing.count);
            if (index < 0) {
                lastTap.pending = false;
                return;
            }
            BrowserView_Select(&browserView, index, listing.count);

            if (touchInfo.firstTouch.px <= 80) {
                Menu_HandleMultiSelect();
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
    FileOptions_Shutdown();
}
