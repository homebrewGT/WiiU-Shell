#include <math.h>
#include <stdbool.h>
#include <whb/proc.h>

#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "dirbrowse.h"
#include "menu_settings.h"
#include "menu_guide.h"
#include "controls.h"
#include "state.h"
#include "status_bar.h"
#include "textures.h"
#include "touch_helper.h"
#include "utils.h"

static bool waitForSettingsInput(TouchInfo *touch) {
    Uint32 start = SDL_GetTicks();
    while (AppRunning()) {
        Input_Update();
        Touch_Process(touch);
        if (Input_KeysDown() || touch->state == TouchStart || touch->state == TouchEnded ||
            SDL_GetTicks() - start >= 1000)
            return true;
        SDL_Delay(5);
    }
    return false;
}

static void Save_SortConfig(int selection) {
    if (selection < 0 || selection > 3 || selection == config_sort_by)
        return;
    config_sort_by = selection;
    Config_Save(config_dark_theme, config_sort_by);
}

static void Menu_DisplaySortSettings(void) {
    int oldSort = config_sort_by;
    int selection = oldSort, max_items = 3, height = 0;
    TouchInfo touchInfo;
    Touch_Init(&touchInfo);

    int title_height = 0;
    title_height = FC_GetHeight(Roboto_large, "Settings");

    const char *main_menu_items[] =
            {
                    "By name (ascending)",
                    "By name (descending)",
                    "By size (largest first)",
                    "By size (smallest first)"};

    int radio_button_width = 0, radio_button_height = 0; // 1180
    SDL_QueryTexture(icon_radio_dark_on, NULL, NULL, &radio_button_width, &radio_button_height);

    while (AppRunning()) {
        SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
        SDL_DrawRect(RENDERER, 0, 0, 1280, 40, config_dark_theme ? STATUS_BAR_DARK : STATUS_BAR_LIGHT); // Status bar
        SDL_DrawRect(RENDERER, 0, 40, 1280, 100, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);   // Menu bar

        StatusBar_DisplayTime();

        SDL_DrawImage(RENDERER, icon_back, 40, 66);
        SDL_DrawText(RENDERER, Roboto_large, 128, 40 + ((100 - title_height) / 2), WHITE, "Sorting Options");

        int printed = 0; // Print counter

        for (int i = 0; i < max_items + 1; i++) {
            if (printed == FILES_PER_PAGE)
                break;

            if (selection < FILES_PER_PAGE || i > (selection - FILES_PER_PAGE)) {
                if (i == selection)
                    SDL_DrawRect(RENDERER, 0, 140 + (73 * printed), 1280, 73, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);

                height = FC_GetHeight(Roboto, main_menu_items[i]);
                SDL_DrawText(RENDERER, Roboto, 40, 140 + ((73 - height) / 2) + (73 * printed), config_dark_theme ? WHITE : BLACK, main_menu_items[i]);

                printed++;
            }
        }

        config_sort_by == 0 ? SDL_DrawImage(RENDERER, config_dark_theme ? icon_radio_dark_on : icon_radio_on, (1170 - radio_button_width), 152) : SDL_DrawImage(RENDERER, config_dark_theme ? icon_radio_dark_off : icon_radio_off, (1170 - radio_button_width), 152);

        config_sort_by == 1 ? SDL_DrawImage(RENDERER, config_dark_theme ? icon_radio_dark_on : icon_radio_on, (1170 - radio_button_width), 225) : SDL_DrawImage(RENDERER, config_dark_theme ? icon_radio_dark_off : icon_radio_off, (1170 - radio_button_width), 225);

        config_sort_by == 2 ? SDL_DrawImage(RENDERER, config_dark_theme ? icon_radio_dark_on : icon_radio_on, (1170 - radio_button_width), 298) : SDL_DrawImage(RENDERER, config_dark_theme ? icon_radio_dark_off : icon_radio_off, (1170 - radio_button_width), 298);

        config_sort_by == 3 ? SDL_DrawImage(RENDERER, config_dark_theme ? icon_radio_dark_on : icon_radio_on, (1170 - radio_button_width), 371) : SDL_DrawImage(RENDERER, config_dark_theme ? icon_radio_dark_off : icon_radio_off, (1170 - radio_button_width), 371);

        Pad_Hint(PAD_A, 845, 90, 224, Roboto, WHITE, "Choose");
        Pad_Hint(PAD_B, 1080, 90, 186, Roboto, WHITE, "Back");
        SDL_RenderPresent(RENDERER);

        if (!waitForSettingsInput(&touchInfo))
            break;
        uint32_t kDown = Input_KeysDown();
        if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
            tapped_inside(touchInfo, 804, 40, 1279, 139))
            kDown |= touchInfo.firstTouch.px >= 1060 ? KEY_B : KEY_A;

        if (kDown & KEY_B)
            break;

        if ((kDown & KEY_DDOWN) || (kDown & KEY_LSTICK_DOWN) || (kDown & KEY_RSTICK_DOWN))
            selection++;
        else if ((kDown & KEY_DUP) || (kDown & KEY_LSTICK_UP) || (kDown & KEY_RSTICK_UP))
            selection--;

        Utils_SetMax(&selection, 0, max_items);
        Utils_SetMin(&selection, max_items, 0);

        if (kDown & KEY_A)
            Save_SortConfig(selection);

        if (touchInfo.state == TouchStart) {
            int touch_selection = floor(((double) touchInfo.firstTouch.py - 140) / 73);

            if (touch_selection >= 0 && touch_selection <= max_items)
                selection = touch_selection;
        } else if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
            if (tapped_inside(touchInfo, 40, 66, 108, 114))
                break;
            else if (touchInfo.firstTouch.py >= 140) {
                int tapped_selection = floor(((double) touchInfo.firstTouch.py - 140) / 73);
                Save_SortConfig(tapped_selection);
            }
        }
    }
    if (oldSort != config_sort_by) {
        Dirbrowse_SortPanels();
    }
}

