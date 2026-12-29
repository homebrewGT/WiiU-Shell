#include "storage.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>

static SDL_atomic_t calls;
static SDL_threadID ui;

int __wrap_statvfs(const char *path, struct statvfs *v) {
    assert(SDL_ThreadID() != ui && !strcmp(path, "."));
    int index = SDL_AtomicAdd(&calls, 1);
    v->f_bavail = 10 * 1024 * 256;
    v->f_blocks = index == 2 ? 0 : 128 * 1024 * 256;
    v->f_frsize = 4096;
    return index == 1 ? -1 : 0;
}

static void waitFor(const char *text) {
    for (int i = 0; i < 1000; ++i) {
        if (strstr(Storage_Label(), text))
            return;
        SDL_Delay(1);
    }
    assert(0 && "SD query timeout");
}

int main(void) {
    ui = SDL_ThreadID();
    waitFor("10.00 GB free of 128.00 GB");
    for (int i = 0; i < 100; ++i)
        assert(strstr(Storage_Label(), "free"));
    assert(SDL_AtomicGet(&calls) == 1);
    Storage_Refresh();
    Storage_Refresh();
    waitFor("unavailable");
    assert(SDL_AtomicGet(&calls) == 2);
    Storage_Refresh();
    waitFor("free");
    assert(!strcmp(Storage_Label(), "SD   10.00 GB free"));
    Storage_Refresh();
    Storage_Label();
    Storage_Shutdown();
    assert(SDL_AtomicGet(&calls) == 4);
    puts("Background space query, caching, error recovery and shutdown passed");
}
