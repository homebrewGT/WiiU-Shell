#include "usage_cache.h"
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include "storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

// The index is private to this build's architecture. Limit disk and heap
// use even if a card contains millions of entries or a damaged index.
#define INDEX "wiiu/WiiU-Shell/usage.idx"
#ifdef __WIIU__
#define VOLUME "/vol/external01/"
#else
#define VOLUME ""
#endif
#define LIMIT (1024u * 1024)
#define VERSION 0x57555301u

typedef struct {
    uint32_t version, checksum, files, count, top, invalidated;
    uint64_t bytes, available, capacity;
    char root[512];
} Header;

static bool dirty;

void UsageCache_Invalidate(void) {
    // Keep the old totals for the comparison after a successful refresh.
    if (dirty)
        return;
    dirty = true;
    FILE *f = fopen(INDEX, "r+b");
    if (f) {
        uint32_t version;
        if (fread(&version, sizeof(version), 1, f) == 1 && version == VERSION &&
            !fseek(f, offsetof(Header, invalidated), SEEK_SET))
            fputc(1, f);
        fclose(f);
    }
}

static uint32_t checksum(const unsigned char *p, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) {
        if (i >= offsetof(Header, checksum) && i < offsetof(Header, files))
            continue;
        if (i >= offsetof(Header, invalidated) && i < offsetof(Header, bytes))
            continue;
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

static int nameOrder(const void *a, const void *b) {
    const UsageItem *x = a, *y = b;
    return strcmp(x->entry->name, y->entry->name);
}

static bool append(UsageCache *c, const void *data, size_t n) {
    if (c->disabled || n > LIMIT - c->length)
        return false;
    if (c->length + n > c->capacity) {
        size_t size = (c->length + n + 8191) & ~(size_t)8191;
        unsigned char *p = realloc(c->data, size);
        if (!p)
            return false;
        c->data = p;
        c->capacity = size;
    }
    memcpy(c->data + c->length, data, n);
    c->length += n;
    return true;
}

static void remember(void *context, const char *path, int64_t modified) {
    UsageCache *c = context;
    // Replacing the index itself changes the app directory timestamp.
    if (!strcasecmp(path, VOLUME "wiiu/WiiU-Shell"))
        return;
    if (modified < 0 || !append(c, &modified, sizeof(modified)) ||
        !append(c, path, strlen(path) + 1))
        c->disabled = true;
}

static void restart(UsageCache *c, UsageScan *s) {
    c->checking = false;
    c->length = 0;
    s->bytes = s->files = s->top = s->index = 0;
    for (int i = 0; i < s->count; ++i)
        s->items[i].bytes = 0;
    Header h = {.version = VERSION};
    strcpy(h.root, s->root);
    c->disabled = !append(c, &h, sizeof(h));
    s->onDir = remember;
    s->dirContext = c;
}

static bool readIndex(UsageCache *c) {
    FILE *f = fopen(INDEX, "rb");
    if (!f)
        return false;
    struct stat st;
    bool ok = !fstat(fileno(f), &st) && S_ISREG(st.st_mode) &&
              (uint64_t)st.st_size >= sizeof(Header) && (uint64_t)st.st_size <= LIMIT;
    if (ok) {
        c->length = c->capacity = st.st_size;
        c->data = malloc(c->length);
        if (!c->data)
            c->length = c->capacity = 0;
        ok = c->data && fread(c->data, 1, c->length, f) == c->length;
    }
    fclose(f);
    return ok;
}

static bool inside(const char *path, const char *root) {
    return strchr(path, '/') && !strncmp(path, root, strlen(root)) && path[strlen(root)] &&
           !strpbrk(path, "\\:\r\n") && !strstr(path, "/../") && !strstr(path, "/./") &&
           !strstr(path, "//") && strcmp(strrchr(path, '/') + 1, "..");
}

// Layout: header, directory stamps, top files, then one size and name per
// browser row in name order. A footer gives the offset of the top files.
static bool load(UsageCache *c, UsageScan *s, bool force) {
    if (!readIndex(c))
        return false;
    Header h;
    memcpy(&h, c->data, sizeof(h));
    if (h.version != VERSION || h.checksum != checksum(c->data, c->length) ||
        !memchr(h.root, 0, sizeof(h.root)) || strcmp(h.root, s->root))
        return false;
    c->previous = true;
    c->previousBytes = h.bytes;
    c->previousFiles = h.files;
    if (dirty || force || h.invalidated || h.count != (unsigned)s->count || h.top > USAGE_TOP ||
        h.top > h.files || (!h.count && h.top) || c->length < sizeof(h) + sizeof(uint32_t))
        return false;
    uint64_t available, capacity;
    if (h.available != UINT64_MAX && (!Storage_Query(&available, &capacity) ||
        available != h.available || capacity != h.capacity))
        return false;
    uint32_t end;
    size_t limit = c->length - sizeof(end);
    memcpy(&end, c->data + limit, sizeof(end));
    if (end < sizeof(h) || end > limit || h.top * sizeof(UsageFile) > limit - end)
        return false;
    size_t pos = end;
    for (unsigned i = 0; i < h.top; ++i) {
        UsageFile *file = s->largest + i;
        memcpy(file, c->data + pos, sizeof(*file));
        if (!memchr(file->path, 0, sizeof(file->path)) || !inside(file->path, s->root) ||
            file->bytes > h.bytes)
            return false;
        pos += sizeof(*file);
    }
    uint64_t sum = 0;
    for (int i = 0; i < s->count; ++i) {
        UsageItem *item = s->items + i;
        size_t len = strlen(item->entry->name) + 1;
        if (limit - pos < 9 + len || c->data[pos + 8] != item->entry->isDir ||
            memcmp(c->data + pos + 9, item->entry->name, len))
            return false;
        memcpy(&item->bytes, c->data + pos, 8);
        if ((!item->entry->isDir && item->entry->size != item->bytes) || item->bytes > h.bytes - sum)
            return false;
        sum += item->bytes;
        pos += 9 + len;
    }
    if (pos != limit || sum != h.bytes)
        return false;
    c->cursor = sizeof(h);
    c->length = end;
    s->bytes = h.bytes;
    s->files = h.files;
    s->top = h.top;
    return true;
}

void UsageCache_Begin(UsageCache *c, UsageScan *s, bool force) {
    *c = (UsageCache){0};
    s->ignore = VOLUME INDEX;
    for (int i = 0; i < s->count; ++i) {
        char path[512];
        if (Listing_MakePath(path, s->root, s->items[i].entry->name) && !strcasecmp(path, s->ignore)) {
            s->items[i] = s->items[--s->count];
            break;
        }
    }
    if (s->count)
        qsort(s->items, s->count, sizeof(*s->items), nameOrder);
    if (load(c, s, force))
        c->checking = true;
    else
        restart(c, s);
}

// At most one SD stat per step. Keep the main loop responsive to B.
void UsageCache_Step(UsageCache *c, UsageScan *s) {
    struct stat st;
    if (!c->checking)
        return;
    if (c->cursor < c->length) {
        int64_t stamp;
        if (c->length - c->cursor <= sizeof(stamp))
            goto changed;
        memcpy(&stamp, c->data + c->cursor, sizeof(stamp));
        c->cursor += sizeof(stamp);
        const char *path = (char *)c->data + c->cursor;
        size_t n = strnlen(path, c->length - c->cursor);
        if (n == c->length - c->cursor || n >= 512 || !inside(path, s->root) ||
            stat(path, &st) || !S_ISDIR(st.st_mode) || st.st_mtime != stamp)
            goto changed;
        c->cursor += n + 1;
    } else if (c->checkedTop < s->top) {
        UsageFile *f = &s->largest[c->checkedTop++];
        if (stat(f->path, &st) || !S_ISREG(st.st_mode) || (uint32_t)st.st_size != f->bytes)
            goto changed;
    } else {
        c->checking = false;
        c->cached = true;
        s->index = s->count;
        Usage_Sort(s);
    }
    return;
changed:
    restart(c, s);
}

bool UsageCache_Save(UsageCache *c, UsageScan *s) {
    if (c->disabled || c->checking || c->cached || s->skipped || s->index != s->count)
        return false;
    uint32_t end = c->length;
    for (int i = 0; i < s->top; ++i) {
        UsageFile f = {.bytes = s->largest[i].bytes};
        strcpy(f.path, s->largest[i].path);
        if (!append(c, &f, sizeof(f)))
            return false;
    }
    if (s->count)
        qsort(s->items, s->count, sizeof(*s->items), nameOrder);
    bool ok = true;
    for (int i = 0; i < s->count && ok; ++i) {
        const UsageItem *item = s->items + i;
        unsigned char dir = item->entry->isDir;
        ok = append(c, &item->bytes, 8) && append(c, &dir, 1) &&
             append(c, item->entry->name, strlen(item->entry->name) + 1);
    }
    if (s->count)
        Usage_Sort(s);
    if (!ok || !append(c, &end, sizeof(end)))
        return false;
    Header h;
    memcpy(&h, c->data, sizeof(h));
    h.count = s->count;
    h.top = s->top;
    h.files = s->files;
    h.bytes = s->bytes;
    h.available = UINT64_MAX;
    memcpy(c->data, &h, sizeof(h));
    h.checksum = checksum(c->data, c->length);
    memcpy(c->data, &h, sizeof(h));
    int fd = open(INDEX ".tmp", O_CREAT | O_EXCL | O_WRONLY, 0666);
    if (fd < 0)
        return false;
    FILE *f = fdopen(fd, "wb");
    if (!f) {
        close(fd);
        remove(INDEX ".tmp");
        return false;
    }
    ok = fwrite(c->data, 1, c->length, f) == c->length;
    if (fclose(f) || !ok) {
        remove(INDEX ".tmp");
        return false;
    }
    // WUT may refuse rename over an existing path. Keep the previous
    // complete result until the new one is in place.
    bool backup = false;
    f = fopen(INDEX, "rb");
    if (f) {
        uint32_t version;
        bool ours = fread(&version, sizeof(version), 1, f) == 1 && version == VERSION;
        fclose(f);
        if (!ours || !access(INDEX ".old", F_OK) || rename(INDEX, INDEX ".old")) {
            remove(INDEX ".tmp");
            return false;
        }
        backup = true;
    }
    if (rename(INDEX ".tmp", INDEX)) {
        if (backup)
            rename(INDEX ".old", INDEX);
        remove(INDEX ".tmp");
        return false;
    }
    if (backup)
        remove(INDEX ".old");
    dirty = false;
    // Measure after installing the snapshot so it doesn't invalidate itself.
    if (Storage_Query(&h.available, &h.capacity)) {
        memcpy(c->data, &h, sizeof(h));
        h.checksum = checksum(c->data, c->length);
        f = fopen(INDEX, "r+b");
        if (!f)
            return false;
        ok = fwrite(&h, 1, sizeof(h), f) == sizeof(h);
        if (fclose(f) || !ok)
            return false;
    }
    return true;
}

void UsageCache_Close(UsageCache *c) {
    free(c->data);
    *c = (UsageCache){0};
}
