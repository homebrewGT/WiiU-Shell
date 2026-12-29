#include <inttypes.h>
#include <sys/stat.h>
#include <time.h>

#include "SDL_helper.h"
#include "common.h"
#include "controls.h"
#include "bookmarks.h"
#include "config.h"
#include "dirbrowse.h"
#include "menu_scan.h"
#include "osk.h"
#include "state.h"
#include "status_bar.h"
#include "textures.h"
#include "touch_helper.h"
#include "tree_scan.h"
#include "usage.h"
#include "usage_cache.h"
#include "storage.h"
#include "utils.h"

#define ROWS 7
#define ROW_H 72
#define FOOTER_Y (140 + ROWS * ROW_H)

static SDL_Color primary(void) { return config_dark_theme ? WHITE : BLACK; }
static SDL_Color secondary(void) { return config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT; }
static SDL_Color highlight(void) { return config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT; }
static SDL_Color accent(void) { return config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR; }

static void header(const char *title, PadButton key, const char *action) {
    SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawRect(RENDERER, 0, 0, 1280, 40, config_dark_theme ? STATUS_BAR_DARK : STATUS_BAR_LIGHT);
    SDL_DrawRect(RENDERER, 0, 40, 1280, 100, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);
    StatusBar_DisplayTime();
    SDL_DrawImage(RENDERER, icon_back, 40, 66);
    SDL_DrawLabel(Roboto_large, 120, 70, 890, WHITE, title, false);
    if (action)
        Pad_Hint(key, 1032, 90, 241, Roboto, WHITE, action);
    SDL_DrawRect(RENDERER, 0, FOOTER_Y, 1280, 720 - FOOTER_Y, highlight());
}

static bool tapped(TouchInfo touch, int left, int top, int right, int bottom) {
    return touch.state == TouchEnded && touch.tapType != TapNone &&
           tapped_inside(touch, left, top, right, bottom);
}

// Limit work between input polls and throttle progress redraws. No worker
// thread owns the directory, so leaving either view closes it immediately.
static bool updateScan(TreeScan *scan, Uint32 lastDraw) {
    Uint32 start = SDL_GetTicks();
    if (!scan->running)
        return start - lastDraw >= 1000;
    do {
        Tree_Step(scan);
    } while (scan->running && SDL_GetTicks() - start < 8);
    return !scan->running || SDL_GetTicks() - lastDraw >= 100;
}

static void drawSearch(const TreeScan *scan, int index, const char *query, bool failed) {
    char title[300];
    snprintf(title, sizeof(title), "Search   %s", query);
    header(title, PAD_PLUS, "Edit search");
    int first = index / ROWS * ROWS;
    if (!scan->count) {
        const char *message = scan->running ? "Searching folders..." :
                              scan->skipped ? "No matches in the items read" : "No matching files or folders";
        SDL_DrawText(RENDERER, Roboto, 48, 188, primary(), message);
        SDL_DrawLabel(Roboto_small, 48, 240, 1160, secondary(), cwd, true);
    }
    for (int i = first; i < first + ROWS && i < scan->count; ++i) {
        const SearchHit *hit = &scan->hits[i];
        int y = 140 + (i - first) * ROW_H;
        if (i == index)
            SDL_DrawRect(RENDERER, 0, y, 1280, ROW_H, highlight());
        SDL_Texture *icon = hit->isDir ? (config_dark_theme ? icon_dir_dark : icon_dir) : icon_file;
        SDL_DrawImageScale(RENDERER, icon, 30, y + 7, 58, 58);
        const char *name = strrchr(hit->path, '/') + 1;
        char parent[512];
        size_t length = name - hit->path;
        memcpy(parent, hit->path, length);
        parent[length] = 0;
        SDL_DrawLabel(Roboto, 106, y + 4, 1140, primary(), name, false);
        SDL_DrawLabel(Roboto_small, 106, y + 39, 1140, secondary(), parent, true);
    }
    char progress[48];
    snprintf(progress, sizeof(progress), "Searched %u items", scan->files + scan->folders);
    const char *status = failed ? "Could not open folder" :
                         scan->limited ? "Limit reached. Refine search" :
                         scan->running ? progress : scan->skipped ? "Partial results" : "Results";
    SDL_DrawTextf(RENDERER, Roboto_small, 30, 669, primary(), "%s   %d / %d", status,
                  scan->count ? index + 1 : 0, scan->count);
    Pad_Hint(PAD_A, 540, 682, 234, Roboto_small, primary(), "Show in folder");
    Pad_Hint(PAD_B, 785, 682, 152, Roboto_small, primary(), "Back");
    Pad_Hint(PAD_L, 969, 682, 145, Roboto_small, accent(), "Prev");
    Pad_Hint(PAD_R, 1129, 682, 145, Roboto_small, accent(), "Next");
    SDL_RenderPresent(RENDERER);
}

