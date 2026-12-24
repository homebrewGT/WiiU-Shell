#include <math.h>
#include <stdbool.h>
#include <whb/proc.h>

#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "dirbrowse.h"
#include "menu_settings.h"
#include "state.h"
#include "status_bar.h"
#include "textures.h"
#include "touch_helper.h"
#include "utils.h"

static bool displayAbout;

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

static int confirm_width = 0, confirm_height = 0;
static int dialog_width = 0, dialog_height = 0;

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

        SDL_RenderPresent(RENDERER);

        if (!waitForSettingsInput(&touchInfo))
            break;
        uint32_t kDown = Input_KeysDown();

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
        Listing_Sort(&listing, config_sort_by);
        position = 0;
    }
}

static void Menu_ControlAboutDialog(uint32_t input) {
    if ((input & KEY_A) || (input & KEY_B))
        displayAbout = false;
}

static void Menu_TouchAboutDialog(TouchInfo touchInfo) {
    if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
        // Touched outside
        if (tapped_outside(touchInfo, (1280 - dialog_width) / 2, (720 - dialog_height) / 2, (1280 + dialog_width) / 2, (720 + dialog_height) / 2))
            displayAbout = false;
        // Confirm Button
        if (tapped_inside(touchInfo, 1010 - confirm_width, (720 - dialog_height) / 2 + 225, 1050 + confirm_width, (720 - dialog_height) / 2 + 265 + confirm_height))
            displayAbout = false;
    }
}

static void Menu_DisplayAboutDialog(void) {
    int text1_width = 0, text2_width = 0, text3_width = 0, text4_width = 0, text5_width = 0;
    text1_width = FC_GetWidth(Roboto_small, "WiiU Shell vX.X.X");
    text2_width = FC_GetWidth(Roboto_small, "Author: Joel16");
    text3_width = FC_GetWidth(Roboto_small, "Graphics: Preetisketch and CyanogenMod/LineageOS contributors");
    text4_width = FC_GetWidth(Roboto_small, "Touch screen: StevenMattera");
    text5_width = FC_GetWidth(Roboto_small, "E-Book Reader: rock88");

    confirm_width = FC_GetWidth(Roboto, "OK");
    confirm_height = FC_GetHeight(Roboto, "OK");

    SDL_QueryTexture(dialog, NULL, NULL, &dialog_width, &dialog_height);

    SDL_DrawImage(RENDERER, config_dark_theme ? dialog_dark : dialog, ((1280 - (dialog_width)) / 2), ((720 - (dialog_height)) / 2));
    SDL_DrawText(RENDERER, Roboto, ((1280 - (dialog_width)) / 2) + 80, ((720 - (dialog_height)) / 2) + 45, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, "About");
    SDL_DrawTextf(RENDERER, Roboto_small, ((1280 - (text1_width)) / 2), ((720 - (dialog_height)) / 2) + 70, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "WiiU Shell v%d.%d.%d", VERSION_MAJOR, VERSION_MINOR, VERSION_MICRO);
    SDL_DrawText(RENDERER, Roboto_small, ((1280 - (text2_width)) / 2), ((720 - (dialog_height)) / 2) + 100, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Author: Joel16");
    SDL_DrawText(RENDERER, Roboto_small, ((1280 - (text3_width)) / 2), ((720 - (dialog_height)) / 2) + 130, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Graphics: Preetisketch and CyanogenMod/LineageOS contributors");
    SDL_DrawText(RENDERER, Roboto_small, ((1280 - (text4_width)) / 2), ((720 - (dialog_height)) / 2) + 160, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Touch screen: StevenMattera");
    SDL_DrawText(RENDERER, Roboto_small, ((1280 - (text5_width)) / 2), ((720 - (dialog_height)) / 2) + 190, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "E-Book Reader: rock88");

    SDL_DrawRect(RENDERER, (1030 - (confirm_width)) - 20, (((720 - (dialog_height)) / 2) + 245) - 20, confirm_width + 40, confirm_height + 40, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    SDL_DrawText(RENDERER, Roboto, 1030 - (confirm_width), ((720 - (dialog_height)) / 2) + 245, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, "OK");
}

void Menu_DisplaySettings(void) {
    int selection = 0, max_items = 2, height = 0;
    TouchInfo touchInfo;
    Touch_Init(&touchInfo);

    int title_height = 0;
    title_height = FC_GetHeight(Roboto_large, "Settings");

    const char *main_menu_items[] =
            {
                    "Sorting options",
                    "Dark theme",
                    "About"};

    int toggle_button_width = 0, toggle_button_height = 0; //1180
    SDL_QueryTexture(icon_toggle_on, NULL, NULL, &toggle_button_width, &toggle_button_height);

    displayAbout = false;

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

        if (displayAbout)
            Menu_DisplayAboutDialog();

        SDL_RenderPresent(RENDERER);

        if (!waitForSettingsInput(&touchInfo))
            break;
        uint32_t kDown = Input_KeysDown();

        if (displayAbout) {
            Menu_ControlAboutDialog(kDown);
            Menu_TouchAboutDialog(touchInfo);
        } else {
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
                        displayAbout = true;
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
                            displayAbout = true;
                            break;
                    }

                }
            }
        }
    }

    MENU_DEFAULT_STATE = MENU_STATE_HOME;
}