#include <string.h>
#include <stdlib.h>
#include <errno.h>

#include "SDL_helper.h"
#include "archive.h"
#include "common.h"
#include "controls.h"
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
#include "usage_cache.h"

int multi_select_index;
char multi_select_dir[512];
static char primaryMarks[MAX_SELECTED][512];
char (*multi_select_paths)[512] = primaryMarks;
BrowserView browserView;
Listing listing;

// The active path has only one ancestor of each length. Its child name
// already lives in cwd, so we only need to remember the view at each level.
static BrowserView primaryHistory[sizeof(cwd)];
static BrowserView *parentViews = primaryHistory;

// Existing browser actions always operate on the focused listing. Swap
// ownership on focus, keeping both panels' selections and history in RAM.
typedef struct {
    Listing files;
    BrowserView view;
    char path[512], markedDir[512];
    int marked;
    char (*marks)[512];
    BrowserView *history;
} Panel;

static Panel other;
static bool split, rightPanel;
static char (*extraMarks)[512];
static BrowserView *extraHistory;

bool Dirbrowse_Split(void) { return split; }
bool Dirbrowse_Right(void) { return rightPanel; }

static void swapPath(char a[512], char b[512]) {
    char tmp[512];
    strcpy(tmp, a);
    strcpy(a, b);
    strcpy(b, tmp);
}

void Dirbrowse_Focus(bool right) {
    if (!split || right == rightPanel)
        return;
    swapPath(cwd, other.path);
    swapPath(multi_select_dir, other.markedDir);
    Listing files = listing;
    listing = other.files;
    other.files = files;
    BrowserView view = browserView;
    browserView = other.view;
    other.view = view;
    BrowserView *history = parentViews;
    parentViews = other.history;
    other.history = history;
    char (*marks)[512] = multi_select_paths;
    multi_select_paths = other.marks;
    other.marks = marks;
    int count = multi_select_index;
    multi_select_index = other.marked;
    other.marked = count;
    rightPanel = right;
}

void Dirbrowse_CloseSplit(void) {
    if (!split)
        return;
    if (rightPanel) {
        memcpy(primaryHistory, parentViews, sizeof(primaryHistory));
        memcpy(primaryMarks, multi_select_paths, multi_select_index * sizeof(*primaryMarks));
        parentViews = primaryHistory;
        multi_select_paths = primaryMarks;
    }
    free(other.files.items);
    free(extraMarks);
    free(extraHistory);
    other = (Panel){0};
    split = rightPanel = false;
}

bool Dirbrowse_ToggleSplit(void) {
    if (split) {
        Dirbrowse_CloseSplit();
        return true;
    }
    // Start at the same location without another directory read.
    extraMarks = malloc(sizeof(primaryMarks));
    extraHistory = malloc(sizeof(primaryHistory));
    size_t bytes = listing.count * sizeof(File);
    other.files.items = bytes ? malloc(bytes) : NULL;
    if (!extraMarks || !extraHistory || (bytes && !other.files.items)) {
        free(extraMarks);
        free(extraHistory);
        free(other.files.items);
        other = (Panel){0};
        return false;
    }
    if (bytes)
        memcpy(other.files.items, listing.items, bytes);
    other.files.count = listing.count;
    other.view = browserView;
    strcpy(other.path, cwd);
    other.marks = extraMarks;
    other.history = extraHistory;
    memcpy(other.history, parentViews, sizeof(primaryHistory));
    split = true;
    return true;
}

void Dirbrowse_SortPanels(void) {
    Listing_Sort(&listing, config_sort_by);
    browserView = (BrowserView){0};
    if (split) {
        Listing_Sort(&other.files, config_sort_by);
        other.view = (BrowserView){0};
    }
}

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
                  "Reading folder... %d items", count);
    if (canCancel)
        Pad_Hint(PAD_B, 788, 356, 260, Roboto, config_dark_theme ? WHITE : BLACK, "Cancel");
    SDL_RenderPresent(RENDERER);
    return true;
}