static void Menu_DisplayAbout(void) {
    static const char *const credits[][2] = {
        {"NX-Shell and 3DShell", "Joel16"},
        {"Wii U port", "rw-r-r-0644 and Xpl0itU"},
        {"Enhanced developers", "huma_dawii and OpenAI Codex (AI assistant)"},
        {"License", "GNU General Public License v3 (GPL-3.0)"},
        {"Graphics", "Preetisketch and CyanogenMod / LineageOS contributors"},
        {"Touch controls", "StevenMattera"},
        {"E-book reader", "rock88"},
        {"Icon and RPX support", "FlameKat53 and GaryOderNichts"}
    };
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_Color accent = config_dark_theme ? SDL_MakeColour(99, 214, 201, 255) : STATUS_BAR_LIGHT;
    SDL_Color panel = config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT;
    TouchInfo touch = {0};
    while (AppRunning()) {
        SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
        SDL_DrawRect(RENDERER, 0, 0, 1280, 40, config_dark_theme ? STATUS_BAR_DARK : STATUS_BAR_LIGHT);
        SDL_DrawRect(RENDERER, 0, 40, 1280, 100, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);
        StatusBar_DisplayTime();
        SDL_DrawImage(RENDERER, icon_back, 40, 66);
        SDL_DrawText(RENDERER, Roboto_large, 128, 90 - FC_GetLineHeight(Roboto_large) / 2, WHITE, "About");
        SDL_DrawText(RENDERER, Roboto_large, 48, 153, ink, SHELL_APP_NAME);
        SDL_DrawText(RENDERER, Roboto, 48, 196, accent, "Version " SHELL_VERSION);
        for (size_t i = 0; i < SDL_arraysize(credits); ++i) {
            int y = 262 + i * 49 - FC_GetLineHeight(Roboto_small) / 2;
            SDL_DrawLabel(Roboto_small, 48, y, 294, accent, credits[i][0], false);
            SDL_DrawLabel(Roboto_small, 362, y, 870, ink, credits[i][1], false);
        }
        SDL_DrawRect(RENDERER, 0, 644, 1280, 76, panel);
        Pad_Hint(PAD_B, 48, 682, 220, Roboto, ink, "Back");
        SDL_RenderPresent(RENDERER);
        if (!waitForSettingsInput(&touch) || (Input_KeysDown() & (KEY_A | KEY_B)) ||
            (touch.state == TouchEnded && touch.tapType != TapNone &&
             (tapped_inside(touch, 0, 40, 114, 139) || tapped_inside(touch, 0, 644, 200, 720))))
            break;
    }
}

