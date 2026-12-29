#include <fcntl.h>
#include "usage_cache.h"
#include <assert.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static uint64_t space = 90000000;
bool Storage_Query(uint64_t *freeBytes, uint64_t *total) {
    *freeBytes = space;
    *total = 100000000;
    return true;
}

static Listing list;
static UsageScan scan;
static UsageCache cache;
static void start(bool force, const char *root) {
    assert(Listing_Read(&list, root, true, 2, NULL));
    assert(Usage_Start(&scan, &list, root));
    UsageCache_Begin(&cache, &scan, force);
    while (cache.checking)
        UsageCache_Step(&cache, &scan);
}
static void finish(void) {
    while (scan.index < scan.count)
        Usage_Step(&scan);
    assert(UsageCache_Save(&cache, &scan));
}
static void release(void) {
    Usage_Free(&scan);
    UsageCache_Close(&cache);
}
static void writeText(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    assert(f && fputs(text, f) >= 0 && !fclose(f));
}
int main(void) {
    assert(!mkdir("wiiu", 0700) && !mkdir("wiiu/WiiU-Shell", 0700));
    assert(!mkdir("root", 0700) && !mkdir("root/z", 0700) && !mkdir("root/z/a", 0700));
    writeText("root/direct","ab");
    writeText("root/z/a/example", "12345");
    start(false, "root/");
    assert(!cache.previous);
    finish();
    assert(scan.bytes == 7 && scan.top == 2);
    release();
    start(false, "root/");
    assert(cache.cached && scan.index == scan.count && scan.bytes == 7 && scan.files == 2);
    assert(!strcmp(scan.largest[0].path,"root/z/a/example") && scan.items[0].bytes == 5);
    release();
    start(true, "root/");
    assert(!cache.cached && cache.previous);
    Usage_Step(&scan);
    assert(!UsageCache_Save(&cache, &scan)); // canceled
    release();
    start(false, "root/");
    assert(cache.cached);
    release();
    writeText("root/z/a/example","123456");
    start(false, "root/");
    assert(!cache.cached && cache.previousBytes == 7);
    finish();
    assert(scan.bytes == 8);
    release();
    assert(!mkdir("root/z/a/empty",0700));
    struct timespec t[]={{1234567800,0},{1234567800,0}};
    assert(!utimensat(AT_FDCWD, "root/z/a", t, 0));
    start(false, "root/");
    assert(!cache.cached);
    finish();
    release();
    space--;
    start(false, "root/");
    assert(!cache.cached);
    finish();
    release();
    UsageCache_Invalidate();
    start(false, "root/");
    assert(!cache.cached && cache.previous);
    finish();
    release();
    start(false, "root/z/");
    assert(!cache.cached && !cache.previous);
    release();
    assert(!symlink("direct", "root/unsupported"));
    start(true, "root/");
    // A non-regular entry inside a subtree makes the scan partial.
    assert(!symlink("example", "root/z/a/link"));
    while (scan.index < scan.count)
        Usage_Step(&scan);
    assert(scan.skipped && !UsageCache_Save(&cache, &scan));
    release();
    assert(!unlink("root/z/a/link") && !unlink("root/unsupported"));
    start(false, "root/");
    assert(cache.previous);
    finish();
    release();
    writeText("root/direct", "abc");
    start(false, "root/");
    assert(!cache.cached && cache.previous);
    finish();
    release();
    assert(!truncate("wiiu/WiiU-Shell/usage.idx", 15));
    start(false, "root/");
    assert(!cache.cached && !cache.previous);
    finish();
    release();
    start(false, "root/");
    assert(cache.cached);
    release();
    start(false, "wiiu/WiiU-Shell/");
    assert(!scan.count);
    finish();
    release();
    start(false, "wiiu/WiiU-Shell/");
    assert(cache.cached && !scan.files);
    release();
    free(list.items);
    puts("Storage index reuse, scope, cancel, direct and nested changes, invalidation and corruption passed");
}