static bool readDirectory(Listing *out, const char *path, bool cancellable) {
    lastUpdate = lastPoll = SDL_GetTicks();
    canCancel = cancellable;
    return Listing_Read(out, path, strcmp(path, ROOT_PATH) != 0, config_sort_by, scanProgress);
}

// A write on one side can move or delete the folder shown on the other.
// Resolve the old highlight by name. Never leave stale entries actionable.
static void refreshOther(void) {
    char selected[256] = {0};
    if (other.files.count)
        strcpy(selected, other.files.items[other.view.selected].name);
    while (!readDirectory(&other.files, other.path, false)) {
        if ((errno != ENOENT && errno != ENOTDIR) || !strcmp(other.path, ROOT_PATH)) {
            free(other.files.items);
            other.files = (Listing){0};
            break;
        }
        other.path[strlen(other.path) - 1] = 0;
        strrchr(other.path, '/')[1] = 0;
        memset(other.history, 0, sizeof(primaryHistory));
        other.view = (BrowserView){0};
        selected[0] = 0;
    }
    int index = other.view.selected;
    for (int i = 0; i < other.files.count; ++i)
        if (!strcmp(selected, other.files.items[i].name)) {
            other.view.first += i - index;
            index = i;
            break;
        }
    BrowserView_Select(&other.view, index, other.files.count);
    // Writes can invalidate marked paths, including a renamed ancestor.
    other.marked = 0;
    other.markedDir[0] = 0;
}

bool Dirbrowse_ReloadActive(void) {
    char name[256] = "";
    if (listing.count)
        strcpy(name, listing.items[browserView.selected].name);
    if (!readDirectory(&listing, cwd, true))
        return false;
    int selected = browserView.selected;
    for (int i = 0; i < listing.count; ++i)
        if (!strcmp(name, listing.items[i].name)) {
            selected = i;
            break;
        }
    BrowserView_Select(&browserView, selected, listing.count);
    return true;
}

void Dirbrowse_PopulateFiles(bool clear) {
    Storage_Refresh();
    if (!readDirectory(&listing, cwd, false)) {
        // A failed refresh after a file operation must not leave stale targets.
        free(listing.items);
        listing = (Listing){0};
    }
    BrowserView_Select(&browserView, clear ? 0 : browserView.selected, listing.count);
    if (split)
        refreshOther();
}

File *Dirbrowse_GetFileIndex(int index) {
    return index >= 0 && index < listing.count ? &listing.items[index] : NULL;
}

static int markIndex(const File *file, bool active) {
    int count = active ? multi_select_index : other.marked;
    const char *path = active ? cwd : other.path;
    const char *dir = active ? multi_select_dir : other.markedDir;
    char (*marks)[512] = active ? multi_select_paths : other.marks;
    if (count && !strcmp(dir, path)) {
        size_t base = strlen(path);
        for (int i = 0; i < count; ++i)
            if (!strcmp(marks[i] + base, file->name))
                return i;
    }
    return -1;
}

