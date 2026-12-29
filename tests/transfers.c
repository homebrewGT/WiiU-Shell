#include "clipboard.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef WITH_SDL
#include "transfer.h"
#include <SDL2/SDL.h>
static SDL_threadID ui;
static int serviced;
static bool cancel;
static bool service(const char *action, const char *name, uint32_t offset, uint32_t size) {
    assert(SDL_ThreadID() == ui && action && name && offset <= size);
    ++serviced;
    return !cancel;
}
#endif

static bool rejectRename;
int __real_rename(const char *, const char *);
int __wrap_rename(const char *from, const char *to) {
    if (rejectRename) {
#ifdef WITH_SDL
        assert(SDL_ThreadID() != ui);
        SDL_Delay(50);
#endif
        errno = ENOTEMPTY;
        return -1;
    }
    return __real_rename(from, to);
}

static void pattern(const char *path, bool write) {
    FILE *f = fopen(path, write ? "wb" : "rb");
    assert(f);
    for (int i = 0; i < FS_COPY_CHUNK * 2 + 137; ++i) {
        unsigned char value = (i * 19 + i / 37) % 251;
        if (write)
            assert(fputc(value, f) == value);
        else
            assert(fgetc(f) == value);
    }
    if (!write)
        assert(fgetc(f) == EOF);
    assert(!fclose(f));
}

#ifndef WITH_SDL
static bool damage;
static bool check(const char *action, const char *name, uint32_t offset, uint32_t size) {
    assert(name && offset <= size);
    if (damage && !strcmp(action, "Copying") && offset == size) {
        FILE *f = fopen("fault/parent/child/grandchild/data.bin", "r+b");
        assert(f);
        assert(fputc(255, f) == 255);
        assert(!fclose(f));
        damage = false;
    }
    return true;
}

#endif

int main(void) {
    Clipboard clip = {0};
    char paths[2][512] = {"src/parent", "src/second"};
    assert(!FS_RecursiveMakeDir("src/parent/child/grandchild/"));
    assert(!FS_MakeDir("src/parent/empty"));
    assert(!FS_MakeDir("src/second"));
    assert(!FS_MakeDir("dst"));
    assert(!FS_MakeDir("fault"));
    assert(!FS_MakeDir("moved"));
    assert(!FS_MakeDir("retry"));
    pattern("src/parent/child/grandchild/data.bin", true);
    FILE *empty = fopen("src/parent/zero", "wb");
    assert(empty && !fclose(empty));

    assert(!Clipboard_Set(&clip, paths, 1, false));
    strcpy(paths[0], "new selection");
    assert(Clipboard_Paste(&clip, "src/", NULL) == EEXIST);
    assert(clip.conflict.sameItem && !clip.conflict.replaceable);
    assert(!strcmp(clip.conflict.alternative, "src/parent (2)"));
    assert(Clipboard_Paste(&clip, "src/parent/child/", NULL) == EINVAL);
    assert(clip.count == 1 && !clip.next);
#ifdef WITH_SDL
    ui = SDL_ThreadID();
    assert(!Transfer_Run(&clip, "dst/", service));
#else
    assert(!Clipboard_Paste(&clip, "dst/", check));
#endif
    assert(!clip.count && !clip.paths);
    pattern("src/parent/child/grandchild/data.bin", false);
    pattern("dst/parent/child/grandchild/data.bin", false);
    assert(FS_DirExists("dst/parent/empty") && !access("dst/parent/zero", F_OK));

    strcpy(paths[0], "src/parent");
    assert(!Clipboard_Set(&clip, paths, 1, true));
    assert(Clipboard_Paste(&clip, "dst/", NULL) == EEXIST);
    assert(clip.count && !clip.next && FS_DirExists("src/parent"));
    rejectRename = true;
#ifdef WITH_SDL
    serviced = 0;
    cancel = true;
    assert(Transfer_Run(&clip, "fault/", service) == ECANCELED);
    assert(FS_DirExists("src/parent") && clip.count);
    cancel = false;
    assert(!Transfer_Run(&clip, "moved/", service));
    assert(serviced >= 2);
#else
    damage = true;
    assert(Clipboard_Paste(&clip, "fault/", check) == EIO);
    assert(!damage && clip.count && !clip.next);
    pattern("src/parent/child/grandchild/data.bin", false);
    assert(FS_DirExists("src/parent/empty") && !access("src/parent/zero", F_OK));
    assert(!Clipboard_Paste(&clip, "moved/", check));
#endif
    assert(access("src/parent", F_OK));
    assert(FS_DirExists("moved/parent/empty") && !access("moved/parent/zero", F_OK));
    pattern("moved/parent/child/grandchild/data.bin", false);

    rejectRename = false;
    strcpy(paths[0], "moved/parent");
    assert(!Clipboard_Set(&clip, paths, 2, true));
    assert(!FS_MakeDir("src/parent"));
    assert(!FS_MakeDir("retry/second"));
    assert(Clipboard_Paste(&clip, "retry/", NULL) == EEXIST);
    assert(clip.next == 1 && FS_DirExists("src/second"));
    pattern("retry/parent/child/grandchild/data.bin", false);
    assert(!Clipboard_Paste(&clip, "dst/", NULL));
    assert(FS_DirExists("dst/second") && !clip.count);
    Clipboard_Clear(&clip);
    puts("Clipboard, nested copy, move and retry tests passed");
}
