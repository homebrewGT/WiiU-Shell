#include <stdbool.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <strings.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "fs.h"
#include "listing.h"

int FS_MakeDir(const char *path) {
    if (!path)
        return -1;

    return mkdir(path, 0777);
}

int FS_RecursiveMakeDir(const char *dir) {
    char buf[512];
    if (!dir || !*dir || strlen(dir) >= sizeof(buf))
        return -1;
    strcpy(buf, dir);
    size_t len = strlen(buf);
    if (buf[len - 1] == '/')
        buf[len - 1] = 0;
    for (char *p = buf + 1; *p; ++p) {
        if (*p == '/') {
            *p = 0;
            FS_MakeDir(buf);
            *p = '/';
        }
    }
    return FS_MakeDir(buf);
}

bool FS_DirExists(const char *path) {
    struct stat info;
    return !stat(path, &info) && S_ISDIR(info.st_mode);
}

uint32_t FS_GetFileSize(const char *filename) {
    struct stat st;
    return stat(filename, &st) ? 0 : st.st_size;
}

static int copyFile(const char *src, const char *dst, void *buffer, CopyProgress progress) {
    int in = open(src, O_RDONLY);
    if (in < 0)
        return -1;
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (out < 0) {
        close(in);
        return -1;
    }

    uint32_t total = 0, size = FS_GetFileSize(src);
    const char *name = strrchr(src, '/');
    int result = 0;
    ssize_t bytes;
    while ((bytes = read(in, buffer, FS_COPY_CHUNK)) > 0) {
        ssize_t offset = 0;
        while (offset < bytes) {
            ssize_t n = write(out, (char *)buffer + offset, bytes - offset);
            if (n <= 0) {
                result = -1;
                break;
            }
            offset += n;
        }
        if (result)
            break;
        total += bytes;
        if (progress)
            progress("Copying", name ? name + 1 : src, total, size);
    }
    if (close(out) || bytes < 0)
        result = -1;
    close(in);
    return result;
}

// Reuse the same paths at every level. The RPX main stack is only 64 KiB.
static int copyDirectory(char *src, char *dst, void *buffer, CopyProgress progress) {
    DIR *dir = opendir(src);
    if (!dir)
        return -1;
    int result = 0;
    if (FS_MakeDir(dst) && !FS_DirExists(dst))
        result = -1;

    size_t from = strlen(src), to = strlen(dst);
    while (!result) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno && errno != ENOENT)
                result = -1;
            break;
        }
        const char *name = entry->d_name;
        if (!strcmp(name, ".") || !strcmp(name, ".."))
            continue;
        size_t len = strlen(name);
        if (from + len + 2 > 512 || to + len + 2 > 512) {
            result = -1;
            break;
        }
        src[from] = dst[to] = '/';
        memcpy(src + from + 1, name, len + 1);
        memcpy(dst + to + 1, name, len + 1);
        if (entry->d_type == DT_DIR || (entry->d_type == DT_UNKNOWN && FS_DirExists(src)))
            result = copyDirectory(src, dst, buffer, progress);
        else
            result = copyFile(src, dst, buffer, progress);
        src[from] = dst[to] = 0;
    }
    closedir(dir);
    return result;
}

int FS_CopyTree(const char *src, const char *dst, void *buffer, CopyProgress progress) {
    size_t len = strlen(src);
    if (!buffer || len >= 512 || strlen(dst) >= 512 ||
        (!strncasecmp(src, dst, len) && (!dst[len] || dst[len] == '/')))
        return -1;
    if (!FS_DirExists(src))
        return copyFile(src, dst, buffer, progress);

    char from[512], to[512];
    strcpy(from, src);
    strcpy(to, dst);
    return copyDirectory(from, to, buffer, progress);
}

static int removeDirectory(char *path) {
    size_t base = strlen(path);
    if (base + 2 > 512)
        return -1;
    path[base] = '/';
    path[base + 1] = 0;

    // Snapshot children before removing them to keep iteration valid.
    Listing children = {0};
    int result = Listing_Read(&children, path, false, -1, NULL) ? 0 : -1;
    for (int i = 0; i < children.count && !result; ++i) {
        File *item = &children.items[i];
        size_t len = strlen(item->name);
        if (base + len + 2 > 512 || strpbrk(item->name, "/\\:")) {
            result = -1;
            break;
        }
        memcpy(path + base + 1, item->name, len + 1);
        result = item->isDir ? removeDirectory(path) : remove(path);
    }
    path[base] = 0;
    free(children.items);
    return result ? result : rmdir(path);
}

int FS_RemoveTree(const char *path) {
    const char *slash = strrchr(path, '/');
    const char *name = slash ? slash + 1 : path;
    if (!*name || !strcmp(name, ".") || !strcmp(name, "..") || strlen(path) >= 512)
        return -1;
    if (!FS_DirExists(path))
        return remove(path);
    char work[512];
    strcpy(work, path);
    return removeDirectory(work);
}
