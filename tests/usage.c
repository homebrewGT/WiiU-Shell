#include "usage.h"

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void file(const char *path, off_t length) {
    int fd = open(path, O_CREAT | O_WRONLY, 0600);
    assert(fd >= 0 && !ftruncate(fd, length) && !close(fd));
}

int main(void) {
    Listing list = {0};
    UsageScan scan;
    assert(!mkdir("root", 0700));
    assert(Listing_Read(&list, "root/", true, 0, NULL));
    assert(Usage_Start(&scan, &list, "root/") && !scan.count);
    Usage_Free(&scan);
    assert(!mkdir("root/empty", 0700));
    assert(!mkdir("root/tree", 0700));
    assert(!mkdir("root/tree/deep", 0700));
    file("root/tree/deep/one", 3000000000LL);
    file("root/tree/two", 2500000000LL);
    file("root/direct", 3500000000LL);
    for (int i = 0; i < 100; ++i) {
        char path[64];
        snprintf(path, sizeof(path), "root/tree/small-%d", i);
        file(path, i);
    }
    assert(Listing_Read(&list, "root/", true, 0, NULL));
    assert(Usage_Start(&scan, &list, "root/"));
    while (scan.index < scan.count)
        Usage_Step(&scan);
    assert(scan.count == 3 && scan.files == 103 && !scan.skipped);
    assert(scan.bytes == 9000004950ULL);
    assert(scan.items[0].bytes == 5500004950ULL && !strcmp(scan.items[0].entry->name, "tree"));
    assert(scan.items[1].bytes == 3500000000ULL && !scan.items[2].bytes);
    assert(scan.top == USAGE_TOP && !strcmp(scan.largest[0].path, "root/direct"));
    assert(!strcmp(scan.largest[1].path, "root/tree/deep/one"));
    assert(scan.largest[USAGE_TOP - 1].bytes == 53);
    assert(!strcmp(list.items[1].name, "empty"));
    Usage_Free(&scan);

    assert(Usage_Start(&scan, &list, "root/"));
    while (!scan.tree.dir)
        Usage_Step(&scan);
    Usage_Free(&scan);
    assert(!scan.tree.dir && !scan.tree.pending && !scan.items && !scan.largest);
    assert(!symlink("../..", "root/tree/loop"));
    assert(Usage_Start(&scan, &list, "root/"));
    while (scan.index < scan.count)
        Usage_Step(&scan);
    assert(scan.skipped == 1 && scan.items[0].partial && scan.bytes == 9000004950ULL);
    Usage_Free(&scan);
    free(list.items);
    puts("Analyzer ranking, 64-bit totals, partial scans, top 50, empty folders and cancellation passed");
}