void Menu_Search(void) {
    char query[256];
    if (!OSK_Display("Search files and folders", "", query))
        return;
    TreeScan scan;
    Tree_Start(&scan, cwd, query);
    TouchInfo touch = {0};
    Uint32 lastDraw = 0, repeat = 0;
    int index = 0;
    bool redraw = true, failed = false;
    while (AppRunning()) {
        Input_Update();
        Touch_Process(&touch);
        uint32_t input = Input_KeysDown();
        if ((input & KEY_B) || tapped(touch, 0, 40, 114, 139) || tapped(touch, 773, FOOTER_Y, 958, 719))
            break;
        if ((input & KEY_PLUS) || tapped(touch, 1020, 40, 1280, 139)) {
            char edited[256];
            if (OSK_Display("Search files and folders", query, edited) && strcmp(edited, query)) {
                Tree_Free(&scan);
                strcpy(query, edited);
                Tree_Start(&scan, cwd, query);
                index = 0;
                failed = false;
            }
            Touch_Init(&touch);
            redraw = true;
            continue;
        }
        Uint32 now = SDL_GetTicks();
        if (input & (KEY_UP | KEY_DOWN))
            repeat = now + 320;
        else if ((Input_KeysHeld() & (KEY_UP | KEY_DOWN)) && SDL_TICKS_PASSED(now, repeat)) {
            input |= Input_KeysHeld() & (KEY_UP | KEY_DOWN);
            repeat = now + 75;
        }
        if (scan.count) {
            int old = index;
            if (input & KEY_UP)
                --index;
            else if (input & KEY_DOWN)
                ++index;
            else if ((input & (KEY_LEFT | KEY_L)) || tapped(touch, 960, FOOTER_Y, 1119, 720))
                index -= ROWS;
            else if ((input & (KEY_RIGHT | KEY_R)) || tapped(touch, 1120, FOOTER_Y, 1280, 720))
                index += ROWS;
            index = SDL_clamp(index, 0, scan.count - 1);

            bool reveal = (input & KEY_A) || tapped(touch, 527, FOOTER_Y, 772, 719);
            if (tapped(touch, 0, 140, 1280, FOOTER_Y - 1)) {
                int row = index / ROWS * ROWS + (touch.firstTouch.py - 140) / ROW_H;
                if (row < scan.count) {
                    index = row;
                    reveal = true;
                }
            }
            if (old != index) {
                redraw = true;
                failed = false;
            }
            if (reveal) {
                if (Dirbrowse_Reveal(scan.hits[index].path))
                    break;
                failed = true;
                redraw = true;
            }
        }
        if (updateScan(&scan, lastDraw) || redraw) {
            drawSearch(&scan, index, query, failed);
            redraw = false;
            lastDraw = SDL_GetTicks();
        } else if (!scan.running)
            SDL_Delay(5);
    }
    Tree_Free(&scan);
}

