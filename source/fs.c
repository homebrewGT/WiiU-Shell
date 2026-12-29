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

static int copyFile(const char *src, const char *dst, uint32_t size, void *buffer, CopyProgress progress) {
    const char *name = strrchr(src, '/');
    if (!size && progress && !progress("Copying", name ? name + 1 : src, 0, 1)) {
        errno = ECANCELED;
        return -1;
    }
    int in = open(src, O_RDONLY);
    if (in < 0)
        return -1;
    int out = open(dst, O_WRONLY | O_CREAT | O_EXCL, 0777);
    if (out < 0) {
        int error = errno;
        close(in);
        errno = error;
        return -1;
    }

    // Stop at the known size. Some Wii U drivers report EOF as an error.
    uint32_t total = 0;
    int error = 0;
    while (total < size) {
        size_t chunk = size - total;
        if (chunk > FS_COPY_CHUNK)
            chunk = FS_COPY_CHUNK;
        ssize_t bytes = read(in, buffer, chunk);
        if (bytes <= 0) {
            error = bytes < 0 ? errno : EIO;
            break;
        }
        ssize_t offset = 0;
        while (offset < bytes) {
            ssize_t n = write(out, (char *)buffer + offset, bytes - offset);
            if (n <= 0) {
                error = n < 0 ? errno : EIO;
                break;
            }
            offset += n;
        }
        if (error)
            break;
        total += bytes;
        if (progress && !progress("Copying", name ? name + 1 : src, total, size)) {
            error = ECANCELED;
            break;
        }
    }
    if (close(out) && !error)
        error = errno;
    close(in);
    if (error) {
        // O_EXCL guarantees this incomplete output was created by this copy.
        remove(dst);
        errno = error;
        return -1;
    }
    return 0;
}

// A failed folder rename can require a cross-directory copy. Keep a list
// of exactly the names created for this move, children before parents.
typedef struct Copied {
    struct Copied *next;
    uint32_t size;
    bool dir;
    char relative[];
} Copied;

typedef struct {
    size_t base;
    Copied *head;
} MovePlan;

static int remember(MovePlan *plan, const char *src, bool dir, uint32_t size) {
    if (!plan)
        return 0;
    const char *relative = src + plan->base;
    Copied *item = malloc(sizeof(*item) + strlen(relative) + 1);
    if (!item) {
        errno = ENOMEM;
        return -1;
    }
    item->dir = dir;
    item->size = size;
    strcpy(item->relative, relative);
    item->next = plan->head;
    plan->head = item;
    return 0;
}

static int verifyFile(const char *src, const char *dst, uint32_t size, char *buffer, CopyProgress progress) {
    int in = open(src, O_RDONLY);
    if (in < 0)
        return -1;
    int out = open(dst, O_RDONLY);
    if (out < 0) {
        int error = errno;
        close(in);
        errno = error;
        return -1;
    }

    int error = 0;
    uint32_t offset = 0;
    while (offset < size) {
        size_t chunk = size - offset;
        if (chunk > FS_COPY_CHUNK / 2)
            chunk = FS_COPY_CHUNK / 2;
        char *other = buffer + FS_COPY_CHUNK / 2;
        if (read(in, buffer, chunk) != (ssize_t)chunk ||
            read(out, other, chunk) != (ssize_t)chunk || memcmp(buffer, other, chunk)) {
            error = EIO;
            break;
        }
        offset += chunk;
        if (progress && !progress("Verifying", strrchr(src, '/') + 1, offset, size)) {
            error = ECANCELED;
            break;
        }
    }
    close(out);
    close(in);
    if (error)
        errno = error;
    return error ? -1 : 0;
}

int FS_CopyVerifiedFile(const char *src, const char *dst, void *buffer, CopyProgress progress) {
    struct stat before, after, output;
    if (stat(src, &before))
        return -1;
    if (!S_ISREG(before.st_mode) || (uint64_t)before.st_size > UINT32_MAX) {
        errno = EINVAL;
        return -1;
    }
    if (copyFile(src, dst, before.st_size, buffer, progress))
        return -1;
    int error = 0;
    if (stat(src, &after) || stat(dst, &output))
        error = errno;
    else if (after.st_size != before.st_size || output.st_size != before.st_size)
        error = EIO;
    else if (before.st_size && verifyFile(src, dst, before.st_size, buffer, progress))
        error = errno;
    if (!error)
        return 0;
    remove(dst);
    errno = error;
    return -1;
}

