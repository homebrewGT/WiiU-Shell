#include "tree_scan.h"
#include "listing.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

typedef struct PendingDir {
    struct PendingDir *next;
    char path[];
} PendingDir;

// Keep just one directory open even on deeply nested SD cards.
static void enqueue(TreeScan *scan, const char *path) {
    size_t len = strlen(path);
    if (!len || len + (path[len - 1] != '/') >= sizeof(scan->current)) {
        ++scan->skipped;
        return;
    }
    PendingDir *node = malloc(sizeof(*node) + len + 2);
    if (!node) {
        ++scan->skipped;
        return;
    }
    memcpy(node->path, path, len);
    if (path[len - 1] != '/')
        node->path[len++] = '/';
    node->path[len] = 0;
    node->next = scan->pending;
    scan->pending = node;
}

void Tree_Start(TreeScan *scan, const char *path, const char *query) {
    *scan = (TreeScan){.query = query};
    enqueue(scan, path);
    scan->running = scan->pending != NULL;
}

static bool matches(const char *name, const char *query) {
    size_t len = strlen(query);
    for (; *name; ++name)
        if (!strncasecmp(name, query, len))
            return true;
    return false;
}

static void addHit(TreeScan *scan, const char *path, bool isDir) {
    if (scan->count == SEARCH_LIMIT) {
        scan->limited = true;
        scan->running = false;
        return;
    }
    if (scan->count == scan->capacity) {
        int capacity = scan->capacity ? scan->capacity * 2 : 32;
        SearchHit *hits = realloc(scan->hits, capacity * sizeof(*hits));
        if (!hits)
            goto fail;
        scan->hits = hits;
        scan->capacity = capacity;
    }
    char *copy = strdup(path);
    if (!copy)
        goto fail;
    scan->hits[scan->count++] = (SearchHit){copy, isDir};
    return;

fail:
    ++scan->skipped;
    scan->running = false;
}

void Tree_Step(TreeScan *scan) {
    if (!scan->running)
        return;
    if (!scan->dir) {
        PendingDir *node = scan->pending;
        scan->pending = node->next;
        strcpy(scan->current, node->path);
        free(node);
        scan->dir = opendir(scan->current);
        if (!scan->dir) {
            ++scan->skipped;
            scan->running = scan->pending != NULL;
        }
        return;
    }

    errno = 0;
    struct dirent *entry = readdir(scan->dir);
    if (!entry) {
        int error = errno;
#ifdef _DIRENT_HAVE_D_STAT
        // WUT returns ENOENT at the end of a directory.
        if (error == ENOENT)
            error = 0;
#endif
        if (closedir(scan->dir) || error)
            ++scan->skipped;
        scan->dir = NULL;
        scan->running = scan->pending != NULL;
        return;
    }
    const char *name = entry->d_name;
    if (!strcmp(name, ".") || !strcmp(name, ".."))
        return;

    char path[512];
    if (!Listing_MakePath(path, scan->current, name)) {
        ++scan->skipped;
        return;
    }
    if (scan->ignore && !strcasecmp(path, scan->ignore))
        return;
#ifdef _DIRENT_HAVE_D_STAT
    const struct stat *info = &entry->d_stat;
#else
    struct stat data;
    if (lstat(path, &data)) {
        ++scan->skipped;
        return;
    }
    const struct stat *info = &data;
#endif
    bool isDir = S_ISDIR(info->st_mode);
    if (isDir) {
        if (scan->onDir)
            scan->onDir(scan->dirContext, path, info->st_mtime);
        ++scan->folders;
        enqueue(scan, path);
    } else if (S_ISREG(info->st_mode)) {
        ++scan->files;
#ifdef __WIIU__
        // FAT32 file sizes use the full unsigned 32-bit range.
        uint64_t bytes = (uint32_t)info->st_size;
#else
        uint64_t bytes = info->st_size;
#endif
        scan->bytes += bytes;
        if (scan->onFile)
            scan->onFile(scan->context, path, bytes);
    } else {
        // Do not follow links out of the selected tree or into cycles.
        ++scan->skipped;
        return;
    }
    if (scan->query && matches(name, scan->query))
        addHit(scan, path, isDir);
}

void Tree_Free(TreeScan *scan) {
    if (scan->dir)
        closedir(scan->dir);
    while (scan->pending) {
        PendingDir *next = scan->pending->next;
        free(scan->pending);
        scan->pending = next;
    }
    for (int i = 0; i < scan->count; ++i)
        free(scan->hits[i].path);
    free(scan->hits);
    *scan = (TreeScan){0};
}
