#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include "clipboard.h"

#include "SDL_helper.h"
#include "common.h"
#include "controls.h"
#include "config.h"
#include "dirbrowse.h"
#include "fs.h"
#include "menu_options.h"
#include "menu_scan.h"
#include "menu_text.h"
#include "menu_editor.h"
#include "osk.h"
#include "progress_bar.h"
#include "textures.h"
#include "state.h"
#include "storage.h"
#include "transfer.h"
#include "utils.h"
#include "usage_cache.h"

static int delete_dialog_selection = 0, row = 0, column = 0;

// Keep the touch targets disjoint, even when the console font changes.
enum { DELETE_Y = 423, DELETE_H = 76, DELETE_W = 112, YES_X = 948, NO_X = 820 };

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

void FileOptions_Notify(const char *message) {
    notify(message, NULL);
}

void FileOptions_ToggleSelection(void) {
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
    } else
        notify("Selection limit reached (256 items)", NULL);
}

static int selectableCount(void) {
    return listing.count - (listing.count && !strcmp(listing.items[0].name, ".."));
}

static int selectedCount(void) {
    return !strcmp(multi_select_dir, cwd) ? multi_select_index : 0;
}

void FileOptions_SelectAll(bool clear) {
    MENU_DEFAULT_STATE = MENU_STATE_HOME;
    notice[0] = 0;
    if (clear) {
        FileOptions_ResetSelection();
        return;
    }
    int count = selectableCount();
    int start = listing.count - count;
    if (!count) {
        notify("This folder is empty", NULL);
        return;
    }
    // Validate the batch before changing any existing marks.
    int limit = SDL_min(count, MAX_SELECTED);
    char path[512];
    for (int i = 0; i < limit; ++i) {
        if (!Listing_MakePath(path, cwd, listing.items[start + i].name)) {
            notify("Cannot select all. A path is too long.", NULL);
            return;
        }
    }
    strcpy(multi_select_dir, cwd);
    for (int i = 0; i < limit; ++i)
        Listing_MakePath(multi_select_paths[i], cwd, listing.items[start + i].name);
    multi_select_index = limit;
    if (count > limit)
        notify("First 256 only. Limit reached.", NULL);
}

