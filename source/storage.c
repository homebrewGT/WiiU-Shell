#include "storage.h"
#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#ifdef __WIIU__
#include <coreinit/filesystem_fsa.h>
#else
#include <sys/statvfs.h>
#endif

static SDL_Thread *worker;
static SDL_atomic_t finished;
static bool dirty = true;
static char label[48] = "Checking SD...";
static uint64_t freeBytes;

static int SDLCALL query(void *unused) {
    (void)unused;
    bool ok = false;
#ifdef __WIIU__
    // WUT's statvfs rejects the SD mount. The runtime already initialized
    // FSA and mounted the card. Give this query its own client.
    FSAClientHandle client = FSAAddClient(NULL);
    if (client > 0) {
        ok = FSAGetFreeSpaceSize(client, "/vol/external01", &freeBytes) == FS_ERROR_OK;
        FSADelClient(client);
    }
#else
    struct statvfs v;
    if (!statvfs(".", &v)) {
        freeBytes = (uint64_t)v.f_bavail * v.f_frsize;
        ok = true;
    }
#endif
    SDL_AtomicSet(&finished, 1);
    return ok;
}

void Storage_Refresh(void) {
    dirty = true;
}

const char *Storage_Label(void) {
    if (worker && SDL_AtomicGet(&finished)) {
        int ok;
        SDL_WaitThread(worker, &ok);
        worker = NULL;
        if (ok) {
            static const char *units[] = {"B", "KB", "MB", "GB", "TB"};
            double size = freeBytes;
            int unit = 0;
            while (size >= 1024 && unit < 4) {
                size /= 1024;
                ++unit;
            }
            snprintf(label, sizeof(label), "SD   %.*f %s free", unit ? 2 : 0, size, units[unit]);
        } else
            strcpy(label, "SD space unavailable");
    }
    if (!worker && dirty) {
        dirty = false;
        SDL_AtomicSet(&finished, 0);
        worker = SDL_CreateThreadWithStackSize(query, "SD free space", 64 * 1024, NULL);
        if (!worker)
            strcpy(label, "SD space unavailable");
    }
    return label;
}

void Storage_Shutdown(void) {
    if (worker)
        SDL_WaitThread(worker, NULL);
    worker = NULL;
}
