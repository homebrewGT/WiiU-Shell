#include "storage.h"
#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

static SDL_Thread *worker;
static SDL_atomic_t finished;
static bool dirty = true;
static char label[64] = "Checking SD...";
static uint64_t freeBytes, totalBytes;

static int SDLCALL query(void *unused) {
    (void)unused;
    bool ok = Storage_Query(&freeBytes, &totalBytes);
    SDL_AtomicSet(&finished, 1);
    return ok;
}

void Storage_Refresh(void) {
    dirty = true;
}

static void formatSize(char out[24], uint64_t bytes) {
    static const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    double size = bytes;
    int unit = 0;
    while (size >= 1024 && unit < 4) {
        size /= 1024;
        ++unit;
    }
    snprintf(out, 24, "%.*f %s", unit ? 2 : 0, size, units[unit]);
}

const char *Storage_Label(void) {
    if (worker && SDL_AtomicGet(&finished)) {
        int ok;
        SDL_WaitThread(worker, &ok);
        worker = NULL;
        if (ok) {
            char available[24], capacity[24];
            formatSize(available, freeBytes);
            if (totalBytes && totalBytes >= freeBytes) {
                formatSize(capacity, totalBytes);
                snprintf(label, sizeof(label), "SD   %s free of %s", available, capacity);
            } else
                snprintf(label, sizeof(label), "SD   %s free", available);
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
