#include "SDL_helper.h"
#include "archive.h"
#include "common.h"
#include "bookmarks.h"
#include "config.h"
#include "dirbrowse.h"
#include "input_helper.h"
#include "menu_gallery.h"
#include "menu_music.h"
#include "menu_text.h"
#include "menu_options.h"
#include "state.h"
#include "storage.h"
#include "textures.h"
#include "utils.h"

int multi_select_index;
char multi_select_dir[512];
char multi_select_paths[MAX_SELECTED][512];
BrowserView browserView;
Listing listing;

// The active path has only one ancestor of each length. Its child name
// already lives in cwd, so we only need to remember the view at each level.
static BrowserView parentViews[sizeof(cwd)];

static Uint32 lastUpdate, lastPoll;
static bool canCancel;

static bool scanProgress(int count) {
    Uint32 now = SDL_GetTicks();
    if (now - lastPoll < 16)
        return true;
    lastPoll = now;
    if (!AppRunning())
        return false;
    Input_Update();
    if (canCancel && (Input_KeysDown() & KEY_B))
        return false;
    if (now - lastUpdate < 100)
        return true;
    lastUpdate = now;
    SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawTextf(RENDERER, Roboto, 390, 340, config_dark_theme ? WHITE : BLACK,
                  "Reading folder... %d items%s", count, canCancel ? "   (B to cancel)" : "");
    SDL_RenderPresent(RENDERER);
    return true;
}

static bool readDirectory(Listing *out, const char *path, bool cancellable) {
    lastUpdate = lastPoll = SDL_GetTicks();
    canCancel = cancellable;
    return Listing_Read(out, path, strcmp(path, ROOT_PATH) != 0, config_sort_by, scanProgress);
}

void Dirbrowse_PopulateFiles(bool clear) {
    Storage_Refresh();
    if (!readDirectory(&listing, cwd, false)) {
        // A failed refresh after a file operation must not leave stale targets.
        free(listing.items);
        listing = (Listing){0};
    }
    BrowserView_Select(&browserView, clear ? 0 : browserView.selected, listing.count);
}

File *Dirbrowse_GetFileIndex(int index) {
    return index >= 0 && index < listing.count ? &listing.items[index] : NULL;
}

int Dirbrowse_SelectionIndex(const File *file) {
    if (multi_select_index && !strcmp(multi_select_dir, cwd)) {
        size_t base = strlen(cwd);
        for (int i = 0; i < multi_select_index; ++i)
            if (!strcmp(multi_select_paths[i] + base, file->name))
                return i;
    }
    return -1;
}

static SDL_Texture *fileIcon(const File *file) {
    if (file->isDir)
        return config_dark_theme ? icon_dir_dark : icon_dir;
    switch (file->kind) {
        case FILE_APP: return icon_app;
        case FILE_ZIP:
        case FILE_ARCHIVE: return icon_archive;
        case FILE_IMAGE: return icon_image;
        case FILE_AUDIO: return icon_audio;
        case FILE_TEXT: return icon_text;
        default: return icon_file;
    }
}

void Dirbrowse_DisplayFiles(void) {
    SDL_DrawImage(RENDERER, icon_nav_drawer, 20, 58);
    SDL_DrawImage(RENDERER, icon_actions, 1196, 58);
    if (FileOptions_HasClipboard()) {
        SDL_DrawLabel(Roboto, 110, 54, 610, WHITE, cwd, true);
        FileOptions_DisplayClipboard();
    } else
        SDL_DrawLabel(Roboto_large, 110, 90 - FC_GetLineHeight(Roboto_large) / 2, 855, WHITE, cwd, true);
    thickLineRGBA(RENDERER, 1028, 98, 1043, 113, 6, 255, 255, 255, 255);
    for (int r = 15; r <= 18; ++r)
        circleRGBA(RENDERER, 1016, 85, r, 255, 255, 255, 255);
    SDL_DrawText(RENDERER, Roboto, 1055, 90 - FC_GetLineHeight(Roboto) / 2, WHITE, "Search");

    int first = browserView.first;
    for (int i = first; i < listing.count && i < first + FILES_PER_PAGE; ++i) {
        File *file = &listing.items[i];
        int y = FILE_LIST_Y + FILE_ROW_HEIGHT * (i - first);
        if (i == browserView.selected)
            SDL_DrawRect(RENDERER, 0, y, 1280, FILE_ROW_HEIGHT, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);

        SDL_Texture *check = config_dark_theme ? icon_uncheck_dark : icon_uncheck;
        if (Dirbrowse_SelectionIndex(file) >= 0)
            check = config_dark_theme ? icon_check_dark : icon_check;
        if (strcmp(file->name, ".."))
            SDL_DrawImage(RENDERER, check, 20, y + 16);
        SDL_DrawImageScale(RENDERER, fileIcon(file), 80, y + 1, 72, 72);

        int nameRight = 1260;
        if (!file->isDir) {
            char size[16];
            Utils_GetSizeString(size, file->size);
            int width = FC_GetWidth(Roboto_small, "%s", size);
            nameRight -= width + 24;
            SDL_DrawText(RENDERER, Roboto_small, 1260 - width, y + 40, config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, size);
        }
        const char *label = !strcmp(file->name, "..") ? "Parent folder" : file->name;
        int height = FC_GetLineHeight(Roboto);
        SDL_DrawLabel(Roboto, 170, y + (FILE_ROW_HEIGHT - height) / 2, nameRight - 170,
                      config_dark_theme ? WHITE : BLACK, label, false);
    }
}

