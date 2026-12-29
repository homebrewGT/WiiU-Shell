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

// Keep pixel bounds with the displayed page so highlighting needs no
// additional file reads. A tab occupies one byte and four spaces.
static bool readLine(TextReader *r, uint32_t *offset, char *line, TextSpan *span) {
    uint32_t pos = *offset, wordStart = pos;
    int length = 0, pixels = 0, wordLength = 0, wordPixels = 0;
    if (span)
        *span = (TextSpan){0};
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
                pixels = wordPixels;
            }
            break;
        }
        if (span && pos >= r->hitStart && pos < r->hitEnd) {
            if (!span->right)
                span->left = pixels;
            span->right = pixels + width;
        }
        memcpy(line + length, glyph, bytes);
        length += bytes;
        pixels += width;
        pos += consumed;
        if (c == ' ' || c == '\t') {
            wordStart = pos;
            wordLength = length;
            wordPixels = pixels;
        }
    }
    if (span && span->right > pixels)
        span->right = pixels;
    line[length] = 0;
    *offset = pos;
    return true;
}

static bool reserveRows(TextReader *r, uint64_t needed) {
    if (needed > r->capacity) {
        uint64_t capacity = needed + 256 + needed / 4;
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
    return true;
}

static bool loadPage(TextReader *r, uint32_t top) {
    if (!reserveRows(r, (uint64_t)top + r->rows + 1))
        return false;
    for (;;) {
        uint32_t pos = r->starts[top];
        int count = 0;
        while (count < r->rows && pos < r->size) {
            if (!readLine(r, &pos, r->lines[count], &r->spans[count]))
                return false;
            r->starts[top + ++count] = pos;
        }
        // Clamp the last page so the final line stays at the bottom.
        if (count < r->rows && top) {
            uint32_t missing = r->rows - count;
            top = top > missing ? top - missing : 0;
            continue;
        }
        if (top + count > r->indexed)
            r->indexed = top + count;
        r->count = count;
        r->top = top;
        r->end = pos;
        return true;
    }
}

bool Text_Scroll(TextReader *r, int delta) {
    // Keep just four bytes per visited row so scrolling back needs no rescan.
    if (delta > r->count)
        delta = r->count;
    uint32_t top = delta < 0 && -(int64_t)delta > r->top ? 0 : r->top + delta;
    if (r->end == r->size && top > r->top)
        return true;
    return loadPage(r, top);
}

// Index only the rows needed to reach a hit. Reuse offsets for earlier
// matches, including "previous" within a long log.
static FindResult showOffset(TextReader *r, uint32_t pos, uint32_t hit, uint32_t length, FindProgress progress) {
    char scratch[TEXT_LINE];
    uint32_t offset = r->starts[r->indexed];
    uint32_t lastPoll = offset;
    while (offset <= pos) {
        if (offset - lastPoll >= 4096 || !(r->indexed % 128)) {
            if (progress && !progress(offset, pos + 1, true))
                return FIND_CANCELED;
            lastPoll = offset;
        }
        if (!reserveRows(r, (uint64_t)r->indexed + 2) || !readLine(r, &offset, scratch, NULL))
            return FIND_ERROR;
        r->starts[++r->indexed] = offset;
    }
    uint32_t low = 0, high = r->indexed;
    while (high - low > 1) {
        uint32_t mid = low + (high - low) / 2;
        if (r->starts[mid] <= pos)
            low = mid;
        else
            high = mid;
    }
    r->hitStart = hit;
    r->hitEnd = hit + length;
    return loadPage(r, low) ? FIND_MATCH : FIND_ERROR;
}

FindResult Text_Seek(TextReader *r, uint32_t pos, FindProgress progress) {
    if (!r->starts || r->size <= r->starts[0])
        return FIND_NONE;
    return showOffset(r, pos < r->size ? pos : r->size - 1, 0, 0, progress);
}

FindResult Text_Reflow(TextReader *r, int rows, int width, TextWidth measure, FindProgress progress) {
    if (rows < 1 || rows > TEXT_ROWS || width < 1 || !measure || !r->starts)
        return FIND_ERROR;
    // Share the file descriptor. byteAt always seeks before refilling either buffer.
    TextReader *next = calloc(1, sizeof(*next));
    if (!next)
        return FIND_ERROR;
    next->fd = r->fd;
    next->size = r->size;
    next->end = r->starts[0];
    next->rows = rows;
    next->width = width;
    next->measure = measure;
    uint32_t anchor = r->starts[r->top];
    if (r->hitStart >= anchor && r->hitStart < r->end && r->hitEnd > r->hitStart)
        anchor = r->hitStart;
    FindResult result = FIND_ERROR;
    if (anchor == r->size)
        result = loadPage(next, 0) ? FIND_MATCH : FIND_ERROR;
    else if (reserveRows(next, 1))
        result = showOffset(next, anchor, r->hitStart, r->hitEnd - r->hitStart, progress);
    if (result == FIND_MATCH) {
        free(r->starts);
        *r = *next;
    } else
        free(next->starts);
    free(next);
    return result;
}

static unsigned char fold(unsigned char c) {
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

FindResult Text_Find(TextReader *r, const char *query, uint32_t from, bool backwards,
                     FindProgress progress, uint32_t *match) {
    size_t len = strlen(query);
    if (!len || len > 255 || len > r->size - r->starts[0])
        return FIND_NONE;
    uint32_t last = r->size - len;
    if (backwards && from > last)
        from = last;
    if (from < r->starts[0] || from > last)
        return FIND_NONE;

    // Scan the original bytes so wrapping never splits a match. A prefix
    // table lets us handle repeated and overlapping strings in linear time.
    unsigned char key[256], prefix[256] = {0};
    for (size_t i = 0; i < len; ++i)
        key[i] = fold((unsigned char)query[backwards ? len - i - 1 : i]);
    for (size_t i = 1, n = 0; i < len; ++i) {
        while (n && key[i] != key[n])
            n = prefix[n - 1];
        if (key[i] == key[n])
            ++n;
        prefix[i] = n;
    }

    uint32_t pos = backwards ? from + len - 1 : from;
    uint32_t remaining = backwards ? pos - r->starts[0] + 1 : r->size - pos;
    size_t n = 0;
    while (remaining) {
        if (progress && !progress(pos, r->size, false))
            return FIND_CANCELED;
        if (backwards && pos < r->base) {
            // Fill the buffer to the left of the cursor on reverse scans.
            uint32_t base = pos > 12288 ? pos - 12288 : 0;
            if (byteAt(r, base) < 0)
                return FIND_ERROR;
        }
        if (byteAt(r, pos) < 0)
            return FIND_ERROR;
        uint32_t available = backwards ? pos - r->base + 1 : r->buffered - (pos - r->base);
        if (available > remaining)
            available = remaining;
        remaining -= available;
        while (available--) {
            unsigned char c = fold(r->data[pos - r->base]);
            while (n && key[n] != c)
                n = prefix[n - 1];
            if (key[n] == c && ++n == len) {
                uint32_t hit = backwards ? pos : pos - (len - 1);
                FindResult result = showOffset(r, hit, hit, len, progress);
                if (result == FIND_MATCH)
                    *match = hit;
                return result;
            }
            pos = backwards ? pos - 1 : pos + 1;
        }
    }
    return FIND_NONE;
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
