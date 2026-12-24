#include "tree_scan.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void create(const char *name, off_t bytes) {
    int fd = open(name, O_CREAT | O_WRONLY, 0600);
    assert(fd >= 0 && !ftruncate(fd, bytes));
    close(fd);
}

static void finish(TreeScan *scan) {
    while (scan->running)
        Tree_Step(scan);
}

static bool found(const TreeScan *scan, const char *path, bool dir) {
    for (int i = 0; i < scan->count; ++i)
        if (!strcmp(scan->hits[i].path, path) && scan->hits[i].isDir == dir)
            return true;
    return false;
}

int main(void) {
    TreeScan scan;
    assert(!mkdir("root", 0700));
    assert(!mkdir("root/Empty", 0700));
    assert(!mkdir("root/Match folder", 0700));
    assert(!mkdir("root/Match folder/sub", 0700));
    create("root/match.txt", 0);
    create("root/Match folder/sub/match.txt", 123);
    create("root/Match folder/sub/50% 日本語", 15);
    create("root/large1", 3000000000LL);
    create("root/large2", 3000000000LL);
    create("match.txt", 1000);

    Tree_Start(&scan, "root", NULL);
    finish(&scan);
    assert(scan.bytes == 6000000138ULL && scan.files == 5 && scan.folders == 3);
    assert(!scan.skipped && !scan.hits && !scan.dir);
    Tree_Free(&scan);

    Tree_Start(&scan, "root/", "MaTcH");
    finish(&scan);
    assert(scan.count == 3);
    assert(found(&scan, "root/match.txt", false));
    assert(found(&scan, "root/Match folder/sub/match.txt", false));
    assert(found(&scan, "root/Match folder", true));
    Tree_Free(&scan);

    Tree_Start(&scan, "root", "% 日本");
    finish(&scan);
    assert(scan.count == 1 && found(&scan, "root/Match folder/sub/50% 日本語", false));
    Tree_Free(&scan);

    Tree_Start(&scan, "root/Empty", "a");
    finish(&scan);
    assert(!scan.skipped && !scan.count && !scan.bytes && !scan.folders && !scan.files);
    Tree_Free(&scan);

    Tree_Start(&scan, "missing", NULL);
    finish(&scan);
    assert(scan.skipped == 1);
    Tree_Free(&scan);

    assert(!symlink("../..", "root/Match folder/loop"));
    Tree_Start(&scan, "root", NULL);
    finish(&scan);
    assert(scan.skipped == 1 && scan.bytes == 6000000138ULL);
    Tree_Free(&scan);

    char path[512] = "deep";
    assert(!mkdir(path, 0700));
    for (int i = 0; i < 100; ++i) {
        strcat(path, "/a");
        assert(!mkdir(path, 0700));
    }
    strcat(path, "/target");
    create(path, 120);
    Tree_Start(&scan, "deep", "target");
    finish(&scan);
    assert(scan.count == 1 && scan.folders == 100 && scan.bytes == 120);
    Tree_Free(&scan);

    Tree_Start(&scan, "root", "match");
    while (scan.running && (!scan.pending || !scan.count))
        Tree_Step(&scan);
    assert(scan.running && scan.dir);
    Tree_Free(&scan);
    assert(!scan.pending && !scan.dir && !scan.hits && !scan.running);

    assert(!mkdir("many", 0700));
    for (int i = 0; i <= SEARCH_LIMIT; ++i) {
        snprintf(path, sizeof(path), "many/hit%d", i);
        create(path, 0);
    }
    Tree_Start(&scan, "many", "hit");
    finish(&scan);
    assert(scan.limited && scan.count == SEARCH_LIMIT);
    Tree_Free(&scan);
    puts("Recursive search and size tests passed");
}
