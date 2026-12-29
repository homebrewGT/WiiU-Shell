#include "bookmarks.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define FILE_PATH "wiiu/WiiU-Shell/bookmarks.txt"
#define TEMP_PATH FILE_PATH ".tmp"
#define BACKUP_PATH FILE_PATH ".bak"

bool Bookmarks_Valid(const char *path, const char *root) {
    size_t length = strlen(path);
    return length && length < 512 && !strncmp(path, root, strlen(root)) &&
           path[length - 1] == '/' && !strpbrk(path, "\r\n\\:") &&
           !strstr(path, "//") && !strstr(path, "/../") && !strstr(path, "/./");
}

int Bookmarks_Index(const Bookmarks *list, const char *path) {
    for (int i = 0; i < list->count; ++i)
        if (!strcasecmp(list->paths[i], path))
            return i;
    return -1;
}

bool Bookmarks_Load(Bookmarks *list, const char *root) {
    list->count = 0;
    FILE *file = fopen(FILE_PATH, "r");
    if (!file && errno == ENOENT)
        file = fopen(BACKUP_PATH, "r");
    if (!file)
        return errno == ENOENT;

    char line[514];
    bool valid = true;
    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || Bookmarks_Index(list, line) >= 0)
            continue;
        if (!Bookmarks_Valid(line, root) || list->count == BOOKMARK_LIMIT) {
            valid = false;
            break;
        }
        strcpy(list->paths[list->count++], line);
    }
    bool error = ferror(file);
    return !fclose(file) && !error && valid;
}

// Stage changes before replacing the list. Wii U rename can reject an
// existing destination, so retain the previous file until the swap succeeds.
static bool save(const Bookmarks *list, int skip) {
    FILE *file = fopen(TEMP_PATH, "w");
    if (!file)
        return false;
    bool success = true;
    for (int i = 0; i < list->count; ++i) {
        if (i != skip && fprintf(file, "%s\n", list->paths[i]) < 0) {
            success = false;
            break;
        }
    }
    if (fclose(file) || !success)
        return false;
    bool backup = !rename(FILE_PATH, BACKUP_PATH);
    if (!backup && errno != ENOENT)
        return false;
    if (rename(TEMP_PATH, FILE_PATH)) {
        if (backup)
            rename(BACKUP_PATH, FILE_PATH);
        return false;
    }
    remove(BACKUP_PATH);
    return true;
}

bool Bookmarks_Add(Bookmarks *list, const char *path, const char *root) {
    if (list->count >= BOOKMARK_LIMIT || !Bookmarks_Valid(path, root) || Bookmarks_Index(list, path) >= 0)
        return false;
    strcpy(list->paths[list->count++], path);
    if (save(list, -1))
        return true;
    --list->count;
    return false;
}

bool Bookmarks_Remove(Bookmarks *list, int index) {
    if (index < 0 || index >= list->count || !save(list, index))
        return false;
    --list->count;
    if (index < list->count)
        memmove(list->paths[index], list->paths[index + 1], (list->count - index) * sizeof(list->paths[0]));
    return true;
}