static int finishMove(const MovePlan *plan, char *src, char *dst, void *buffer, CopyProgress progress) {
    size_t base = strlen(dst);
    for (Copied *item = plan->head; item; item = item->next) {
        strcpy(src + plan->base, item->relative);
        strcpy(dst + base, item->relative);
        if (!item->size && progress && !progress("Verifying", src, 0, 1)) {
            errno = ECANCELED;
            return -1;
        }
        struct stat a, b;
        if (stat(src, &a) || stat(dst, &b))
            return -1;
        if (item->dir) {
            if (S_ISDIR(a.st_mode) && S_ISDIR(b.st_mode))
                continue;
        } else if (S_ISREG(a.st_mode) && S_ISREG(b.st_mode) &&
                   (uint32_t)a.st_size == item->size && (uint32_t)b.st_size == item->size) {
            if (verifyFile(src, dst, item->size, buffer, progress))
                return -1;
            continue;
        }
        errno = EIO;
        return -1;
    }
    // Never recursively delete a source after copying. A newly added child
    // must survive and cause rmdir to fail instead of being deleted unseen.
    if (progress && !progress("Finishing move", "Removing verified originals", 0, 1)) {
        errno = ECANCELED;
        return -1;
    }
    for (Copied *item = plan->head; item; item = item->next) {
        strcpy(src + plan->base, item->relative);
        if (item->dir ? rmdir(src) : remove(src))
            return -1;
    }
    return 0;
}

// Snapshot one level before descending, so deep trees don't exhaust the
// Wii U's directory handles. Reuse the paths to stay within the 64 KiB stack.
static int copyDirectory(char *src, char *dst, void *buffer, CopyProgress progress, MovePlan *plan) {
    if (progress && !progress("Copying folder", src, 0, 1)) {
        errno = ECANCELED;
        return -1;
    }
    if (remember(plan, src, true, 0))
        return -1;
    size_t from = strlen(src), to = strlen(dst);
    if (from + 2 > 512 || to + 2 > 512) {
        errno = ENAMETOOLONG;
        return -1;
    }
    src[from] = '/';
    src[from + 1] = 0;
    Listing children = {0};
    if (!Listing_Read(&children, src, false, -1, NULL))
        return -1;
    if (FS_MakeDir(dst)) {
        free(children.items);
        return -1;
    }
    dst[to] = '/';
    int result = 0;
    for (int i = 0; i < children.count && !result; ++i) {
        const File *entry = &children.items[i];
        size_t len = strlen(entry->name);
        if (from + len + 2 > 512 || to + len + 2 > 512) {
            errno = ENAMETOOLONG;
            result = -1;
            break;
        }
        memcpy(src + from + 1, entry->name, len + 1);
        memcpy(dst + to + 1, entry->name, len + 1);
        if (entry->isDir)
            result = copyDirectory(src, dst, buffer, progress, plan);
        else {
            result = copyFile(src, dst, entry->size, buffer, progress);
            if (!result)
                result = remember(plan, src, false, entry->size);
        }
    }
    free(children.items);
    return result;
}

int FS_CopyTree(const char *src, const char *dst, void *buffer, CopyProgress progress) {
    size_t len = strlen(src);
    if (!buffer || len >= 512 || strlen(dst) >= 512 ||
        (!strncasecmp(src, dst, len) && (!dst[len] || dst[len] == '/'))) {
        errno = EINVAL;
        return -1;
    }
    struct stat info;
    if (stat(src, &info))
        return -1;
    if (!S_ISDIR(info.st_mode)) {
        if (!S_ISREG(info.st_mode)) {
            errno = ENOTSUP;
            return -1;
        }
        if (sizeof(info.st_size) > sizeof(uint32_t) && (uint64_t)info.st_size > UINT32_MAX) {
            errno = EFBIG;
            return -1;
        }
        return copyFile(src, dst, (uint32_t)info.st_size, buffer, progress);
    }

    char from[512], to[512];
    strcpy(from, src);
    strcpy(to, dst);
    return copyDirectory(from, to, buffer, progress, NULL);
}

int FS_MoveFolder(const char *src, const char *dst, void *buffer, CopyProgress progress) {
    size_t len = strlen(src);
    if (!buffer || len >= 512 || strlen(dst) >= 512 ||
        (!strncasecmp(src, dst, len) && (!dst[len] || dst[len] == '/'))) {
        errno = EINVAL;
        return -1;
    }
    char from[512], to[512];
    strcpy(from, src);
    strcpy(to, dst);
    MovePlan plan = {.base = len};
    int result = copyDirectory(from, to, buffer, progress, &plan);
    if (!result) {
        strcpy(to, dst);
        result = finishMove(&plan, from, to, buffer, progress);
    }
    int error = errno;
    while (plan.head) {
        Copied *next = plan.head->next;
        free(plan.head);
        plan.head = next;
    }
    errno = error;
    return result;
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