void Menu_DisplaySettings(void) {
    int selection = 0, max_items = 3, height = 0;
    TouchInfo touchInfo;
    Touch_Init(&touchInfo);

    int title_height = 0;
    title_height = FC_GetHeight(Roboto_large, "Settings");

    const char *main_menu_items[] =
            {
                    "Sorting options",
                    "Dark theme",
                    "About",
                    "GamePad controls"};

    int toggle_button_width = 0, toggle_button_height = 0; //1180
    SDL_QueryTexture(icon_toggle_on, NULL, NULL, &toggle_button_width, &toggle_button_height);

    while (AppRunning()) {
        SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
        SDL_DrawRect(RENDERER, 0, 0, 1280, 40, config_dark_theme ? STATUS_BAR_DARK : STATUS_BAR_LIGHT); // Status bar
        SDL_DrawRect(RENDERER, 0, 40, 1280, 100, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);   // Menu bar

        StatusBar_DisplayTime();

        SDL_DrawImage(RENDERER, icon_back, 40, 66);
        SDL_DrawText(RENDERER, Roboto_large, 128, 40 + ((100 - title_height) / 2), WHITE, "Settings");

        int printed = 0; // Print counter

        for (int i = 0; i < max_items + 1; i++) {
            if (printed == FILES_PER_PAGE)
                break;

            if (selection < FILES_PER_PAGE || i > (selection - FILES_PER_PAGE)) {
                if (i == selection)
                    SDL_DrawRect(RENDERER, 0, 140 + (73 * printed), 1280, 73, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);

                if (config_dark_theme)
                    SDL_DrawImage(RENDERER, config_dark_theme ? icon_toggle_dark_on : icon_toggle_off, 1180 - toggle_button_width, 213 + ((73 - toggle_button_height) / 2));
                else
                    SDL_DrawImage(RENDERER, config_dark_theme ? icon_toggle_on : icon_toggle_off, 1180 - toggle_button_width, 213 + ((73 - toggle_button_height) / 2));

                height = FC_GetHeight(Roboto, main_menu_items[i]);
                SDL_DrawText(RENDERER, Roboto, 40, 140 + ((73 - height) / 2) + (73 * printed), config_dark_theme ? WHITE : BLACK, main_menu_items[i]);

                printed++;
            }
        }

        Pad_Hint(PAD_A, 845, 90, 224, Roboto, WHITE, "Choose");
        Pad_Hint(PAD_B, 1080, 90, 186, Roboto, WHITE, "Back");
        SDL_RenderPresent(RENDERER);

        if (!waitForSettingsInput(&touchInfo))
            break;
        uint32_t kDown = Input_KeysDown();
        if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
            tapped_inside(touchInfo, 804, 40, 1279, 139))
            kDown |= touchInfo.firstTouch.px >= 1060 ? KEY_B : KEY_A;

        if (kDown & KEY_B)
            break;

        if ((kDown & KEY_DDOWN) || (kDown & KEY_LSTICK_DOWN) || (kDown & KEY_RSTICK_DOWN))
            selection++;
        else if ((kDown & KEY_DUP) || (kDown & KEY_LSTICK_UP) || (kDown & KEY_RSTICK_UP))
            selection--;

        Utils_SetMax(&selection, 0, max_items);
        Utils_SetMin(&selection, max_items, 0);

        if (kDown & KEY_A) {
            switch (selection) {
                case 0:
                    Menu_DisplaySortSettings();
                    break;
                case 1:
                    config_dark_theme = !config_dark_theme;
                    Config_Save(config_dark_theme, config_sort_by);
                    break;
                case 2:
                    Menu_DisplayAbout();
                    break;
                case 3:
                    Menu_Guide();
                    break;
            }
        }

        if (touchInfo.state == TouchStart) {
            int touch_selection = floor(((double) touchInfo.firstTouch.py - 140) / 73);

            if (touch_selection >= 0 && touch_selection <= max_items)
                selection = touch_selection;
        } else if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
            if (tapped_inside(touchInfo, 40, 66, 108, 114))
                break;
            else if (touchInfo.firstTouch.py >= 140) {
                int tapped_selection = floor(((double) touchInfo.firstTouch.py - 140) / 73);

                switch (tapped_selection) {
                    case 0:
                        Menu_DisplaySortSettings();
                        break;
                    case 1:
                        config_dark_theme = !config_dark_theme;
                        Config_Save(config_dark_theme, config_sort_by);
                        break;
                    case 2:
                        Menu_DisplayAbout();
                        break;
                    case 3:
                        Menu_Guide();
                        break;
                }

            }
        }
    }

    MENU_DEFAULT_STATE = MENU_STATE_HOME;
}