static void drawBookmarks(const Bookmarks *list, int index, const char *message) {
    header("Folder bookmarks", PAD_Y, "Add here");
    if (!list->count) {
        SDL_DrawLabel(Roboto, 48, 195, 1170, primary(), "Choose Add here to bookmark this folder.", false);
        SDL_DrawLabel(Roboto_small, 48, 248, 1170, secondary(), cwd, true);
    }
    int first = index / ROWS * ROWS;
    for (int i = first; i < first + ROWS && i < list->count; ++i) {
        int y = 140 + (i - first) * ROW_H;
        if (i == index)
            SDL_DrawRect(RENDERER, 0, y, 1280, ROW_H, highlight());
        SDL_DrawImageScale(RENDERER, config_dark_theme ? icon_dir_dark : icon_dir, 30, y + 7, 58, 58);
        char path[512];
        strcpy(path, list->paths[i]);
        path[strlen(path) - 1] = 0;
        const char *name = !strcmp(list->paths[i], ROOT_PATH) ? "SD card" : Utils_Basename(path);
        SDL_DrawLabel(Roboto, 106, y + 4, 1140, primary(), name, false);
        SDL_DrawLabel(Roboto_small, 106, y + 39, 1140, secondary(), list->paths[i], true);
    }
    if (message)
        SDL_DrawLabel(Roboto_small, 28, 669, 520, primary(), message, false);
    else {
        Pad_Hint(PAD_A, 28, 682, 233, Roboto_small, primary(), "Open folder");
        Pad_Hint(PAD_B, 280, 682, 175, Roboto_small, primary(), "Back");
    }
    if (list->count) {
        Pad_Hint(PAD_X, 586, 682, 218, Roboto_small, accent(), "Remove");
        SDL_DrawTextf(RENDERER, Roboto_small, 807, 669, primary(), "%d / %d", index + 1, list->count);
        Pad_Hint(PAD_L, 969, 682, 145, Roboto_small, accent(), "Prev");
        Pad_Hint(PAD_R, 1129, 682, 145, Roboto_small, accent(), "Next");
    }
    SDL_RenderPresent(RENDERER);
}

// Both entry points share the same storage and duplicate handling. Only
// read the SD card when opening Bookmarks or explicitly adding a shortcut.
static Bookmarks savedFolders;

static const char *addBookmark(const char *path, int *index) {
    int existing = Bookmarks_Index(&savedFolders, path);
    if (existing >= 0) {
        *index = existing;
        return "Already bookmarked";
    }
    if (savedFolders.count == BOOKMARK_LIMIT)
        return "All 32 bookmarks are in use";
    if (!Bookmarks_Add(&savedFolders, path, ROOT_PATH))
        return "Cannot save bookmarks.txt";
    *index = savedFolders.count - 1;
    return "Folder bookmarked";
}

const char *Menu_BookmarkFolder(const char *path) {
    int index;
    if (!Bookmarks_Load(&savedFolders, ROOT_PATH))
        return "Cannot read bookmarks.txt";
    return addBookmark(path, &index);
}

void Menu_Bookmarks(void) {
    bool writable = Bookmarks_Load(&savedFolders, ROOT_PATH);
    int index = Bookmarks_Index(&savedFolders, cwd);
    if (index < 0)
        index = 0;
    const char *message = writable ? NULL : "Cannot read bookmarks.txt";
    TouchInfo touch = {0};
    BrowserTap last = {0};
    Uint32 lastDraw = 0;
    bool redraw = true;
    while (AppRunning()) {
        Input_Update();
        Touch_Process(&touch);
        uint32_t input = Input_KeysDown();
        if (input & (KEY_B | KEY_MINUS) || tapped(touch, 0, 40, 114, 139) ||
            (!message && tapped(touch, 257, FOOTER_Y, 525, 719)))
            break;
        if (!message && tapped(touch, 0, FOOTER_Y, 256, 719))
            input |= KEY_A;
        bool tap = tapped(touch, 0, 140, 1279, FOOTER_Y - 1);
        if (input || (touch.state == TouchEnded && !tap) || touch.tapType == TapLong)
            last.pending = false;
        if (input || touch.state == TouchEnded) {
            redraw = true;
            message = writable ? NULL : "Cannot read bookmarks.txt";
        }
        if ((input & KEY_Y) || tapped(touch, 1020, 40, 1279, 139)) {
            if (writable)
                message = addBookmark(cwd, &index);
        } else if (savedFolders.count && ((input & KEY_X) || tapped(touch, 550, FOOTER_Y, 795, 719))) {
            if (writable && Bookmarks_Remove(&savedFolders, index)) {
                if (index && index >= savedFolders.count)
                    --index;
                message = "Bookmark removed";
            } else
                message = "Cannot save bookmarks.txt";
        } else if (savedFolders.count) {
            if (input & KEY_UP)
                --index;
            else if (input & KEY_DOWN)
                ++index;
            else if ((input & (KEY_LEFT | KEY_L)) || tapped(touch, 960, FOOTER_Y, 1119, 719))
                index -= ROWS;
            else if ((input & (KEY_RIGHT | KEY_R)) || tapped(touch, 1120, FOOTER_Y, 1279, 719))
                index += ROWS;
            index = SDL_clamp(index, 0, savedFolders.count - 1);
            bool open = input & KEY_A;
            if (tap) {
                int target = index / ROWS * ROWS + (touch.firstTouch.py - 140) / ROW_H;
                if (target < savedFolders.count) {
                    index = target;
                    open = touch.tapType == TapShort && BrowserView_DoubleTap(&last, index, SDL_GetTicks());
                } else
                    last.pending = false;
            }
            if (open) {
                if (Dirbrowse_Jump(savedFolders.paths[index]))
                    break;
                message = "Folder unavailable or canceled";
                Touch_Init(&touch);
            }
        }
        if (redraw || SDL_GetTicks() - lastDraw >= 1000) {
            drawBookmarks(&savedFolders, index, message);
            lastDraw = SDL_GetTicks();
            redraw = false;
        } else
            SDL_Delay(5);
    }
}

