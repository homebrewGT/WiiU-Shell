#include <stdbool.h>
#include <unistd.h>

#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "dirbrowse.h"
#include "fs.h"
#include "menu_options.h"
#include "osk.h"
#include "progress_bar.h"
#include "textures.h"
#include "utils.h"

static int delete_dialog_selection = 0, row = 0, column = 0;
static bool copy_status = false, cut_status = false;

static int delete_width = 0, delete_height = 0;
static int delete_confirm_width = 0, delete_confirm_height = 0;
static int delete_cancel_width = 0, delete_cancel_height = 0;

static int properties_ok_width = 0, properties_ok_height = 0;

static int options_cancel_width = 0, options_cancel_height = 0;

void FileOptions_ResetClipboard(void) {
    copy_status = cut_status = false;
    multi_select_index = 0;
    multi_select_dir[0] = 0;
}

static void refresh(void) {
    FileOptions_ResetClipboard();
    Dirbrowse_PopulateFiles(true);
    MENU_DEFAULT_STATE = MENU_STATE_HOME;
}

static void FileOptions_CreateFolder(void) {
    char name[256], path[512];
    if (OSK_Display("New folder", "", name) && Listing_MakePath(path, cwd, name) && !FS_MakeDir(path))
        refresh();
}

static void FileOptions_Rename(void) {
    File *file = Dirbrowse_GetFileIndex(position);
    char oldPath[512], newPath[512], name[256];
    if (!file || !Listing_MakePath(oldPath, cwd, file->name))
        return;
    if (OSK_Display("Rename", file->name, name) && Listing_MakePath(newPath, cwd, name) &&
        strcmp(oldPath, newPath) && !rename(oldPath, newPath))
        refresh();
}

// Take a snapshot before removing children so directory iteration stays valid.
static int removeTree(const char *path) {
    if (!FS_DirExists(path))
        return remove(path);

    Listing children = {0};
    char base[512], child[512];
    if (snprintf(base, sizeof(base), "%s/", path) >= sizeof(base) ||
        !Listing_Read(&children, base, false, -1, NULL))
        return -1;
    int result = 0;
    for (int i = 0; i < children.count && !result; ++i) {
        File *item = &children.items[i];
        if (!Listing_MakePath(child, base, item->name))
            result = -1;
        else
            result = item->isDir ? removeTree(child) : remove(child);
    }
    free(children.items);
    return result ? result : rmdir(path);
}

static void HandleDelete(void) {
    if (multi_select_index && !strcmp(multi_select_dir, cwd)) {
        for (int i = 0; i < multi_select_index; ++i)
            if (removeTree(multi_select_paths[i]))
                break;
    } else {
        File *file = Dirbrowse_GetFileIndex(position);
        char path[512];
        if (file && Listing_MakePath(path, cwd, file->name))
            removeTree(path);
    }
    refresh();
}

void Menu_ControlDeleteDialog(uint32_t input, TouchInfo touchInfo) {
    if ((input & KEY_RIGHT) || (input & KEY_LSTICK_RIGHT) || (input & KEY_RSTICK_RIGHT))
        delete_dialog_selection++;
    else if ((input & KEY_LEFT) || (input & KEY_LSTICK_LEFT) || (input & KEY_RSTICK_LEFT))
        delete_dialog_selection--;

    Utils_SetMax(&delete_dialog_selection, 0, 1);
    Utils_SetMin(&delete_dialog_selection, 1, 0);

    if (input & KEY_B) {
        delete_dialog_selection = 0;
        MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
    } else if (input & KEY_A) {
        if (delete_dialog_selection == 0)
            HandleDelete();
        else
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;

        delete_dialog_selection = 0;
    }

    if (input)
        return;
    if (touchInfo.state == TouchStart) {
        // Confirm Button
        if (tapped_inside(touchInfo, 1010 - delete_confirm_width, (720 - delete_height) / 2 + 225, 1050 + delete_confirm_width, (720 - delete_height) / 2 + 265 + delete_confirm_height))
            delete_dialog_selection = 0;
        // Cancel Button
        else if (tapped_inside(touchInfo, 895 - delete_confirm_width, (720 - delete_height) / 2 + 225, 935 + delete_confirm_width, (720 - delete_height) / 2 + 265 + delete_cancel_height))
            delete_dialog_selection = 1;
    } else if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
        // Touched outside
        if (tapped_outside(touchInfo, (1280 - delete_width) / 2, (720 - delete_height) / 2, (1280 + delete_width) / 2, (720 + delete_height) / 2))
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
        // Confirm Button
        else if (tapped_inside(touchInfo, 1010 - delete_confirm_width, (720 - delete_height) / 2 + 225, 1050 + delete_confirm_width, (720 - delete_height) / 2 + 265 + delete_confirm_height))
            HandleDelete();
        // Cancel Button
        else if (tapped_inside(touchInfo, 895 - delete_confirm_width, (720 - delete_height) / 2 + 225, 935 + delete_confirm_width, (720 - delete_height) / 2 + 265 + delete_cancel_height))
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
    }
}

