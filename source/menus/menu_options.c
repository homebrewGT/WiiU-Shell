#include <stdbool.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include "clipboard.h"

#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "dirbrowse.h"
#include "fs.h"
#include "menu_options.h"
#include "menu_scan.h"
#include "menu_text.h"
#include "osk.h"
#include "progress_bar.h"
#include "textures.h"
#include "state.h"
#include "transfer.h"
#include "utils.h"

static int delete_dialog_selection = 0, row = 0, column = 0;

static int delete_width = 0, delete_height = 0;
static int delete_confirm_width = 0, delete_confirm_height = 0;
static int delete_cancel_width = 0, delete_cancel_height = 0;

static Clipboard clipboard;
static char notice[512];
static Uint32 noticeUntil;

void FileOptions_Shutdown(void) {
    Clipboard_Clear(&clipboard);
}

void FileOptions_ResetSelection(void) {
    multi_select_index = 0;
    multi_select_dir[0] = 0;
}

static void notify(const char *message, const char *detail) {
    snprintf(notice, sizeof(notice), "%s%s%s", message, detail ? "   " : "", detail ? detail : "");
    noticeUntil = SDL_GetTicks() + 5500;
}

void FileOptions_DisplayNotice(void) {
    if (notice[0] && !SDL_TICKS_PASSED(SDL_GetTicks(), noticeUntil))
        SDL_DrawLabel(Roboto_small, 24, 7, 900, WHITE, notice, false);
    else
        notice[0] = 0;
}

bool FileOptions_HasClipboard(void) {
    return clipboard.next < clipboard.count;
}

void FileOptions_DisplayClipboard(void) {
    if (!FileOptions_HasClipboard())
        return;
    char label[352];
    int left = clipboard.count - clipboard.next;
    const char *action = clipboard.move ? "Move" : "Copy";
    if (left == 1)
        snprintf(label, sizeof(label), "%s   %s", action, Utils_Basename(clipboard.paths[clipboard.next]));
    else
        snprintf(label, sizeof(label), "%s   %d items", action, left);
    SDL_DrawLabel(Roboto_small, 110, 100, 610, WHITE, label, false);
    SDL_DrawRect(RENDERER, 742, 56, 222, 68, SDL_MakeColour(255, 255, 255, 40));
    SDL_DrawText(RENDERER, Roboto, 765, 73, WHITE, "R   Paste here");
}

static const char *explain(int error) {
    switch (error) {
        case EEXIST: return "Name already exists. Nothing was overwritten.";
        case ECANCELED: return "Canceled. A partial folder may remain.";
        case ENOSPC: return "No free space on the SD card.";
        case EROFS:
        case EACCES:
        case EPERM: return "Write protected or access denied.";
        case ENOENT: return "Source or destination no longer exists.";
        case ENAMETOOLONG: return "The path is too long.";
        case ENOMEM: return "Not enough memory.";
        default: return strerror(error);
    }
}

static void refresh(void) {
    FileOptions_ResetSelection();
    Dirbrowse_PopulateFiles(true);
    MENU_DEFAULT_STATE = MENU_STATE_HOME;
}

static void FileOptions_CreateFolder(void) {
    char name[256], path[512];
    if (!OSK_Display("New folder", "", name))
        return;
    if (!Listing_MakePath(path, cwd, name))
        notify("Invalid name or path too long", NULL);
    else if (FS_MakeDir(path))
        notify("Create folder failed", explain(errno));
    else {
        refresh();
        Dirbrowse_Reveal(path);
        notify("Created", name);
    }
}

static void FileOptions_Rename(void) {
    File *file = Dirbrowse_GetFileIndex(browserView.selected);
    char oldPath[512], newPath[512], name[256];
    if (!file || !Listing_MakePath(oldPath, cwd, file->name)) {
        notify("Select a file or folder to rename", NULL);
        return;
    }
    if (!OSK_Display("Rename", file->name, name) || !strcmp(file->name, name))
        return;
    struct stat st;
    if (!Listing_MakePath(newPath, cwd, name))
        notify("Invalid name or path too long", NULL);
    else if (strcasecmp(oldPath, newPath) && !stat(newPath, &st))
        notify("Rename failed", explain(EEXIST));
    else if (rename(oldPath, newPath))
        notify("Rename failed", explain(errno));
    else {
        refresh();
        Dirbrowse_Reveal(newPath);
        notify("Renamed to", name);
    }
}