static void formatTime(char out[32], time_t timestamp) {
    // WUT translates a missing filesystem timestamp to the FAT epoch.
    struct tm *date = timestamp > 315532800 ? localtime(&timestamp) : NULL;
    if (!date || !strftime(out, 32, "%Y-%m-%d   %H:%M:%S", date))
        strcpy(out, "Unavailable");
}

static void field(int row, const char *label, const char *value) {
    int y = 166 + row * 61;
    SDL_DrawText(RENDERER, Roboto, 52, y, secondary(), label);
    if (row < 2 && FC_GetWidth(Roboto, "%s", value) > 936)
        SDL_DrawWrappedPath(Roboto_small, 292, y - 11, 936, 58, primary(), value);
    else
        SDL_DrawLabel(Roboto, 292, y, 936, primary(), value, row == 1);
}

void Menu_Properties(void) {
    File *file = Dirbrowse_GetFileIndex(browserView.selected);
    if (!file)
        return;
    char path[512], parent[512];
    strcpy(parent, cwd);
    const char *name = file->name;
    bool fits = true;
    if (!strcmp(name, "..")) {
        // Resolve the parent shortcut before inspecting it.
        strcpy(path, cwd);
        path[strlen(path) - 1] = 0;
        *strrchr(path, '/') = 0;
        if (strlen(path) + 1 == strlen(ROOT_PATH)) {
            name = "SD card";
            strcpy(parent, "Volume root");
        } else {
            name = strrchr(path, '/') + 1;
            parent[name - path] = 0;
        }
    } else
        fits = Listing_MakePath(path, cwd, name);
    struct stat info;
    bool known = fits && stat(path, &info) == 0;
    char created[32], modified[32];
    // On Wii U, WUT maps the volume's creation time into st_ctime.
    formatTime(created, known ? info.st_ctime : 0);
    formatTime(modified, known ? info.st_mtime : 0);

    TreeScan scan = {0};
    if (file->isDir && fits)
        Tree_Start(&scan, path, NULL);
    else if (file->isDir)
        scan.skipped = 1;
    else
        scan.bytes = known ? (uint32_t)info.st_size : file->size;

    TouchInfo touch = {0};
    bool redraw = true, fullPath = false;
    Uint32 lastDraw = 0;
    while (AppRunning()) {
        Input_Update();
        Touch_Process(&touch);
        uint32_t input = Input_KeysDown();
        if ((input & (KEY_A | KEY_B)) || tapped(touch, 0, 40, 114, 139) ||
            tapped(touch, 1020, FOOTER_Y, 1280, 720))
            break;
        if ((input & KEY_X) || tapped(touch, 1020, 40, 1280, 139)) {
            fullPath = !fullPath;
            redraw = true;
        }
        if (!updateScan(&scan, lastDraw) && !redraw) {
            if (!scan.running)
                SDL_Delay(5);
            continue;
        }
        header(file->isDir ? "Folder properties" : "File properties", PAD_X, fullPath ? "Details" : "Full path");
        if (fullPath)
            SDL_DrawWrappedPath(Roboto_small, 52, 164, 1176, FOOTER_Y - 184, primary(),
                                fits ? path : "Path exceeds the browser limit");
        else {
            char size[32], total[96], counts[96], mode[64];
            Utils_GetSizeString(size, scan.bytes);
            snprintf(total, sizeof(total), "%s   (%" PRIu64 " bytes)%s", size, scan.bytes,
                     scan.running ? "   counting..." : scan.skipped ? "   partial" : "");
            snprintf(counts, sizeof(counts), "%u file%s, %u subfolder%s",
                     scan.files, scan.files == 1 ? "" : "s", scan.folders, scan.folders == 1 ? "" : "s");
            if (known)
                snprintf(mode, sizeof(mode), "%s   (%03o)", (info.st_mode & 0222) ? "Writable" : "Read only",
                         (unsigned)info.st_mode & 0777);
            else
                strcpy(mode, "Unavailable");
            field(0, "Name", name);
            field(1, "Parent", parent);
            field(2, "Type", file->isDir ? "Folder" : "File");
            field(3, "Size", total);
            if (file->isDir)
                field(4, "Contains", counts);
            field(file->isDir ? 5 : 4, "Created", created);
            field(file->isDir ? 6 : 5, "Modified", modified);
            field(file->isDir ? 7 : 6, "Permissions", mode);
        }
        if (scan.skipped)
            SDL_DrawTextf(RENDERER, Roboto_small, 52, 669, primary(), "Partial count   %u skipped", scan.skipped);
        else if (file->isDir)
            SDL_DrawText(RENDERER, Roboto_small, 52, 669, primary(),
                         scan.running ? "Counting files and folders..." : "Includes all subfolders");
        Pad_Hint(PAD_B, 1060, 682, 210, Roboto, accent(), scan.running ? "Cancel" : "Close");
        SDL_RenderPresent(RENDERER);
        lastDraw = SDL_GetTicks();
        redraw = false;
    }
    Tree_Free(&scan);
}

