#include "clipboard.h"
#include "storage.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static uint64_t available = 10;
static int queries;
bool Storage_Query(uint64_t *bytes, uint64_t *capacity) {
    assert(!capacity);
    ++queries;
    *bytes = available;
    return true;
}

static void put(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f && fputs(data, f) >= 0 && !fclose(f));
}

static void check(const char *path, const char *data) {
    char buf[40] = {0};
    FILE *f = fopen(path, "rb");
    assert(f && fread(buf, 1, sizeof(buf), f) == strlen(data) && !strcmp(buf, data) && !fclose(f));
}

static bool stop(const char *action, const char *name, uint32_t offset, uint32_t size) {
    assert(name && offset <= size);
    return strcmp(action, "Checking space") != 0;
}

int main(void) {
    Clipboard c = {0};
    PasteBatch b = {0};
    char paths[][512] = {"from/a", "from/b", "from/folder"};
    assert(!FS_RecursiveMakeDir("from/folder/sub/"));
    assert(!FS_MakeDir("to"));
    put("from/a", "one");
    put("from/b", "two");
    put("from/folder/sub/data", "three");
    assert(!Clipboard_Set(&c, paths, 3, false));
    assert(Clipboard_PasteBatch(&c, "to/", stop, &b) == ECANCELED && !queries);
    assert(Clipboard_PasteBatch(&c, "to/", NULL, &b) == ENOSPC && queries == 1);
    assert(!c.next && c.plannedBytes == 11 && access("to/a", F_OK) && !FS_DirExists("to/folder"));
    available = 11;
    assert(!Clipboard_PasteBatch(&c, "to/", NULL, &b) && queries == 2);
    assert(!strcmp(b.first, "to/a"));
    check("to/folder/sub/data", "three");

    assert(!Clipboard_Set(&c, paths, 3, true));
    b = (PasteBatch){.apply = PASTE_SKIP};
    assert(!Clipboard_PasteBatch(&c, "to/", NULL, &b) && b.skipped == 3 && !*b.first);
    assert(queries == 2);
    check("from/a", "one");
    assert(!Clipboard_Set(&c, paths, 3, false));
    b = (PasteBatch){.apply = PASTE_KEEP_BOTH};
    assert(!Clipboard_PasteBatch(&c, "to/", NULL, &b));
    check("to/folder (2)/sub/data", "three");
    check("to/a (2)", "one");
    check("to/b (2)", "two");
    put("from/a", "updated");
    put("from/b", "next");
    available = 6;
    assert(!Clipboard_Set(&c, paths, 3, false));
    b = (PasteBatch){.apply = PASTE_REPLACE};
    assert(Clipboard_PasteBatch(&c, "to/", NULL, &b) == ENOSPC && !c.next);
    check("to/a", "one");
    assert(access("to/a (3)", F_OK));
    // A fresh paste has no retained permission to overwrite.
    b = (PasteBatch){0};
    assert(Clipboard_PasteBatch(&c, "to/", NULL, &b) == EEXIST && !c.next);
    available = 100;
    b.apply = c.conflict.choice = PASTE_REPLACE;
    assert(Clipboard_PasteBatch(&c, "to/", NULL, &b) == EEXIST && c.next == 2);
    assert(!c.conflict.replaceable && !strcmp(c.conflict.path, "to/folder"));
    check("to/a", "updated");
    check("to/b", "next");
    check("to/folder/sub/data", "three");
    Clipboard_Clear(&c);
    assert(!Clipboard_Set(&c, paths, 3, true));
    assert(Clipboard_PasteBatch(&c, "from/", NULL, &b) == EEXIST && c.conflict.sameItem);
    Clipboard_Clear(&c);
    int before = queries;
    assert(!FS_MakeDir("empty"));
    available = 0;
    assert(!Clipboard_Set(&c, paths, 3, true));
    assert(!Clipboard_Paste(&c, "empty/", NULL) && before == queries);
    check("empty/folder/sub/data", "three");
    puts("Preflight, no-write low-space stops, retry, fast renames and scoped apply-to-all passed");
}
