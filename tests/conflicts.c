#include "clipboard.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static bool full, failRestore, failCleanup;

ssize_t __real_write(int, const void *, size_t);
ssize_t __wrap_write(int fd, const void *data, size_t length) {
    if (full) {
        errno = ENOSPC;
        return -1;
    }
    return __real_write(fd, data, length);
}

int __real_rename(const char *, const char *);
int __wrap_rename(const char *src, const char *dst) {
    if (failRestore && !strcmp(src, "out/file (2).txt")) {
        errno = EIO;
        return -1;
    }
    return __real_rename(src, dst);
}

int __real_remove(const char *);
int __wrap_remove(const char *path) {
    if (failCleanup && !strcmp(path, "out/file (2).txt")) {
        errno = EACCES;
        return -1;
    }
    return __real_remove(path);
}

static void put(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f && fputs(data, f) >= 0 && !fclose(f));
}

static void expect(const char *path, const char *data) {
    FILE *f = fopen(path, "rb");
    char content[64] = {0};
    assert(f && fread(content, 1, sizeof(content), f) == strlen(data));
    assert(!strcmp(content, data) && !fclose(f));
}

static bool cancelVerify(const char *stage, const char *name, uint32_t offset, uint32_t size) {
    assert(name && offset <= size);
    return strcmp(stage, "Verifying") != 0;
}

static void conflict(Clipboard *c, PasteChoice choice) {
    assert(Clipboard_Paste(c, "out/", NULL) == EEXIST);
    assert(c->conflict.path[0] && c->conflict.choice == PASTE_ASK);
    c->conflict.choice = choice;
}

static void sameFolder(void) {
    Clipboard c = {0};
    char items[][512] = {"local/note.txt", "local/project.v1"};
    assert(!FS_RecursiveMakeDir("local/project.v1/sub/"));
    put("local/note.txt", "original");
    put("local/note (2).txt", "previous");
    put("local/project.v1/sub/item", "child");
    for (int move = 0; move < 2; ++move) {
        assert(!Clipboard_Set(&c, items, 2, move));
        assert(Clipboard_Paste(&c, "local/", NULL) == EEXIST);
        assert(c.conflict.sameItem && !c.conflict.replaceable && c.next == 0);
        // Even a stale or invalid Replace choice must never target itself.
        c.conflict.replaceable = true;
        c.conflict.choice = PASTE_REPLACE;
        assert(Clipboard_Paste(&c, "local/", NULL) == EEXIST);
        assert(!c.conflict.replaceable && c.next == 0);
        expect("local/note.txt", "original");
        c.conflict.choice = PASTE_KEEP_BOTH;
        assert(Clipboard_Paste(&c, "local/", NULL) == EEXIST);
        assert(c.conflict.sameItem && !c.conflict.replaceable && c.next == 1);
        expect(move ? "local/note (4).txt" : "local/note (3).txt", "original");
        expect("local/note (2).txt", "previous");
        expect("local/note.txt", "original");
        c.conflict.choice = PASTE_KEEP_BOTH;
        assert(!Clipboard_Paste(&c, "local/", NULL));
        expect(move ? "local/project.v1 (3)/sub/item" : "local/project.v1 (2)/sub/item", "child");
        expect("local/project.v1/sub/item", "child");
    }
    assert(!Clipboard_Set(&c, items, 2, true));
    assert(Clipboard_Paste(&c, "local/", NULL) == EEXIST);
    Clipboard_Skip(&c);
    assert(Clipboard_Paste(&c, "local/", NULL) == EEXIST);
    assert(!FS_MakeDir("away"));
    // After canceling the prompt, a new destination still performs the move.
    assert(!Clipboard_Paste(&c, "away/", NULL));
    expect("away/project.v1/sub/item", "child");
    assert(!FS_DirExists("local/project.v1"));
    expect("local/note.txt", "original");
    puts("Same-folder duplicates, self-replacement protection, skip and move retry passed");
}