// Reserve the first row for the scope and total. Percentages compare file
// contents under the selected folder, independent of SD allocation overhead.
enum { USAGE_Y = 140 + ROW_H, USAGE_ROWS = ROWS - 1 };

static void drawUsage(const UsageScan *scan, bool ready, bool top, int index, bool failed,
                      const UsageCache *cache, bool saved) {
    bool busy = cache->checking || scan->index < scan->count;
    const char *title = top ? "Largest files" : "Storage analyzer";
    header(title, PAD_Y, busy || !ready ? NULL : top ? "Overview" : "Top files");
    if (!busy && ready)
        Pad_Hint(PAD_X, 797, 90, 210, Roboto, WHITE, "Rescan");
    char text[160], size[32];
    Utils_GetSizeString(size, scan->bytes + scan->tree.bytes);
    snprintf(text, sizeof(text), "%s    %u files", size, scan->files + scan->tree.files);
    SDL_DrawLabel(Roboto, 32, 158, 480, primary(), text, false);
    SDL_DrawLabel(Roboto_small, 526, 146, 714, secondary(), cwd, true);
    const char *state = cache->cached ? "Saved results   /   Quick check passed" :
                        scan->skipped ? "Incomplete scan   /   Index unchanged" :
                        saved ? "Analysis saved" : "Results in memory only";
    if (!busy && ready && cache->previous && !cache->cached && !scan->skipped) {
        uint64_t old = cache->previousBytes;
        Utils_GetSizeString(size, old > scan->bytes ? old - scan->bytes : scan->bytes - old);
        snprintf(text, sizeof(text), "%s   /   %c%s   /   %+" PRId64 " files", state,
                 old > scan->bytes ? '-' : '+', size, (int64_t)scan->files - cache->previousFiles);
        state = text;
    }
    if (ready && !busy)
        SDL_DrawLabel(Roboto_small, 526, 177, 714, secondary(), state, false);
    int count = top ? scan->top : scan->count;
    if (cache->checking) {
        SDL_DrawLabel(Roboto, 76, 308, 1120, primary(), "Checking saved results...", false);
    } else if (busy) {
        snprintf(text, sizeof(text), "Scanning item %d of %d", scan->index + 1, scan->count);
        SDL_DrawLabel(Roboto, 76, 308, 1120, primary(), text, false);
        SDL_DrawLabel(Roboto_small, 76, 368, 1120, secondary(), scan->tree.running ?
                      scan->tree.current : scan->items[scan->index].entry->name, true);
        SDL_DrawRect(RENDERER, 76, 429, 1120, 12, highlight());
        SDL_DrawRect(RENDERER, 76, 429, 1120 * scan->index / scan->count, 12, accent());
    } else if (!count) {
        SDL_DrawLabel(Roboto, 76, 308, 1120, primary(),
                      !ready ? "Not enough memory to scan this folder" : "No items to show", false);
    } else {
        int first = index / USAGE_ROWS * USAGE_ROWS;
        for (int i = first; i < count && i < first + USAGE_ROWS; ++i) {
            const UsageItem *item = top ? NULL : &scan->items[i];
            const char *name = top ? scan->largest[i].path + strlen(cwd) : item->entry->name;
            uint64_t bytes = top ? scan->largest[i].bytes : item->bytes;
            double share = scan->bytes ? (double)bytes / scan->bytes : 0;
            int y = USAGE_Y + ROW_H * (i - first);
            if (i == index)
                SDL_DrawRect(RENDERER, 0, y, 1280, ROW_H, highlight());
            SDL_Texture *icon = item && item->entry->isDir ?
                                (config_dark_theme ? icon_dir_dark : icon_dir) : icon_file;
            SDL_DrawImageScale(RENDERER, icon, 24, y + 6, 56, 56);
            SDL_DrawLabel(Roboto, 98, y + 8, 778, primary(), name, top);
            SDL_DrawRect(RENDERER, 98, y + 51, 772, 7, BAR_COLOUR);
            if (bytes)
                SDL_DrawRect(RENDERER, 98, y + 51, SDL_max(1, (int)(772 * share)), 7, accent());
            Utils_GetSizeString(size, bytes);
            snprintf(text, sizeof(text), "%s%s", item && item->partial ? "~ " : "", size);
            SDL_DrawLabel(Roboto, 905, y + 18, 190, primary(), text, false);
            if (bytes && share < .001)
                strcpy(text, "<0.1%");
            else
                snprintf(text, sizeof(text), "%.1f%%", share * 100);
            SDL_DrawLabel(Roboto, 1120, y + 18, 145, primary(), text, false);
        }
    }
    if (busy || !ready)
        Pad_Hint(PAD_B, 38, 682, 308, Roboto_small, primary(), busy ? "Cancel scan" : "Back");
    else {
        snprintf(text, sizeof(text), "%s%d / %d", failed ? "Cannot open   " : scan->skipped ? "Partial results   " : "",
                 count ? index + 1 : 0, count);
        SDL_DrawLabel(Roboto_small, 32, 665, 370, primary(), text, false);
        Pad_Hint(PAD_A, 413, 682, 272, Roboto_small, primary(), "Show in folder");
        Pad_Hint(PAD_B, 714, 682, 176, Roboto_small, primary(), "Back");
        Pad_Hint(PAD_L, 969, 682, 145, Roboto_small, accent(), "Prev");
        Pad_Hint(PAD_R, 1129, 682, 145, Roboto_small, accent(), "Next");
    }
    SDL_RenderPresent(RENDERER);
}

