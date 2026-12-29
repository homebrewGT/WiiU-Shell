#include "bookmarks.h"
#include "config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define ROOT "/vol/external01/"
#define BASE "wiiu/WiiU-Shell/"

static void writeConfig(const char *value) {
    FILE *f = fopen(BASE "config.cfg", "w");
    assert(f && fputs(value, f) >= 0 && !fclose(f));
}

int main(void) {
    Bookmarks list;
    assert(!mkdir("wiiu", 0777));
    assert(!mkdir(BASE, 0777));
    writeConfig("theme = 1\nsortBy = 3\n");
    assert(!Config_Load() && config_dark_theme && config_sort_by == 3 && config_text_size == TEXT_MEDIUM);
    assert(!config_guide_seen);
    config_guide_seen = true;
    assert(!Config_Save(config_dark_theme, config_sort_by));
    config_guide_seen = false;
    assert(!Config_Load() && config_guide_seen && config_dark_theme && config_sort_by == 3);
    for (int old = 0; old <= 2; ++old) {
        char data[80];
        snprintf(data, sizeof(data), "theme = 1\nsortBy = 2\ntextSize = %d\n", old);
        writeConfig(data);
        assert(!Config_Load() && config_text_points[config_text_size] == 20 + old * 5);
    }
    for (int size = 0; size < TEXT_SIZE_COUNT; ++size) {
        if (size)
            assert(config_text_points[size] > config_text_points[size - 1]);
        config_text_size = size;
        assert(!Config_Save(true, 2));
        config_text_size = -1;
        assert(!Config_Load() && config_text_size == size && config_sort_by == 2 && config_dark_theme);
    }
    writeConfig("theme = 0\nsortBy = -1\ntextSize = 88\n");
    assert(!Config_Load() && config_text_size == TEXT_MEDIUM && config_sort_by == 0);
    assert(Bookmarks_Load(&list, ROOT) && list.count == 0);
    assert(!Bookmarks_Add(&list, "/vol/other/", ROOT));
    assert(!Bookmarks_Add(&list, ROOT "abc/../", ROOT));
    assert(!Bookmarks_Add(&list, ROOT "abc\nxyz/", ROOT));
    assert(!Bookmarks_Add(&list, ROOT "no-slash", ROOT));
    assert(Bookmarks_Add(&list, ROOT "Café 100%/", ROOT));
    assert(!Bookmarks_Add(&list, ROOT "café 100%/", ROOT));
    assert(Bookmarks_Add(&list, ROOT, ROOT));
    assert(Bookmarks_Add(&list, ROOT "music/", ROOT));
    assert(Bookmarks_Remove(&list, 1));
    assert(!Bookmarks_Remove(&list, -1) && !Bookmarks_Remove(&list, 2));
    assert(Bookmarks_Load(&list, ROOT) && list.count == 2);
    assert(!strcmp(list.paths[0], ROOT "Café 100%/") && !strcmp(list.paths[1], ROOT "music/"));
    assert(!rename(BASE "bookmarks.txt", BASE "bookmarks.txt.bak"));
    assert(Bookmarks_Load(&list, ROOT) && list.count == 2);
    assert(Bookmarks_Remove(&list, 1));
    for (int i = 1; i < BOOKMARK_LIMIT; ++i) {
        char path[80];
        snprintf(path, sizeof(path), ROOT "folder %d/", i);
        assert(Bookmarks_Add(&list, path, ROOT));
    }
    assert(!Bookmarks_Add(&list, ROOT "extra/", ROOT));
    assert(Bookmarks_Load(&list, ROOT) && list.count == BOOKMARK_LIMIT);
    assert(!mkdir(BASE "bookmarks.txt.tmp", 0777));
    assert(!Bookmarks_Remove(&list, 0) && list.count == BOOKMARK_LIMIT);
    assert(Bookmarks_Load(&list, ROOT) && list.count == BOOKMARK_LIMIT);
    puts("Settings migration, bookmark persistence, validation, recovery and save errors passed");
}