void Menu_DisplayDeleteDialog(void) {
    int text_width = 0;
    text_width = FC_GetWidth(Roboto, "Do you want to continue?");

    delete_confirm_width = FC_GetWidth(Roboto, "YES");
    delete_confirm_height = FC_GetHeight(Roboto, "YES");

    delete_cancel_width = FC_GetWidth(Roboto, "NO");
    delete_cancel_height = FC_GetHeight(Roboto, "NO");

    SDL_QueryTexture(dialog, NULL, NULL, &delete_width, &delete_height);

    SDL_DrawImage(RENDERER, config_dark_theme ? dialog_dark : dialog, ((1280 - (delete_width)) / 2), ((720 - (delete_height)) / 2));
    SDL_DrawText(RENDERER, Roboto, ((1280 - (delete_width)) / 2) + 80, ((720 - (delete_height)) / 2) + 45, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, "Confirm deletion");
    SDL_DrawText(RENDERER, Roboto, ((1280 - (text_width)) / 2), ((720 - (delete_height)) / 2) + 130, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Do you wish to continue?");

    if (delete_dialog_selection == 0)
        SDL_DrawRect(RENDERER, (1030 - (delete_confirm_width)) - 20, (((720 - (delete_height)) / 2) + 245) - 20, delete_confirm_width + 40, delete_confirm_height + 40, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    else if (delete_dialog_selection == 1)
        SDL_DrawRect(RENDERER, (915 - (delete_confirm_width)) - 20, (((720 - (delete_height)) / 2) + 245) - 20, delete_confirm_width + 40, delete_cancel_height + 40, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);

    SDL_DrawText(RENDERER, Roboto, 1030 - (delete_confirm_width), ((720 - (delete_height)) / 2) + 245, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, "YES");
    SDL_DrawText(RENDERER, Roboto, 910 - (delete_cancel_width), ((720 - (delete_height)) / 2) + 245, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, "NO");
}

void Menu_ControlProperties(uint32_t input, TouchInfo touchInfo) {
    if ((input & KEY_A) || (input & KEY_B))
        MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;

    if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
        if (tapped_outside(touchInfo, 350, 85, 930, 635))
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
        // Ok Button
        else if (tapped_inside(touchInfo, 870 - properties_ok_width, 575 - properties_ok_height, 910 + properties_ok_width, 615 + properties_ok_height))
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
    }
}

void Menu_DisplayProperties(void) {
    // Find File
    File *file = Dirbrowse_GetFileIndex(position);

    if (!file) {
        MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
        return;
    }

    SDL_DrawImage(RENDERER, config_dark_theme ? properties_dialog_dark : properties_dialog, 350, 85);
    SDL_DrawText(RENDERER, Roboto, 370, 133, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, "Actions");

    char utils_size[16];
    uint32_t size = file->size;
    Utils_GetSizeString(utils_size, size);

    SDL_DrawTextf(RENDERER, Roboto, 390, 183, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Name: %s", file->name);
    SDL_DrawTextf(RENDERER, Roboto, 390, 233, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Parent: %s", cwd);

    if (!file->isDir) {
        SDL_DrawTextf(RENDERER, Roboto, 390, 283, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Size: %s", utils_size);
        //SDL_DrawText(RENDERER, Roboto, 390, 333, config_dark_theme? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Created: ");
        //SDL_DrawText(RENDERER, Roboto, 390, 383, config_dark_theme? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Modified: ");
    }
    properties_ok_width = FC_GetWidth(Roboto, "OK");
    properties_ok_height = FC_GetHeight(Roboto, "OK");
    SDL_DrawRect(RENDERER, (890 - properties_ok_width) - 20, (595 - properties_ok_height) - 20, properties_ok_width + 40, properties_ok_height + 40, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    SDL_DrawText(RENDERER, Roboto, 890 - properties_ok_width, 595 - properties_ok_height, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, "OK");
}

static void transfer(bool move) {
    if (!copy_status && !cut_status) {
        if (!multi_select_index || strcmp(multi_select_dir, cwd)) {
            File *file = Dirbrowse_GetFileIndex(position);
            if (!file || !Listing_MakePath(multi_select_paths[0], cwd, file->name))
                return;
            multi_select_index = 1;
            strcpy(multi_select_dir, cwd);
        }
        copy_status = !move;
        cut_status = move;
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
        return;
    }
    if (cut_status != move || !strcasecmp(cwd, multi_select_dir))
        return;

    void *buffer = move ? NULL : malloc(FS_COPY_CHUNK);
    if (!move && !buffer)
        return;
    for (int i = 0; i < multi_select_index; ++i) {
        char *src = multi_select_paths[i];
        char dest[512];
        if (!Listing_MakePath(dest, cwd, Utils_Basename(src)))
            break;
        if (move ? rename(src, dest) : FS_CopyTree(src, dest, buffer, ProgressBar_DisplayProgress))
            break;
    }
    free(buffer);
    refresh();
}

void Menu_ControlOptions(uint32_t input, TouchInfo touchInfo) {
    if ((input & KEY_RIGHT) || (input & KEY_LSTICK_RIGHT) || (input & KEY_RSTICK_RIGHT))
        row++;
    else if ((input & KEY_LEFT) || (input & KEY_LSTICK_LEFT) || (input & KEY_RSTICK_LEFT))
        row--;

    if ((input & KEY_DDOWN) || (input & KEY_LSTICK_DOWN) || (input & KEY_RSTICK_DOWN))
        column++;
    else if ((input & KEY_DUP) || (input & KEY_LSTICK_UP) || (input & KEY_RSTICK_UP))
        column--;

    Utils_SetMax(&row, 0, 1);
    Utils_SetMin(&row, 1, 0);

    Utils_SetMax(&column, 0, 2);
    Utils_SetMin(&column, 2, 0);

    if (input & KEY_A) {
        if (row == 0 && column == 0)
            MENU_DEFAULT_STATE = MENU_STATE_PROPERTIES;
        else if (row == 1 && column == 0)
            FileOptions_CreateFolder();
        else if (row == 0 && column == 1)
            FileOptions_Rename();
        else if (row == 1 && column == 1)
            transfer(false);
        else if (row == 0 && column == 2)
            transfer(true);
        else if (row == 1 && column == 2)
            MENU_DEFAULT_STATE = MENU_STATE_DELETE_DIALOG;
    }

    if (input & KEY_B) {
        if (copy_status || cut_status)
            FileOptions_ResetClipboard();
        row = 0;
        column = 0;
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
    }

    if (input & KEY_X)
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
    if (input)
        return;

    if (touchInfo.state == TouchStart) {
        // Column 0
        if (touchInfo.firstTouch.py >= 188 && touchInfo.firstTouch.py <= 289) {
            column = 0;

            // Row 0
            if (touchInfo.firstTouch.px >= 354 && touchInfo.firstTouch.px <= 638)
                row = 0;
            // Row 1
            else if (touchInfo.firstTouch.px >= 639 && touchInfo.firstTouch.px <= 924)
                row = 1;
        }
        // Column 1
        else if (touchInfo.firstTouch.py >= 291 && touchInfo.firstTouch.py <= 392) {
            column = 1;

            // Row 0
            if (touchInfo.firstTouch.px >= 354 && touchInfo.firstTouch.px <= 638)
                row = 0;
            // Row 1
            else if (touchInfo.firstTouch.px >= 639 && touchInfo.firstTouch.px <= 924)
                row = 1;
        }
        // Column 2
        else if (touchInfo.firstTouch.py >= 393 && touchInfo.firstTouch.py <= 494) {
            column = 2;

            // Row 0
            if (touchInfo.firstTouch.px >= 354 && touchInfo.firstTouch.px <= 638)
                row = 0;
            // Row 1
            else if (touchInfo.firstTouch.px >= 639 && touchInfo.firstTouch.px <= 924)
                row = 1;
        }
    } else if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
        // Touched outside
        if (tapped_outside(touchInfo, 350, 85, 930, 635))
            MENU_DEFAULT_STATE = MENU_STATE_HOME;
        // Column 0
        else if (touchInfo.firstTouch.py >= 188 && touchInfo.firstTouch.py <= 289) {
            // Row 0
            if (touchInfo.firstTouch.px >= 354 && touchInfo.firstTouch.px <= 638)
                MENU_DEFAULT_STATE = MENU_STATE_PROPERTIES;
            // Row 1
            else if (touchInfo.firstTouch.px >= 639 && touchInfo.firstTouch.px <= 924)
                FileOptions_CreateFolder();
        }
        // Column 1
        else if (touchInfo.firstTouch.py >= 291 && touchInfo.firstTouch.py <= 392) {
            // Row 0
            if (touchInfo.firstTouch.px >= 354 && touchInfo.firstTouch.px <= 638)
                FileOptions_Rename();
            // Row 1
            else if (touchInfo.firstTouch.px >= 639 && touchInfo.firstTouch.px <= 924)
                transfer(false);
        }
        // Column 2
        else if (touchInfo.firstTouch.py >= 393 && touchInfo.firstTouch.py <= 494) {
            // Row 0
            if (touchInfo.firstTouch.px >= 354 && touchInfo.firstTouch.px <= 638)
                transfer(true);
            // Row 1
            else if (touchInfo.firstTouch.px >= 639 && touchInfo.firstTouch.px <= 924)
                MENU_DEFAULT_STATE = MENU_STATE_DELETE_DIALOG;
        }
        // Cancel Button
        else if (tapped_inside(touchInfo, 880 - options_cancel_width, 585 - options_cancel_height, 920 + options_cancel_width, 625 + options_cancel_height))
            MENU_DEFAULT_STATE = MENU_STATE_HOME;
    }
}

void Menu_DisplayOptions(void) {
    SDL_DrawImage(RENDERER, config_dark_theme ? options_dialog_dark : options_dialog, 350, 85);
    SDL_DrawText(RENDERER, Roboto, 370, 133, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, "Actions");

    options_cancel_width = FC_GetWidth(Roboto, "CANCEL");
    options_cancel_height = FC_GetHeight(Roboto, "CANCEL");
    SDL_DrawText(RENDERER, Roboto, 900 - options_cancel_width, 605 - options_cancel_height, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, "CANCEL");

    if (row == 0 && column == 0)
        SDL_DrawRect(RENDERER, 354, 188, 287, 101, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    else if (row == 1 && column == 0)
        SDL_DrawRect(RENDERER, 638, 188, 287, 101, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    else if (row == 0 && column == 1)
        SDL_DrawRect(RENDERER, 354, 291, 287, 101, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    else if (row == 1 && column == 1)
        SDL_DrawRect(RENDERER, 638, 291, 287, 101, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    else if (row == 0 && column == 2)
        SDL_DrawRect(RENDERER, 354, 393, 287, 101, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    else if (row == 1 && column == 2)
        SDL_DrawRect(RENDERER, 638, 393, 287, 101, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);

    SDL_DrawText(RENDERER, Roboto, 385, 225, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Properties");
    SDL_DrawText(RENDERER, Roboto, 385, 327, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Rename");
    SDL_DrawText(RENDERER, Roboto, 385, 429, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, cut_status ? "Paste" : "Move");

    SDL_DrawText(RENDERER, Roboto, 672, 225, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "New folder");
    SDL_DrawText(RENDERER, Roboto, 672, 327, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, copy_status ? "Paste" : "Copy");
    SDL_DrawText(RENDERER, Roboto, 672, 429, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, "Delete");
}