int main(void) {
    sameFolder();
    Clipboard c = {0};
    assert(!FS_RecursiveMakeDir("in/dir.v1/nested/"));
    assert(!FS_RecursiveMakeDir("out/dir.v1/nested/"));
    assert(!FS_MakeDir("other"));
    put("in/dir.v1/nested/key", "new");
    put("out/dir.v1/nested/key", "old");
    char paths[][512] = {"in/dir.v1", "in/file.txt", "in/file (2).txt"};
    assert(!Clipboard_Set(&c, paths, 1, false));
    conflict(&c, PASTE_REPLACE);
    assert(!c.conflict.replaceable);
    conflict(&c, PASTE_KEEP_BOTH);
    assert(!strcmp(c.conflict.alternative, "out/dir.v1 (2)"));
    assert(!Clipboard_Paste(&c, "out/", NULL));
    expect("out/dir.v1 (2)/nested/key", "new");
    expect("out/dir.v1/nested/key", "old");
    assert(!Clipboard_Set(&c, paths, 1, true));
    conflict(&c, PASTE_KEEP_BOTH);
    assert(!Clipboard_Paste(&c, "out/", NULL));
    expect("out/dir.v1 (3)/nested/key", "new");
    assert(!FS_DirExists("in/dir.v1"));

    put("in/file.txt", "fresh");
    put("in/file (2).txt", "queued");
    put("out/file.txt", "old");
    put("other/file.txt", "old");
    assert(!Clipboard_Set(&c, paths + 1, 2, false));
    conflict(&c, PASTE_KEEP_BOTH);
    assert(!strcmp(c.conflict.alternative, "out/file (3).txt"));
    put("out/file (3).txt", "taken");
    conflict(&c, PASTE_KEEP_BOTH);
    assert(!strcmp(c.conflict.alternative, "out/file (4).txt"));
    assert(!Clipboard_Paste(&c, "out/", NULL));
    expect("out/file (4).txt", "fresh");
    expect("out/file (3).txt", "taken");
    expect("out/file (2).txt", "queued");
    assert(!Clipboard_Set(&c, paths + 1, 2, true));
    conflict(&c, PASTE_ASK);
    Clipboard_Skip(&c);
    assert(c.next == 1);
    conflict(&c, PASTE_ASK);
    Clipboard_Skip(&c);
    assert(!c.paths && !c.count);
    expect("in/file.txt", "fresh");
    expect("in/file (2).txt", "queued");
    assert(!remove("out/file (2).txt"));

    assert(!Clipboard_Set(&c, paths + 1, 1, false));
    conflict(&c, PASTE_REPLACE);
    assert(Clipboard_Paste(&c, "other/", NULL) == EEXIST);
    expect("other/file.txt", "old");
    conflict(&c, PASTE_REPLACE);
    put("out/file.txt", "changed");
    conflict(&c, PASTE_REPLACE);
    full = true;
    assert(Clipboard_Paste(&c, "out/", NULL) == ENOSPC);
    full = false;
    expect("out/file.txt", "changed");
    assert(access("out/file (2).txt", F_OK));
    conflict(&c, PASTE_REPLACE);
    assert(Clipboard_Paste(&c, "out/", cancelVerify) == ECANCELED);
    expect("out/file.txt", "changed");
    expect("in/file.txt", "fresh");

    conflict(&c, PASTE_REPLACE);
    failRestore = true;
    assert(Clipboard_Paste(&c, "out/", cancelVerify) == PASTE_RESTORE_FAILED);
    failRestore = false;
    assert(!c.next && !strcmp(c.conflict.alternative, "out/file (2).txt"));
    expect(c.conflict.alternative, "changed");
    assert(!rename(c.conflict.alternative, "out/file.txt"));
    conflict(&c, PASTE_REPLACE);
    failCleanup = true;
    assert(Clipboard_Paste(&c, "out/", NULL) == PASTE_BACKUP_LEFT);
    failCleanup = false;
    assert(c.next == c.count);
    expect(c.conflict.alternative, "changed");
    expect("out/file.txt", "fresh");
    assert(!remove(c.conflict.alternative));

    assert(!Clipboard_Set(&c, paths + 1, 1, true));
    put("in/file.txt", "moved");
    conflict(&c, PASTE_REPLACE);
    assert(!Clipboard_Paste(&c, "out/", NULL));
    expect("out/file.txt", "moved");
    assert(access("in/file.txt", F_OK) && access("out/file (2).txt", F_OK));
    assert(!FS_MakeDir("in/file.txt"));
    assert(!Clipboard_Set(&c, paths + 1, 1, false));
    conflict(&c, PASTE_ASK);
    assert(!c.conflict.replaceable);
    Clipboard_Clear(&c);
    puts("Conflict choices, nested folders, stale prompts, verification, low space and rollback passed");
}