// The filesystem's free-space query can block. While it runs, the worker
// exclusively owns the scan and the main thread only paints a waiting view.
typedef struct {
    UsageScan *scan;
    UsageCache *cache;
    bool save, force;
    SDL_atomic_t done;
} IndexJob;

static int SDLCALL indexWorker(void *context) {
    IndexJob *job = context;
    bool ok = true;
    if (job->save)
        ok = UsageCache_Save(job->cache, job->scan);
    else
        UsageCache_Begin(job->cache, job->scan, job->force);
    SDL_AtomicSet(&job->done, 1);
    return ok;
}

static bool indexIO(UsageScan *scan, UsageCache *cache, bool save, bool force) {
    IndexJob job = {.scan = scan, .cache = cache, .save = save, .force = force};
    SDL_Thread *thread = SDL_CreateThreadWithStackSize(indexWorker, "Storage index", 96 * 1024, &job);
    if (!thread)
        return indexWorker(&job);
    Uint32 start = SDL_GetTicks();
    bool cancel = false;
    while (!SDL_AtomicGet(&job.done)) {
        if (SDL_GetTicks() - start >= 100) {
            if (!AppRunning()) {
                cancel = true;
                break;
            }
            Input_Update();
            if (!save && (Input_KeysDown() & KEY_B))
                cancel = true;
            header("Storage analyzer", PAD_X, NULL);
            SDL_DrawText(RENDERER, Roboto, 54, 214, primary(),
                         cancel ? "Finishing..." : save ? "Saving results..." : "Opening saved results...");
            SDL_RenderPresent(RENDERER);
        }
        SDL_Delay(4);
    }
    int result;
    SDL_WaitThread(thread, &result);
    return result && !cancel;
}