static void HandleDelete(void) {
    int error = 0;
    if (multi_select_index && !strcmp(multi_select_dir, cwd)) {
        for (int i = 0; i < multi_select_index; ++i) {
            if (FS_RemoveTree(multi_select_paths[i])) {
                error = errno ? errno : EIO;
                break;
            }
        }
    } else {
        File *file = Dirbrowse_GetFileIndex(browserView.selected);
        char path[512];
        if (!file || !Listing_MakePath(path, cwd, file->name))
            error = EINVAL;
        else if (FS_RemoveTree(path))
            error = errno ? errno : EIO;
    }
    refresh();
    if (error)
        notify("Delete failed", explain(error));
    else
        notify("Deleted", NULL);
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

static void queueTransfer(bool move) {
    int error;
    if (multi_select_index && !strcmp(multi_select_dir, cwd)) {
        error = Clipboard_Set(&clipboard, multi_select_paths, multi_select_index, move);
    } else {
        File *file = Dirbrowse_GetFileIndex(browserView.selected);
        char path[1][512];
        if (!file || !Listing_MakePath(path[0], cwd, file->name)) {
            notify("Select a file or folder first", NULL);
            return;
        }
        error = Clipboard_Set(&clipboard, path, 1, move);
    }
    if (error) {
        notify("Clipboard error", explain(error));
        return;
    }
    FileOptions_ResetSelection();
    notify("Open the destination folder, then press R to paste", NULL);
    row = 0;
    column = 3;
    MENU_DEFAULT_STATE = MENU_STATE_HOME;
}

static bool serviceTransfer(const char *action, const char *name, uint32_t offset, uint32_t size) {
    if (!AppRunning())
        return false;
    Input_Update();
    ProgressBar_DisplayProgress(action, name, offset, size);
    return !(Input_KeysDown() & KEY_B);
}

void FileOptions_Paste(void) {
    if (!FileOptions_HasClipboard())
        return;

    char first[512];
    bool move = clipboard.move;
    int start = clipboard.next;
    int count = clipboard.count - start;
    bool valid = Listing_MakePath(first, cwd, Utils_Basename(clipboard.paths[start]));
    int error = Transfer_Run(&clipboard, cwd, serviceTransfer);
    if (!AppRunning())
        return;
    if (error) {
        const char *why = error == EALREADY ? "Choose a different destination folder." :
                          error == EINVAL ? "Cannot paste a folder inside itself." : explain(error);
        int done = clipboard.next - start;
        if (done || (error != EALREADY && error != EINVAL && error != EEXIST))
            refresh();
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
        char message[96];
        snprintf(message, sizeof(message), "Paste stopped (%d of %d done)", done, count);
        notify(message, why);
        return;
    }
    refresh();
    if (valid)
        Dirbrowse_Reveal(first);
    char summary[64];
    snprintf(summary, sizeof(summary), "%s %d item%s", move ? "Moved" : "Copied", count, count == 1 ? "" : "s");
    notify(summary, NULL);
    row = column = 0;
}

static void activateOption(void) {
    switch (column * 2 + row) {
        case 0: Menu_Properties(); break;
        case 1: FileOptions_CreateFolder(); break;
        case 2: FileOptions_Rename(); break;
        case 3: queueTransfer(false); break;
        case 4: queueTransfer(true); break;
        case 5:
            if ((!multi_select_index || strcmp(multi_select_dir, cwd)) &&
                (!listing.count || !strcmp(listing.items[browserView.selected].name, ".."))) {
                notify("Select a file or folder to delete", NULL);
                break;
            }
            MENU_DEFAULT_STATE = MENU_STATE_DELETE_DIALOG;
            break;
        case 6: FileOptions_Paste(); break;
        case 7:
            Clipboard_Clear(&clipboard);
            row = column = 0;
            notify("Clipboard cleared", NULL);
            MENU_DEFAULT_STATE = MENU_STATE_HOME;
            break;
    }
}

void Menu_ControlOptions(uint32_t input, TouchInfo touchInfo) {
    int rows = FileOptions_HasClipboard() ? 4 : 3;
    if (input & (KEY_B | KEY_X)) {
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
        return;
    }
    if ((input & KEY_Y) || (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
                            tapped_inside(touchInfo, 580, 90, 925, 181))) {
        File *file = Dirbrowse_GetFileIndex(browserView.selected);
        char path[512];
        if (!file || !strcmp(file->name, ".."))
            return;
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
        if (!Listing_MakePath(path, cwd, file->name))
            notify("The path is too long", NULL);
        else if (file->isDir) {
            // Listing_MakePath reserves one byte for the folder separator.
            strcat(path, "/");
            notify(Menu_BookmarkFolder(path), file->name);
        } else
            Menu_ReadText(path);
        return;
    }
    if (input & KEY_R) {
        FileOptions_Paste();
        return;
    }
    if (input & (KEY_LEFT | KEY_RIGHT))
        row = 1 - row;
    if (input & KEY_DOWN)
        column = (column + 1) % rows;
    else if (input & KEY_UP)
        column = (column + rows - 1) % rows;
    if (input & KEY_A)
        activateOption();
    if (input)
        return;

    bool tap = touchInfo.state == TouchEnded && touchInfo.tapType != TapNone;
    if (touchInfo.state != TouchStart && !tap)
        return;
    if (tapped_inside(touchInfo, 354, 188, 924, 187 + rows * 102)) {
        row = touchInfo.firstTouch.px >= 639;
        column = (touchInfo.firstTouch.py - 188) / 102;
        if (tap)
            activateOption();
    } else if (tap && (tapped_outside(touchInfo, 350, 85, 930, 635) ||
                       tapped_inside(touchInfo, 775, 589, 926, 635)))
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
}

void Menu_DisplayOptions(void) {
    static const char *labels[] = {"Properties", "New folder", "Rename", "Copy",
                                   "Move", "Delete", "Paste here", "Clear clipboard"};
    int rows = FileOptions_HasClipboard() ? 4 : 3;
    if (column >= rows)
        column = 0;
    SDL_DrawImage(RENDERER, config_dark_theme ? options_dialog_dark : options_dialog, 350, 85);
    SDL_Color accent = config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR;
    SDL_DrawText(RENDERER, Roboto, 370, 125, accent, "Actions");
    File *file = Dirbrowse_GetFileIndex(browserView.selected);
    if (file && strcmp(file->name, ".."))
        SDL_DrawLabel(Roboto, 615, 125, 295, accent,
                      file->isDir ? "Y   Bookmark folder" : "Y   Open as text", false);
    SDL_DrawText(RENDERER, Roboto_small, 820, 598, accent, "CLOSE");
    SDL_DrawRect(RENDERER, 354 + row * 284, 188 + column * 102, 284, 101,
                 config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    for (int i = 0; i < 2 * rows; ++i)
        SDL_DrawText(RENDERER, Roboto, 385 + (i % 2) * 287, 225 + (i / 2) * 102,
                     i == 6 ? accent : config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, labels[i]);
}