void FileOptions_DisplayNotice(void) {
    const char *space = Storage_Label();
    int count = selectedCount();
    int total = selectableCount();
    bool showingNotice = notice[0] && !SDL_TICKS_PASSED(SDL_GetTicks(), noticeUntil);
    if (count || !showingNotice) {
        char label[48];
        if (count)
            snprintf(label, sizeof(label), "%d of %d selected", count, total);
        else
            snprintf(label, sizeof(label), "%d item%s", total, total == 1 ? "" : "s");
        SDL_DrawLabel(Roboto_small, 24, 7, 320, WHITE, label, false);
    }
    if (showingNotice) {
        int left = count ? 360 : 24;
        SDL_DrawLabel(Roboto_small, left, 7, 935 - left, WHITE, notice, false);
    } else {
        notice[0] = 0;
        SDL_DrawLabel(Roboto_small, 455, 7, 480, WHITE, space, false);
    }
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
    if (Dirbrowse_Split())
        SDL_DrawLabel(Roboto_small, 302, 90 - FC_GetLineHeight(Roboto_small) / 2, 420, WHITE, label, false);
    else
        SDL_DrawLabel(Roboto_small, 110, 100, 429, WHITE, label, false);
    SDL_DrawRect(RENDERER, 742, 56, 222, 68, SDL_MakeColour(255, 255, 255, 40));
    Pad_Hint(PAD_R, 754, 90, 205, Roboto, WHITE, "Paste here");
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
    UsageCache_Invalidate();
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

static void createText(void) {
    char name[256], path[512];
    struct stat st;
    if (!OSK_Display("New text file (include extension)", "", name))
        return;
    MENU_DEFAULT_STATE = MENU_STATE_HOME;
    if (!Listing_MakePath(path, cwd, name))
        notify("Invalid name or path too long", NULL);
    else if (!stat(path, &st))
        notify("New text file", explain(EEXIST));
    else if (errno != ENOENT)
        notify("New text file", explain(errno));
    else {
        uint32_t pos = 0;
        const char *error = Menu_EditText(path, true, &pos);
        if (error)
            notify("New text file", error);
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
    if (selectedCount()) {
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
    if (!input && touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
        tapped_inside(touchInfo, 218, DELETE_Y, 802, DELETE_Y + DELETE_H - 1))
        input = touchInfo.firstTouch.px < 426 ? KEY_RIGHT : touchInfo.firstTouch.px < 601 ? KEY_A : KEY_B;
    if (input & (KEY_LEFT | KEY_RIGHT))
        delete_dialog_selection = !delete_dialog_selection;
    bool accept = input & KEY_A;
    if (input & KEY_B) {
        MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
        return;
    }
    if (!input && (touchInfo.state == TouchStart ||
                   (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone))) {
        if (tapped_inside(touchInfo, YES_X, DELETE_Y, YES_X + DELETE_W - 1, DELETE_Y + DELETE_H - 1))
            delete_dialog_selection = 0;
        else if (tapped_inside(touchInfo, NO_X, DELETE_Y, NO_X + DELETE_W - 1, DELETE_Y + DELETE_H - 1))
            delete_dialog_selection = 1;
        else {
            if (touchInfo.state == TouchEnded && tapped_outside(touchInfo, 200, 200, 1080, 520))
                MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
            return;
        }
        accept = touchInfo.state == TouchEnded;
    }
    if (accept) {
        if (delete_dialog_selection == 0)
            HandleDelete();
        else
            MENU_DEFAULT_STATE = MENU_STATE_OPTIONS;
    }
}

void Menu_DisplayDeleteDialog(void) {
    char prompt[96];
    int count = selectedCount() ? selectedCount() : 1;
    snprintf(prompt, sizeof(prompt), "Permanently delete %d item%s?", count, count == 1 ? "" : "s");
    SDL_Color accent = config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR;
    SDL_DrawImage(RENDERER, config_dark_theme ? dialog_dark : dialog, 200, 200);
    SDL_DrawText(RENDERER, Roboto, 280, 245, accent, "Confirm deletion");
    SDL_DrawText(RENDERER, Roboto, (1280 - FC_GetWidth(Roboto, "%s", prompt)) / 2, 330,
                 config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, prompt);
    SDL_DrawRect(RENDERER, delete_dialog_selection ? NO_X : YES_X, DELETE_Y, DELETE_W, DELETE_H,
                 config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    Pad_Hint(PAD_HORIZONTAL, 262, 460, 176, Roboto_small, accent, "Select");
    Pad_Hint(PAD_A, 438, 460, 174, Roboto_small, accent, "Choose");
    Pad_Hint(PAD_B, 620, 460, 168, Roboto_small, accent, "Cancel");
    int y = DELETE_Y + (DELETE_H - FC_GetLineHeight(Roboto)) / 2;
    SDL_DrawText(RENDERER, Roboto, YES_X + (DELETE_W - FC_GetWidth(Roboto, "YES")) / 2, y, accent, "YES");
    SDL_DrawText(RENDERER, Roboto, NO_X + (DELETE_W - FC_GetWidth(Roboto, "NO")) / 2, y, accent, "NO");
}

static void queueTransfer(bool move) {
    int error;
    if (selectedCount()) {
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
    if (Dirbrowse_Split()) {
        Dirbrowse_Focus(!Dirbrowse_Right());
        notify("Check the highlighted destination, then choose Paste here", NULL);
    } else
        notify("Open the destination folder and choose Paste here", NULL);
    row = 0;
    column = 3;
    MENU_DEFAULT_STATE = MENU_STATE_HOME;
}

static bool serviceTransfer(const TransferProgress *progress) {
    if (!AppRunning())
        return false;
    Input_Update();
    ProgressBar_Transfer(progress);
    return !(Input_KeysDown() & KEY_B);
}

// The worker has joined before we read the conflict or ask for a decision.
static PasteChoice chooseConflict(const PasteConflict *conflict, const char *source, bool move, int remaining, bool *all) {
    const PasteChoice choices[] = {PASTE_ASK, PASTE_SKIP, PASTE_KEEP_BOTH, PASTE_REPLACE};
    const char *labels[] = {"Cancel", "Skip", "Keep both", "Replace file"};
    const char *details[] = {"Stop here and keep unfinished items queued.",
                             "Leave both originals in place and continue.",
                             Utils_Basename(conflict->alternative),
                             "Review before replacing the destination file."};
    if (conflict->sameItem) {
        details[1] = "Leave this item where it is and continue.";
        labels[2] = "Keep both (copy)";
    }
    const int top = 218, height = 96;
    *all = false;
    int selected = 0;
    bool confirm = false, redraw = true;
    TouchInfo touch = {0};
    while (AppRunning()) {
        int rows = confirm ? 2 : conflict->replaceable ? 4 : conflict->alternative[0] ? 3 : 2;
        if (redraw) {
            SDL_Color text = config_dark_theme ? WHITE : BLACK;
            SDL_Color muted = config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT;
            SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
            SDL_DrawRect(RENDERER, 0, 0, 1280, 90, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);
            SDL_DrawLabel(Roboto_large, 80, 24, 1120, WHITE,
                          confirm ? (*all ? "Replace all conflicting files in this paste?" : "Replace the existing file?") :
                          conflict->sameItem ? "This item is already in this folder" : "A name already exists", false);
            SDL_DrawLabel(Roboto_small, 94, 112, 150, muted, move ? "Move from" : "Copy from", false);
            SDL_DrawLabel(Roboto_small, 94, 160, 150, muted, "Destination", false);
            SDL_DrawLabel(Roboto_small, 255, 112, 934, text, source, true);
            SDL_DrawLabel(Roboto_small, 255, 160, 934, text, conflict->path, true);
            for (int i = 0; i < rows; ++i) {
                int y = top + i * height;
                int action = confirm && i ? 3 : i;
                if (i == selected)
                    SDL_DrawRect(RENDERER, 80, y, 1120, height - 2,
                                 config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
                const char *detail = details[action];
                if (confirm && i)
                    detail = move ? "Move here and discard the previous file." :
                                    "Discard the previous file after verifying the copy.";
                SDL_DrawLabel(Roboto, 104, y + 30, 250, text, labels[action], false);
                SDL_DrawLabel(Roboto_small, 365, y + 34, 806, muted, detail, action == 2);
            }
            if (confirm && *all)
                SDL_DrawLabel(Roboto, 94, 467, 1090, text, "Existing files will be replaced without further prompts.", false);
            Pad_Hint(PAD_VERTICAL, 94, 665, 172, Roboto_small, muted, "Select");
            Pad_Hint(PAD_A, 280, 665, 172, Roboto_small, muted, "Choose");
            Pad_Hint(PAD_B, 470, 665, 172, Roboto_small, muted, "Cancel");
            if (!confirm && remaining > 1) {
                SDL_DrawRect(RENDERER, 712, 625, 488, 75, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
                Pad_Hint(PAD_Y, 743, 665, 440, Roboto, text, *all ? "Apply to all     ON" : "Apply to all     OFF");
            }
            SDL_RenderPresent(RENDERER);
            redraw = false;
        }
        Input_Update();
        Touch_Process(&touch);
        uint32_t input = Input_KeysDown();
        if (touch.state == TouchEnded && touch.tapType != TapNone &&
            tapped_inside(touch, 78, 625, 691, 709))
            input |= touch.firstTouch.px < 251 ? KEY_DOWN : touch.firstTouch.px < 458 ? KEY_A : KEY_B;
        if (input & KEY_B)
            return PASTE_ASK;
        if (!confirm && remaining > 1 && ((input & KEY_Y) ||
            (touch.state == TouchEnded && touch.tapType != TapNone && tapped_inside(touch, 712, 625, 1199, 699)))) {
            *all = !*all;
            redraw = true;
            continue;
        }
        if (input & (KEY_UP | KEY_DOWN)) {
            selected = (selected + (input & KEY_UP ? rows - 1 : 1)) % rows;
            redraw = true;
        }
        bool tap = touch.state == TouchEnded && touch.tapType != TapNone &&
                   tapped_inside(touch, 80, top, 1199, top + rows * height - 1);
        if (tap)
            selected = (touch.firstTouch.py - top) / height;
        if (tap || (input & KEY_A)) {
            if (confirm)
                return selected ? PASTE_REPLACE : PASTE_ASK;
            if (choices[selected] != PASTE_REPLACE)
                return choices[selected];
            // Reset to Cancel. A second tap in the old row cannot confirm.
            confirm = redraw = true;
            selected = 0;
        }
        SDL_Delay(5);
    }
    return PASTE_ASK;
}

void FileOptions_Paste(void) {
    if (!FileOptions_HasClipboard())
        return;

    PasteBatch batch = {0};
    bool move = clipboard.move, canceled = false;
    int start = clipboard.next;
    int count = clipboard.count - start;
    int error = 0;
    while (FileOptions_HasClipboard()) {
        error = Transfer_Run(&clipboard, cwd, serviceTransfer, &batch);
        if (!AppRunning())
            return;
        if (error != EEXIST || !clipboard.conflict.path[0])
            break;
        bool all;
        PasteChoice choice = chooseConflict(&clipboard.conflict, clipboard.paths[clipboard.next], move,
                                            clipboard.count - clipboard.next, &all);
        batch.apply = all ? choice : PASTE_ASK;
        if (choice == PASTE_ASK) {
            clipboard.conflict = (PasteConflict){0};
            canceled = true;
            break;
        }
        if (choice == PASTE_SKIP) {
            Clipboard_Skip(&clipboard);
            ++batch.skipped;
            error = 0;
        } else {
            clipboard.conflict.choice = choice;
        }
    }

    int skipped = batch.skipped;
    move = move && !batch.duplicated;
    int done = (error ? clipboard.next - start : count) - skipped;
    if (done || (error && error != EINVAL && error != EEXIST))
        refresh();
    MENU_DEFAULT_STATE = MENU_STATE_HOME;
    char summary[96];
    if (canceled) {
        snprintf(summary, sizeof(summary), "Paste canceled. %d pending.", clipboard.count - clipboard.next);
        notify(summary, NULL);
    } else if (error == PASTE_RESTORE_FAILED || error == PASTE_BACKUP_LEFT) {
        notify(error == PASTE_RESTORE_FAILED ? "Paste failed. Original saved as" : "Pasted. Old file saved as",
               Utils_Basename(clipboard.conflict.alternative));
    } else if (error == ENOSPC && clipboard.spaceKnown && clipboard.plannedBytes > clipboard.availableBytes) {
        char need[32], available[32];
        Utils_GetSizeString(need, clipboard.plannedBytes);
        Utils_GetSizeString(available, clipboard.availableBytes);
        snprintf(summary, sizeof(summary), "Need %s. SD has %s free.", need, available);
        notify(summary, NULL);
    } else if (error) {
        const char *why = error == EINVAL ? "Cannot paste a folder inside itself." : explain(error);
        snprintf(summary, sizeof(summary), "Paste stopped (%d of %d done)", done, count);
        notify(summary, why);
    } else {
        if (batch.first[0])
            Dirbrowse_Reveal(batch.first);
        if (skipped)
            snprintf(summary, sizeof(summary), "%s %d   Skipped %d", move ? "Moved" : "Copied", done, skipped);
        else
            snprintf(summary, sizeof(summary), "%s %d item%s", move ? "Moved" : "Copied", done, done == 1 ? "" : "s");
        notify(summary, NULL);
    }
    if (!FileOptions_HasClipboard()) {
        Clipboard_Clear(&clipboard);
        row = column = 0;
    }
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
            delete_dialog_selection = 1; // Default to No for permanent deletion.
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

// Both touch and drawing use the same grid. The optional clipboard row
// fits inside the panel without shifting the footer.
enum { ACTION_X = 188, ACTION_W = 904, ACTION_TOP = 60, ACTION_GRID = 168,
       ACTION_FOOT = 552, ACTION_BOTTOM = 648, ACTION_MID = ACTION_X + ACTION_W / 2 };

void Menu_ControlOptions(uint32_t input, TouchInfo touchInfo) {
    int rows = FileOptions_HasClipboard() ? 4 : 3;
    int height = (ACTION_FOOT - ACTION_GRID) / rows;
    if (input & (KEY_B | KEY_X)) {
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
        return;
    }
    bool footer = touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
                  tapped_inside(touchInfo, ACTION_X, ACTION_FOOT, 711, ACTION_BOTTOM - 1);
    if ((input & (KEY_ZL | KEY_ZR)) || footer) {
        FileOptions_SelectAll((input & KEY_ZR) || (footer && touchInfo.firstTouch.px >= 450));
        return;
    }
    if ((input & KEY_PLUS) || (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
                              tapped_inside(touchInfo, 474, ACTION_TOP, 699, ACTION_GRID - 1))) {
        createText();
        return;
    }
    if ((input & KEY_Y) || (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
                            tapped_inside(touchInfo, 700, ACTION_TOP, ACTION_X + ACTION_W - 1, ACTION_GRID - 1))) {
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
    if ((input & KEY_A) || (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone &&
                            tapped_inside(touchInfo, 712, ACTION_FOOT, 893, ACTION_BOTTOM - 1))) {
        activateOption();
        return;
    }
    if (input)
        return;

    bool tap = touchInfo.state == TouchEnded && touchInfo.tapType != TapNone;
    if (touchInfo.state != TouchStart && !tap)
        return;
    if (tapped_inside(touchInfo, ACTION_X, ACTION_GRID, ACTION_X + ACTION_W - 1, ACTION_FOOT - 1)) {
        row = touchInfo.firstTouch.px >= ACTION_MID;
        column = (touchInfo.firstTouch.py - ACTION_GRID) / height;
        if (tap)
            activateOption();
    } else if (tap && (tapped_outside(touchInfo, ACTION_X, ACTION_TOP, ACTION_X + ACTION_W - 1, ACTION_BOTTOM - 1) ||
                       tapped_inside(touchInfo, 894, ACTION_FOOT, ACTION_X + ACTION_W - 1, ACTION_BOTTOM - 1)))
        MENU_DEFAULT_STATE = MENU_STATE_HOME;
}

void Menu_DisplayOptions(void) {
    static const char *labels[] = {"Properties", "New folder", "Rename", "Copy",
                                   "Move", "Delete", "Paste here", "Clear clipboard"};
    int rows = FileOptions_HasClipboard() ? 4 : 3;
    int height = (ACTION_FOOT - ACTION_GRID) / rows;
    if (column >= rows)
        column = 0;
    static const char *details[] = {
        "Size, dates and location", "Create here", "Change the name", "Choose a destination",
        "Transfer to another folder", "Remove permanently", "Use the current folder", "Cancel pending transfer"
    };
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_Color muted = config_dark_theme ? SDL_MakeColour(192, 204, 210, 255) : SDL_MakeColour(76, 94, 111, 255);
    SDL_Color accent = config_dark_theme ? SDL_MakeColour(91, 217, 204, 255) : STATUS_BAR_LIGHT;
    SDL_Color danger = config_dark_theme ? SDL_MakeColour(255, 154, 152, 255) : SDL_MakeColour(184, 44, 48, 255);
    SDL_Color selected = config_dark_theme ? SDL_MakeColour(41, 77, 76, 255) : SDL_MakeColour(224, 237, 255, 255);
    SDL_Color line = config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT;
    SDL_DrawRect(RENDERER, 0, 0, 1280, 720, SDL_MakeColour(8, 17, 28, 155));
    SDL_DrawRect(RENDERER, ACTION_X, ACTION_TOP, ACTION_W, ACTION_BOTTOM - ACTION_TOP,
                 config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawRect(RENDERER, ACTION_X, ACTION_TOP, ACTION_W, ACTION_GRID - ACTION_TOP,
                 config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);
    SDL_DrawText(RENDERER, Roboto_large, ACTION_X + 28, 77, WHITE, "Actions");
    File *file = Dirbrowse_GetFileIndex(browserView.selected);
    bool target = file && strcmp(file->name, "..");
    char context[64];
    snprintf(context, sizeof(context), "%d marked", selectedCount());
    SDL_DrawLabel(Roboto_small, ACTION_X + 28, 122, 246, WHITE,
                  selectedCount() ? context : target ? file->name : "Current folder", false);
    Pad_Hint(PAD_PLUS, 490, 114, 206, Roboto, WHITE, "New text");
    if (target)
        Pad_Hint(PAD_Y, 728, 114, 344, Roboto, WHITE, file->isDir ? "Bookmark folder" : "Open as text");
    for (int i = 0; i < 2 * rows; ++i) {
        int x = ACTION_X + (i % 2) * ACTION_W / 2, y = ACTION_GRID + (i / 2) * height;
        int cy = y + height / 2;
        bool focus = i == column * 2 + row;
        SDL_Color tone = i == 5 ? danger : focus || i == 6 ? accent : ink;
        if (focus) {
            SDL_DrawRect(RENDERER, x, y, ACTION_W / 2, height, selected);
            SDL_DrawRect(RENDERER, x, y, 6, height, i == 5 ? danger : accent);
        }
        if (i == 6)
            Pad_Draw(PAD_R, x + 52, cy, 42);
        else
            Pad_Action(i, x + 52, cy, focus || i == 5 ? tone : muted);
        SDL_DrawLabel(Roboto, x + 98, cy - 32, 330, tone, labels[i], false);
        SDL_DrawLabel(Roboto_small, x + 98, cy + 5, 330, muted, details[i], false);
        SDL_DrawRect(RENDERER, x + 24, y + height - 1, ACTION_W / 2 - 48, 1, line);
    }
    SDL_DrawRect(RENDERER, ACTION_MID, ACTION_GRID, 1, ACTION_FOOT - ACTION_GRID, line);
    SDL_DrawRect(RENDERER, ACTION_X, ACTION_FOOT, ACTION_W, ACTION_BOTTOM - ACTION_FOOT, line);
    Pad_Hint(PAD_ZL, 216, 600, 224, Roboto_small, ink,
             selectableCount() > MAX_SELECTED ? "First 256" : "Select all");
    Pad_Hint(PAD_ZR, 466, 600, 230, Roboto_small, ink, "Clear marks");
    Pad_Hint(PAD_A, 728, 600, 158, Roboto_small, ink, "Choose");
    Pad_Hint(PAD_B, 921, 600, 159, Roboto_small, ink, "Close");
}
