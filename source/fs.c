#include <stdbool.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <strings.h>
#include <time.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "fs.h"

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

int FS_CopyTree(const char *src, const char *dst, void *buffer, CopyProgress progress) {
    size_t len = strlen(src);
    if (!strncasecmp(src, dst, len) && (!dst[len] || dst[len] == '/'))
        return -1;
    if (!FS_DirExists(src))
        return copyFile(src, dst, buffer, progress);

    DIR *dir = opendir(src);
    if (!dir)
        return -1;
    int result = 0;
    if (FS_MakeDir(dst) && !FS_DirExists(dst))
        result = -1;

    struct dirent *entry;
    while (!result && (entry = readdir(dir))) {
        const char *name = entry->d_name;
        if (!strcmp(name, ".") || !strcmp(name, ".."))
            continue;
        char from[512], to[512];
        if (snprintf(from, sizeof(from), "%s/%s", src, name) >= (int)sizeof(from) ||
            snprintf(to, sizeof(to), "%s/%s", dst, name) >= (int)sizeof(to)) {
            result = -1;
            break;
        }
        result = entry->d_type == DT_REG ? copyFile(from, to, buffer, progress)
                                        : FS_CopyTree(from, to, buffer, progress);
    }
    closedir(dir);
    return result;
}