void Dirbrowse_OpenFile(void) {
    File *file = Dirbrowse_GetFileIndex(browserView.selected);
    if (!file)
        return;
    if (file->isDir) {
        Dirbrowse_Navigate(false);
        return;
    }
    char path[512];
    if (!Listing_MakePath(path, cwd, file->name))
        return;
    if (file->kind == FILE_TEXT)
        Menu_ReadText(path);
    else if (file->kind == FILE_IMAGE)
        Gallery_DisplayImage(path);
    else if (file->kind == FILE_ZIP) {
        Archive_ExtractZip(path, cwd);
        Dirbrowse_PopulateFiles(true);
    } else if (file->kind == FILE_AUDIO)
        Menu_PlayMusic(path);
}

int Dirbrowse_Navigate(bool parent) {
    File *file = Dirbrowse_GetFileIndex(browserView.selected);
    char target[sizeof(cwd)];
    bool up = parent || (file && !strcmp(file->name, ".."));
    if (up) {
        if (!strcmp(cwd, ROOT_PATH) || strlen(cwd) <= strlen(ROOT_PATH))
            return -1;
        strcpy(target, cwd);
        target[strlen(target) - 1] = 0;
        char *slash = strrchr(target, '/');
        if (!slash)
            return -1;
        slash[1] = 0;
    } else {
        if (!file || !file->isDir || !Listing_MakePath(target, cwd, file->name))
            return -1;
        strcat(target, "/");
    }

    if (!readDirectory(&listing, target, true))
        return -1;
    if (up) {
        size_t length = strlen(target);
        const char *child = cwd + length;
        size_t bytes = strlen(child) - 1; // ignore the trailing slash
        browserView = BrowserView_Return(parentViews[length], &listing, child, bytes);
        parentViews[length] = (BrowserView){0};
    } else {
        parentViews[strlen(cwd)] = browserView;
        browserView = (BrowserView){0};
    }
    strcpy(cwd, target);
    return 0;
}

bool Dirbrowse_Jump(const char *path) {
    if (!Bookmarks_Valid(path, ROOT_PATH))
        return false;
    if (!strcmp(path, cwd))
        return true;
    if (!readDirectory(&listing, path, true))
        return false;
    strcpy(cwd, path);
    memset(parentViews, 0, sizeof(parentViews));
    browserView = (BrowserView){0};
    return true;
}

// Select a result without executing it. Commit the directory change only
// after the selected item has been found, just like ordinary navigation.
bool Dirbrowse_Reveal(const char *path) {
    const char *slash = strrchr(path, '/');
    if (!slash || !slash[1] || strlen(path) >= sizeof(cwd))
        return false;
    char parent[sizeof(cwd)];
    size_t length = slash - path + 1;
    memcpy(parent, path, length);
    parent[length] = 0;

    Listing next = {0};
    bool change = strcmp(parent, cwd) != 0;
    if (change && !readDirectory(&next, parent, true))
        return false;
    Listing *target = change ? &next : &listing;
    for (int i = 0; i < target->count; ++i) {
        if (!strcmp(target->items[i].name, slash + 1)) {
            if (change) {
                // Search can skip several levels. Keep only common ancestors.
                size_t common = 0;
                while (cwd[common] && cwd[common] == parent[common])
                    ++common;
                memset(parentViews + common, 0, (sizeof(cwd) - common) * sizeof(*parentViews));
                free(listing.items);
                listing = next;
                strcpy(cwd, parent);
                browserView = (BrowserView){0};
            }
            BrowserView_Select(&browserView, i, listing.count);
            return true;
        }
    }
    free(next.items);
    return false;
}
