#include "text_reader.h"

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// Read ahead from the visible portion only. Leave room for a complete page
// when moving back across a buffer boundary.
static int byteAt(TextReader *r, uint32_t pos) {
    if (pos >= r->size)
        return -1;
    if (pos < r->base || pos - r->base >= r->buffered) {
        uint32_t base = pos & ~4095u;
        uint32_t count = r->size - base;
        if (count > sizeof(r->data))
            count = sizeof(r->data);
        if (lseek(r->fd, base, SEEK_SET) == (off_t)-1)
            return -1;
        ssize_t n = read(r->fd, r->data, count);
        if (n <= 0 || (uint32_t)n <= pos - base)
            return -1;
        r->base = base;
        r->buffered = n;
    }
    return r->data[pos - r->base];
}

// SDL_FontCache assumes complete UTF-8. Never hand it a partial character,
// an embedded NUL or an invalid sequence, even for a mislabelled binary file.
static int decode(TextReader *r, uint32_t pos, int first, char glyph[5]) {
    int len = first < 0x80 ? 1 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
    if (first < 32 || (first >= 0x7f && first < 0xc2) || first > 0xf4 ||
        (uint32_t)len > r->size - pos)
        goto invalid;
    glyph[0] = first;
    for (int i = 1; i < len; ++i) {
        int c = byteAt(r, pos + i);
        if (c < 0)
            return 0;
        if (c < 0x80 || c > 0xbf)
            goto invalid;
        if (i == 1 && ((first == 0xe0 && c < 0xa0) || (first == 0xed && c >= 0xa0) ||
                       (first == 0xf0 && c < 0x90) || (first == 0xf4 && c >= 0x90)))
            goto invalid;
        glyph[i] = c;
    }
    glyph[len] = 0;
    return len;
invalid:
    strcpy(glyph, "?");
    return 1;
}

static bool readLine(TextReader *r, uint32_t *offset, char *line) {
    uint32_t pos = *offset, wordStart = pos;
    int length = 0, pixels = 0, wordLength = 0;
    while (pos < r->size) {
        int c = byteAt(r, pos);
        if (c < 0)
            return false;
        if (c == '\n' || c == '\r') {
            ++pos;
            if (c == '\r' && pos < r->size && byteAt(r, pos) == '\n')
                ++pos;
            break;
        }
        char glyph[5];
        int consumed = 1, bytes = 4, width;
        if (c == '\t') {
            strcpy(glyph, "    ");
            width = 4 * r->measure(" ");
        } else {
            consumed = bytes = decode(r, pos, c, glyph);
            if (!bytes)
                return false;
            width = r->measure(glyph);
        }
        if (length && (length + bytes >= TEXT_LINE || pixels + width > r->width)) {
            if (c == ' ' || c == '\t')
                ++pos;
            else if (wordLength) {
                pos = wordStart;
                length = wordLength;
            }
            break;
        }
        memcpy(line + length, glyph, bytes);
        length += bytes;
        pixels += width;
        pos += consumed;
        if (c == ' ' || c == '\t') {
            wordStart = pos;
            wordLength = length;
        }
    }
    line[length] = 0;
    *offset = pos;
    return true;
}

bool Text_Scroll(TextReader *r, int delta) {
    // Keep just four bytes per visited row so scrolling back needs no rescan.
    if (delta > r->count)
        delta = r->count;
    uint32_t top = delta < 0 && -(int64_t)delta > r->top ? 0 : r->top + delta;
    if (r->end == r->size && top > r->top)
        return true;
    uint64_t needed = (uint64_t)top + r->rows + 1;
    if (needed > r->capacity) {
        uint64_t capacity = needed + 256;
        if (capacity > SIZE_MAX / sizeof(*r->starts))
            return false;
        uint32_t *starts = realloc(r->starts, capacity * sizeof(*starts));
        if (!starts)
            return false;
        if (!r->capacity)
            starts[0] = r->end;
        r->starts = starts;
        r->capacity = capacity;
    }
    for (;;) {
        uint32_t pos = r->starts[top];
        int count = 0;
        while (count < r->rows && pos < r->size) {
            if (!readLine(r, &pos, r->lines[count]))
                return false;
            r->starts[top + ++count] = pos;
        }
        // Clamp the last page so the final line stays at the bottom.
        if (count < r->rows && top) {
            uint32_t missing = r->rows - count;
            top = top > missing ? top - missing : 0;
            continue;
        }
        r->count = count;
        r->top = top;
        r->end = pos;
        return true;
    }
}

bool Text_Open(TextReader *r, const char *path, int rows, int width, TextWidth measure) {
    memset(r, 0, sizeof(*r));
    r->fd = -1;
    r->rows = rows;
    r->width = width;
    r->measure = measure;
    if (rows < 1 || rows > TEXT_ROWS || width < 1 || !measure)
        return false;
    r->fd = open(path, O_RDONLY);
    struct stat info;
    if (r->fd < 0 || fstat(r->fd, &info) || !S_ISREG(info.st_mode) ||
        (sizeof(info.st_size) > 4 && (uint64_t)info.st_size > UINT32_MAX))
        return false;
    r->size = (uint32_t)info.st_size;
    if (r->size >= 3 && byteAt(r, 0) == 0xef && byteAt(r, 1) == 0xbb && byteAt(r, 2) == 0xbf)
        r->end = 3;
    return Text_Scroll(r, 0);
}

void Text_Close(TextReader *r) {
    if (r->fd >= 0)
        close(r->fd);
    free(r->starts);
    r->fd = -1;
    r->starts = NULL;
}