int Dirbrowse_SelectionIndex(const File *file) {
    return markIndex(file, true);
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

static void drawPanel(bool active, int x) {
    const Listing *files = active ? &listing : &other.files;
    BrowserView view = active ? browserView : other.view;
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_Color muted = config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT;
    SDL_Color shade = config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT;
    SDL_Color accent = config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR;
    int firstY = split ? PANEL_LIST_Y : FILE_LIST_Y;
    int rowHeight = split ? PANEL_ROW_H : FILE_ROW_HEIGHT;
    int width = split ? PANEL_WIDTH : 1280;
    if (split) {
        const char *path = active ? cwd : other.path;
        const char *shortPath = path + strlen(ROOT_PATH) - 1;
        SDL_DrawRect(RENDERER, x, FILE_LIST_Y, width, firstY - FILE_LIST_Y, active ?
                     (config_dark_theme ? SDL_MakeColour(0, 107, 98, 255) : STATUS_BAR_LIGHT) : shade);
        SDL_DrawLabel(Roboto_small, x + 18, 174 - FC_GetLineHeight(Roboto_small) / 2,
                      width - 36, active ? WHITE : ink, *shortPath && shortPath[1] ? shortPath : "SD card   /", true);
        if (!files->count)
            SDL_DrawLabel(Roboto, x + 32, firstY + 24, width - 64, muted, "No items", false);
    }
    for (int i = view.first; i < files->count && i < view.first + FILES_PER_PAGE; ++i) {
        const File *file = &files->items[i];
        int y = firstY + rowHeight * (i - view.first);
        if (i == view.selected) {
            SDL_DrawRect(RENDERER, x, y, width, rowHeight, shade);
            if (split && active)
                SDL_DrawRect(RENDERER, x, y, 6, rowHeight, accent);
        }
        if (strcmp(file->name, "..")) {
            SDL_Texture *check = config_dark_theme ? icon_uncheck_dark : icon_uncheck;
            if (markIndex(file, active) >= 0)
                check = config_dark_theme ? icon_check_dark : icon_check;
            SDL_DrawImage(RENDERER, check, x + (split ? 12 : 20), y + (split ? 12 : 16));
        }
        int iconSize = split ? 54 : 72;
        SDL_DrawImageScale(RENDERER, fileIcon(file), x + (split ? 62 : 80), y + (rowHeight - iconSize + 1) / 2,
                           iconSize, iconSize);
        int nameRight = x + width - 20;
        if (!file->isDir) {
            char size[24];
            Utils_GetSizeString(size, file->size);
            int sizeWidth = FC_GetWidth(Roboto_small, "%s", size);
            SDL_DrawText(RENDERER, Roboto_small, nameRight - sizeWidth,
                         y + (split ? (rowHeight - FC_GetLineHeight(Roboto_small)) / 2 : 40), muted, size);
            nameRight -= sizeWidth + (split ? 14 : 24);
        }
        const char *label = !strcmp(file->name, "..") ? "Parent folder" : file->name;
        int left = x + (split ? 124 : 170);
        SDL_DrawLabel(Roboto, left, y + (rowHeight - FC_GetLineHeight(Roboto)) / 2,
                      nameRight - left, ink, label, false);
    }
}

void Dirbrowse_DisplayFiles(void) {
    SDL_DrawImage(RENDERER, icon_nav_drawer, 20, 58);
    SDL_DrawImage(RENDERER, icon_actions, 1196, 58);
    Pad_Draw(PAD_MINUS, 78, 109, 30);
    Pad_Draw(PAD_X, 1206, 109, 30);
    bool pending = FileOptions_HasClipboard();
    int button = split ? 102 : pending ? 554 : 794;
    SDL_DrawRect(RENDERER, button, 56, 170, 68, SDL_MakeColour(255, 255, 255, 40));
    Pad_Hint(PAD_L, button + 9, 90, 155, Roboto, WHITE, split ? "Single" : "Split");
    if (split && !pending)
        Pad_Hint(PAD_HORIZONTAL, 310, 90, 648, Roboto, WHITE, "Switch panel");
    else if (!split && pending)
        SDL_DrawLabel(Roboto, 110, 54, 429, WHITE, cwd, true);
    else if (!split)
        SDL_DrawLabel(Roboto_large, 110, 90 - FC_GetLineHeight(Roboto_large) / 2, 666, WHITE, cwd, true);
    if (pending)
        FileOptions_DisplayClipboard();
    Textures_DrawNavigation(NAV_SEARCH, 1021, 90);
    Pad_Draw(PAD_PLUS, 1000, 107, 30);
    SDL_DrawText(RENDERER, Roboto, 1055, 90 - FC_GetLineHeight(Roboto) / 2, WHITE, "Search");
    drawPanel(true, rightPanel ? PANEL_WIDTH : 0);
    if (split) {
        drawPanel(false, rightPanel ? 0 : PANEL_WIDTH);
        SDL_DrawRect(RENDERER, PANEL_WIDTH - 1, FILE_LIST_Y, 2, 720 - FILE_LIST_Y, BAR_COLOUR);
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
        UsageCache_Invalidate();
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
    memset(parentViews, 0, sizeof(primaryHistory));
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
