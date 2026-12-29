#include "listing.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

bool Listing_MakePath(char out[512], const char *dir, const char *name) {
    size_t base = strlen(dir), len = strlen(name);
    // Leave room for a trailing slash on folders and the terminator.
    if (base + len > 510 || !len || len >= sizeof(((File *)0)->name) ||
        !strcmp(name, ".") || !strcmp(name, "..") || strpbrk(name, "/\\:"))
        return false;

    memcpy(out, dir, base);
    memcpy(out + base, name, len + 1);
    return true;
}

static FileKind classify(const char *name) {
    static const struct {
        const char *ext;
        FileKind kind;
    } types[] = {
        {"nro", FILE_APP}, {"elf", FILE_APP}, {"bin", FILE_APP}, {"rpx", FILE_APP}, {"wuhb", FILE_APP},
        {"zip", FILE_ZIP}, {"tar", FILE_ARCHIVE}, {"lz4", FILE_ARCHIVE},
        {"mp3", FILE_AUDIO}, {"ogg", FILE_AUDIO}, {"wav", FILE_AUDIO}, {"mod", FILE_AUDIO},
        {"flac", FILE_AUDIO}, {"midi", FILE_AUDIO}, {"mid", FILE_AUDIO},
        {"png", FILE_IMAGE}, {"jpg", FILE_IMAGE}, {"jpeg", FILE_IMAGE}, {"bmp", FILE_IMAGE}, {"gif", FILE_IMAGE},
        {"txt", FILE_TEXT}, {"lua", FILE_TEXT}, {"cfg", FILE_TEXT},
        {"c", FILE_TEXT}, {"h", FILE_TEXT}, {"cpp", FILE_TEXT}, {"hpp", FILE_TEXT},
        {"cc", FILE_TEXT}, {"cxx", FILE_TEXT}, {"hxx", FILE_TEXT}, {"asm", FILE_TEXT},
        {"s", FILE_TEXT}, {"py", FILE_TEXT}, {"js", FILE_TEXT}, {"css", FILE_TEXT},
        {"html", FILE_TEXT}, {"sh", FILE_TEXT}, {"toml", FILE_TEXT},
        {"xml", FILE_TEXT}, {"json", FILE_TEXT}, {"log", FILE_TEXT},
        {"ini", FILE_TEXT}, {"conf", FILE_TEXT}, {"md", FILE_TEXT},
        {"yaml", FILE_TEXT}, {"yml", FILE_TEXT}, {"csv", FILE_TEXT}
    };
    const char *dot = strrchr(name, '.');
    if (dot && dot != name)
        for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); ++i)
            if (!strcasecmp(dot + 1, types[i].ext))
                return types[i].kind;
    return FILE_GENERIC;
}

static int compare(const File *a, const File *b, int sort) {
    if (a->isDir != b->isDir)
        return b->isDir - a->isDir;
    if (sort >= 2 && a->size != b->size)
        return (a->size > b->size) == (sort == 2) ? -1 : 1;
    return sort == 1 ? strcasecmp(b->name, a->name) : strcasecmp(a->name, b->name);
}

static int byName(const void *a, const void *b) { return compare(a, b, 0); }
static int byNameDesc(const void *a, const void *b) { return compare(a, b, 1); }
static int byLargest(const void *a, const void *b) { return compare(a, b, 2); }
static int bySmallest(const void *a, const void *b) { return compare(a, b, 3); }

void Listing_Sort(Listing *list, int sort) {
    static int (*const orders[])(const void *, const void *) = {byName, byNameDesc, byLargest, bySmallest};
    if (list->count < 2)
        return;
    int first = !strcmp(list->items[0].name, "..");
    qsort(list->items + first, list->count - first, sizeof(File), orders[sort >= 0 && sort < 4 ? sort : 0]);
}

bool Listing_Read(Listing *out, const char *path, bool parent, int sort, bool (*progress)(int)) {
    DIR *dir = opendir(path);
    if (!dir)
        return false;
    size_t capacity = 32;
    Listing next = {.items = malloc(capacity * sizeof(File))};
    if (!next.items)
        goto fail;
    if (parent)
        next.items[next.count++] = (File){.name = "..", .isDir = true};

    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
#ifdef _DIRENT_HAVE_D_STAT
            // WUT maps FS_ERROR_END_OF_DIR to ENOENT.
            if (errno == ENOENT)
                break;
#endif
            if (errno)
                goto fail;
            break;
        }
        const char *name = entry->d_name;
        if (!*name || !strcmp(name, ".") || !strcmp(name, ".."))
            continue;
        if (strlen(name) >= sizeof(next.items->name)) {
            errno = ENAMETOOLONG;
            goto fail;
        }

        if ((size_t)next.count == capacity) {
            if (capacity > SIZE_MAX / (2 * sizeof(File)))
                goto fail;
            capacity *= 2;
            File *items = realloc(next.items, capacity * sizeof(File));
            if (!items)
                goto fail;
            next.items = items;
        }

#ifdef _DIRENT_HAVE_D_STAT
        // devkitPPC returns the full metadata with each directory entry.
        const struct stat *info = &entry->d_stat;
#else
        char full[512];
        struct stat metadata;
        if (!Listing_MakePath(full, path, name)) {
            if (sort < 0) {
                errno = ENAMETOOLONG;
                goto fail;
            }
            continue;
        }
        if (lstat(full, &metadata)) {
            if (sort < 0)
                goto fail;
            continue;
        }
        const struct stat *info = &metadata;
#endif
        if (sort < 0 && !S_ISDIR(info->st_mode) && !S_ISREG(info->st_mode)) {
            errno = ENOTSUP;
            goto fail;
        }
        if (sort < 0 && sizeof(info->st_size) > sizeof(uint32_t) &&
            S_ISREG(info->st_mode) && (uint64_t)info->st_size > UINT32_MAX) {
            errno = EFBIG;
            goto fail;
        }
        File *file = &next.items[next.count++];
        strcpy(file->name, name);
        file->isDir = S_ISDIR(info->st_mode);
        file->size = file->isDir ? 0 : info->st_size;
        file->kind = file->isDir || sort < 0 ? FILE_GENERIC : classify(name);
        if (progress && !progress(next.count - parent))
            goto fail;
    }
    if (closedir(dir)) {
        free(next.items);
        return false;
    }

    if (sort >= 0)
        Listing_Sort(&next, sort);
    free(out->items);
    *out = next;
    return true;

fail: {
    int error = errno ? errno : EIO;
    closedir(dir);
    free(next.items);
    errno = error;
    return false;
}
}

int Listing_Next(const Listing *list, int current, FileKind kind, bool forward) {
    for (int i = 0; i < list->count; ++i) {
        current += forward ? 1 : -1;
        if (current < 0)
            current = list->count - 1;
        else if (current >= list->count)
            current = 0;
        if (list->items[current].kind == kind)
            return current;
    }
    return -1;
}