void Menu_Usage(void) {
    UsageScan scan = {0};
    UsageCache cache = {0};
    bool force = false;
rescan:
    if (!Dirbrowse_ReloadActive())
        return;
    bool ready = Usage_Start(&scan, &listing, cwd);
    if (ready && !indexIO(&scan, &cache, false, force)) {
        UsageCache_Close(&cache);
        Usage_Free(&scan);
        return;
    }
    bool saved = false, finished = false;
    TouchInfo touch = {0};
    bool top = false, failed = false, redraw = true;
    int index = 0;
    Uint32 lastDraw = 0;
    while (AppRunning()) {
        Input_Update();
        Touch_Process(&touch);
        uint32_t input = Input_KeysDown();
        if (input & KEY_B || tapped(touch, 0, 40, 115, 139) ||
            tapped(touch, finished ? 682 : 0, FOOTER_Y, finished ? 958 : 368, 719))
            break;
        Uint32 now = SDL_GetTicks();
        if (!finished && ready) {
            do {
                if (cache.checking)
                    UsageCache_Step(&cache, &scan);
                else
                    Usage_Step(&scan);
                finished = !cache.checking && scan.index == scan.count;
            } while (!finished && SDL_GetTicks() - now < 8);
            if (finished && !cache.cached) {
                saved = indexIO(&scan, &cache, true, false);
                if (saved)
                    Storage_Refresh();
            }
            redraw |= finished || now - lastDraw >= 100;
        } else if (ready) {
            if ((input & KEY_X) || tapped(touch, 760, 40, 1019, 139)) {
                UsageCache_Close(&cache);
                Usage_Free(&scan);
                force = true;
                goto rescan;
            }
            if ((input & KEY_Y) || tapped(touch, 1020, 40, 1279, 139)) {
                top = !top;
                index = 0;
                redraw = true;
                failed = false;
            }
            int count = top ? scan.top : scan.count;
            if (count) {
                int old = index;
                if (input & KEY_UP)
                    --index;
                else if (input & KEY_DOWN)
                    ++index;
                else if ((input & (KEY_LEFT | KEY_L)) || tapped(touch, 960, FOOTER_Y, 1119, 719))
                    index -= USAGE_ROWS;
                else if ((input & (KEY_RIGHT | KEY_R)) || tapped(touch, 1120, FOOTER_Y, 1279, 719))
                    index += USAGE_ROWS;
                index = SDL_clamp(index, 0, count - 1);
                bool reveal = (input & KEY_A) || tapped(touch, 391, FOOTER_Y, 681, 719);
                if (tapped(touch, 0, USAGE_Y, 1279, FOOTER_Y - 1)) {
                    int hit = index / USAGE_ROWS * USAGE_ROWS + (touch.firstTouch.py - USAGE_Y) / ROW_H;
                    if (hit < count) {
                        index = hit;
                        reveal = true;
                    }
                }
                if (index != old) {
                    failed = false;
                    redraw = true;
                }
                if (reveal) {
                    char path[512];
                    if (top)
                        strcpy(path, scan.largest[index].path);
                    else if (!Listing_MakePath(path, cwd, scan.items[index].entry->name))
                        path[0] = 0;
                    if (path[0] && Dirbrowse_Reveal(path))
                        break;
                    failed = redraw = true;
                }
            }
        }
        if (redraw || now - lastDraw >= 1000) {
            drawUsage(&scan, ready, top, index, failed, &cache, saved);
            lastDraw = SDL_GetTicks();
            redraw = false;
        } else if (scan.index == scan.count)
            SDL_Delay(5);
    }
    UsageCache_Close(&cache);
    Usage_Free(&scan);
}
