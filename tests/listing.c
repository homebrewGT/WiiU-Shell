// Run in a disposable empty directory. See tests/run.sh.
#include "listing.h"
#include "fs.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool stop(int count) { return count < 100; }

static void writeFile(const char *path, long size) {
    FILE *f = fopen(path, "wb");
    assert(f);
    if (size) {
        assert(!fseek(f, size - 1, SEEK_SET));
        assert(fputc(42, f) == 42);
    }
    assert(!fclose(f));
}

int main(void) {
    Listing list = {0};
    assert(Listing_Read(&list, "./", false, 0, NULL) && !list.count);
    assert(Listing_Read(&list, "./", true, 0, NULL) && list.count == 1);
    assert(!strcmp(list.items[0].name, ".."));
    assert(!mkdir("z", 0777));
    writeFile("a %s 你好.JPG", 42);
    writeFile("B.ogg", 1);
    writeFile("..real", 0);
    assert(Listing_Read(&list, "./", true, 0, NULL));
    assert(list.count == 5 && list.items[1].isDir && !strcmp(list.items[1].name, "z"));
    assert(!strcmp(list.items[2].name, "..real"));
    assert(list.items[3].kind == FILE_IMAGE && list.items[3].size == 42);
    assert(list.items[4].kind == FILE_AUDIO);
    assert(Listing_Next(&list, 4, FILE_IMAGE, true) == 3);
    assert(Listing_Next(&list, 3, FILE_AUDIO, false) == 4);
    assert(Listing_Next(&list, 4, FILE_AUDIO, false) == 4);
    assert(Listing_Next(&list, 3, FILE_TEXT, true) == -1);
    Listing_Sort(&list, 1);
    assert(!strcmp(list.items[2].name, "B.ogg"));
    Listing_Sort(&list, 2);
    assert(list.items[2].size == 42 && !strcmp(list.items[0].name, ".."));
    Listing_Sort(&list, 3);
    assert(list.items[2].size == 0 && list.items[4].size == 42);
    char path[512], name[257];
    assert(!Listing_MakePath(path, "./", "."));
    assert(!Listing_MakePath(path, "./", ".."));
    assert(!Listing_MakePath(path, "./", ""));
    assert(!Listing_MakePath(path, "./", "foo/bar"));
    assert(!Listing_MakePath(path, "./", "foo\\bar"));
    assert(Listing_MakePath(path, "./", "50% こんにちは"));
    memset(name, 'x', sizeof(name));
    name[256] = 0;
    assert(!Listing_MakePath(path, "./", name));
    name[255] = 0;
    assert(Listing_MakePath(path, "./", name));
    char base[300];
    memset(base, 'x', sizeof(base));
    base[256] = 0;
    assert(!Listing_MakePath(path, base, name));
    for (int i = 0; i < 3000; ++i) {
        snprintf(path, sizeof(path), "entry%04d", i);
        writeFile(path, 0);
    }
    File *old = list.items;
    assert(!Listing_Read(&list, "./", false, 0, stop));
    assert(!Listing_Read(&list, "./missing/", false, 0, NULL));
    assert(list.items == old && list.count == 5);
    for (int sort = 0; sort < 4; ++sort) {
        assert(Listing_Read(&list, "./", false, sort, NULL));
        assert(list.count == 3004 && list.items[0].isDir);
    }
    free(list.items);

    const char *examples[] = {"a.XML", "b.JsOn", "c.LOG", "d.ini", "e.conf", "f.md",
                              "g.yaml", "h.yml", "i.csv", "j.Txt", "k.lua", "l.cfg",
                              "m.c", "n.H", "o.cpp", "p.hpp", "q.asm"};
    int expected = sizeof(examples) / sizeof(*examples);
    assert(!mkdir("texts", 0777));
    for (size_t i = 0; i < sizeof(examples) / sizeof(*examples); ++i) {
        snprintf(path, sizeof(path), "texts/%s", examples[i]);
        writeFile(path, 0);
    }
    writeFile("texts/z.json.bin", 0);
    writeFile("texts/README", 0);
    assert(!mkdir("texts/folder.xml", 0777));
    Listing texts = {0};
    assert(Listing_Read(&texts, "texts/", false, 0, NULL));
    assert(texts.count == expected + 3 && texts.items[0].isDir && texts.items[0].kind == FILE_GENERIC);
    for (int i = 1; i <= expected; ++i)
        assert(texts.items[i].kind == FILE_TEXT);
    assert(texts.items[expected + 1].kind == FILE_GENERIC && texts.items[expected + 2].kind == FILE_APP);
    free(texts.items);

    assert(!FS_RecursiveMakeDir("z/sub/dir/"));
    writeFile("z/sub/dir/large", FS_COPY_CHUNK + 5);
    writeFile("z/sub/empty", 0);
    void *buffer = malloc(FS_COPY_CHUNK);
    assert(buffer);
    assert(FS_CopyTree("z", "z/sub/loop", buffer, NULL));
    assert(FS_CopyTree("z/sub/dir/large", "z/sub/dir/large", buffer, NULL));
    assert(!FS_CopyTree("z", "copy", buffer, NULL));
    assert(FS_GetFileSize("copy/sub/dir/large") == FS_COPY_CHUNK + 5);
    assert(!access("copy/sub/empty", F_OK));
    assert(FS_RemoveTree("..") && FS_RemoveTree("./"));
    assert(!FS_RemoveTree("copy"));
    assert(access("copy", F_OK) && !access("z/sub/empty", F_OK));

    strcpy(path, "deep");
    for (int i = 0; i < 80; ++i)
        strcat(path, "/d");
    assert(!FS_RecursiveMakeDir(path));
    strcat(path, "/leaf");
    writeFile(path, 5);
    assert(!FS_CopyTree("deep", "tree", buffer, NULL));
    memcpy(path, "tree", 4);
    assert(FS_GetFileSize(path) == 5);
    assert(!FS_RemoveTree("tree") && access("tree", F_OK));
    free(buffer);
    puts("Listing, path and copy tests passed");
}
