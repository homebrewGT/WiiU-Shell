#include "editor.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct EditChange {
    uint32_t at, removed, added, before, after;
    char bytes[];
};

static bool continuation(unsigned char c) {
    return (c & 0xc0) == 0x80;
}

// Invalid input is viewable in the reader, but must never be rewritten
// using its display substitutions.
static bool valid(const char *bytes, size_t n) {
    const unsigned char *s = (const unsigned char *)bytes;
    for (size_t i = 0; i < n; ) {
        unsigned c = s[i++];
        if (c < 128) {
            if ((c < 32 && c != '\t' && c != '\r' && c != '\n') || c == 127)
                return false;
            continue;
        }
        if (c < 0xc2 || c > 0xf4)
            return false;
        unsigned more = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        if (i + more > n || (c == 0xe0 && s[i] < 0xa0) || (c == 0xed && s[i] >= 0xa0) ||
            (c == 0xf0 && s[i] < 0x90) || (c == 0xf4 && s[i] >= 0x90))
            return false;
        while (more--)
            if (!continuation(s[i++]))
                return false;
    }
    return true;
}

static bool boundary(const Editor *d, uint32_t pos) {
    return pos >= d->bom && pos <= d->length && !continuation(d->data[pos]) &&
           !(pos && d->data[pos-1] == '\r' && d->data[pos] == '\n');
}

void Editor_Seek(Editor *d, uint32_t pos) {
    if (pos > d->length)
        pos = d->length;
    if (pos < d->bom)
        pos = d->bom;
    while (pos > d->bom && !boundary(d, pos))
        --pos;
    d->cursor = pos;
}

static bool reserve(Editor *d, uint32_t n) {
    if (n <= d->capacity)
        return true;
    uint32_t *next = realloc(d->starts, (n + 64) * sizeof(*next));
    if (!next)
        return false;
    d->starts = next;
    d->capacity = n + 64;
    return true;
}

static uint32_t breaks(const char *s, uint32_t n) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < n; ++i)
        count += s[i] == '\n' || s[i] == '\r';
    return count;
}

static void indexLines(Editor *d) {
    d->starts[0] = d->bom;
    d->lines = 1;
    d->mixed = false;
    d->eol = NULL;
    for (uint32_t i = d->bom; i < d->length; ++i) {
        const char *ending;
        if (d->data[i] == '\r') {
            ending = d->data[i+1] == '\n' ? "\r\n" : "\r";
            i += ending[1] != 0;
        } else if (d->data[i] == '\n')
            ending = "\n";
        else
            continue;
        if (!d->eol)
            d->eol = ending;
        else if (strcmp(d->eol, ending))
            d->mixed = true;
        d->starts[d->lines++] = i + 1;
    }
    if (!d->eol)
        d->eol = "\n";
    d->dirty = d->creating || d->length != d->originalLength ||
               memcmp(d->data, d->original, d->length) != 0;
}

uint32_t Editor_Line(const Editor *d) {
    uint32_t lo = 0, hi = d->lines;
    while (hi - lo > 1) {
        uint32_t mid = (lo + hi) / 2;
        if (d->starts[mid] <= d->cursor)
            lo = mid;
        else
            hi = mid;
    }
    return lo;
}

uint32_t Editor_End(const Editor *d, uint32_t line) {
    if (line + 1 == d->lines)
        return d->length;
    uint32_t end = d->starts[line+1] - 1;
    if (end > d->starts[line] && d->data[end] == '\n' && d->data[end-1] == '\r')
        --end;
    return end;
}

static int readBytes(int fd, char *out, size_t n) {
    while (n) {
        ssize_t got = read(fd, out, n);
        if (got <= 0)
            return got ? errno : EIO;
        out += got;
        n -= got;
    }
    return 0;
}

int Editor_Open(Editor *d, const char *path) {
    *d = (Editor){.creating = !path};
    int fd = -1, error = 0;
    if (path) {
        fd = open(path, O_RDONLY);
        if (fd < 0)
            return errno;
        struct stat st;
        if (fstat(fd, &st))
            error = errno;
        else if (!S_ISREG(st.st_mode) || (uint64_t)st.st_size > EDIT_LIMIT)
            error = EFBIG;
        else
            d->length = st.st_size;
    }
    if (!error) {
        d->data = malloc(d->length + 1);
        d->original = malloc(d->length + 1);
        if (!d->data || !d->original)
            error = ENOMEM;
        else if (path)
            error = readBytes(fd, d->data, d->length);
    }
    if (fd >= 0)
        close(fd);
    if (!error && !valid(d->data, d->length))
        error = EILSEQ;
    if (!error && !reserve(d, 1 + breaks(d->data, d->length)))
        error = ENOMEM;
    if (error) {
        Editor_Close(d);
        return error;
    }
    d->data[d->length] = 0;
    if (d->length >= 3 && !memcmp(d->data, "\xef\xbb\xbf", 3))
        d->bom = d->cursor = 3;
    d->originalLength = d->length;
    memcpy(d->original, d->data, d->length + 1);
    indexLines(d);
    return 0;
}

void Editor_Close(Editor *d) {
    free(d->data);
    free(d->original);
    free(d->starts);
    for (unsigned i = 0; i < d->count; ++i)
        free(d->history[i]);
    *d = (Editor){0};
}

// Limit the keyboard to a UTF-8-safe section of one physical line. Keep
// indentation, trailing whitespace and literal tabs out of the input field.
void Editor_Range(const Editor *d, uint32_t *from, uint32_t *to) {
    uint32_t line = Editor_Line(d);
    uint32_t a = d->starts[line], b = Editor_End(d, line);
    while (a < b && (d->data[a] == ' ' || d->data[a] == '\t'))
        ++a;
    uint32_t pos = d->cursor < a ? a : d->cursor;
    uint32_t left = pos, right = pos;
    while (left > a && d->data[left - 1] != '\t')
        --left;
    while (right < b && d->data[right] != '\t')
        ++right;
    while (right > left && d->data[right - 1] == ' ')
        --right;
    if (right - left > 120) {
        if (pos > right)
            pos = right;
        if (pos > left + 60)
            left = pos - 60;
        while (continuation(d->data[left]))
            ++left;
        if (right > left + 120) {
            right = left + 120;
            while (continuation(d->data[right]))
                --right;
        }
    }
    *from = left;
    *to = right;
}

static int apply(Editor *d, const EditChange *change, bool undo) {
    uint32_t at = change->at;
    uint32_t old = undo ? change->added : change->removed;
    uint32_t added = undo ? change->removed : change->added;
    const char *text = change->bytes + (undo ? 0 : change->removed);
    uint32_t length = d->length - old + added;
    if (!reserve(d, d->lines + breaks(text, added) + 1))
        return ENOMEM;
    if (length > d->length) {
        char *next = realloc(d->data, length + 1);
        if (!next)
            return ENOMEM;
        d->data = next;
    }
    memmove(d->data + at + added, d->data + at + old, d->length - at - old + 1);
    memcpy(d->data + at, text, added);
    d->length = length;
    indexLines(d);
    Editor_Seek(d, undo ? change->before : change->after);
    return 0;
}

static void drop(Editor *d, unsigned i) {
    EditChange *c = d->history[i];
    d->historyBytes -= c->removed + c->added;
    free(c);
    --d->count;
    memmove(d->history + i, d->history + i + 1, (d->count - i) * sizeof(*d->history));
}

static int replace(Editor *d, uint32_t a, uint32_t b, const char *text, size_t n, uint32_t cursor) {
    if (b < a || !boundary(d, a) || !boundary(d, b))
        return EINVAL;
    if (n > EDIT_LIMIT - (d->length - (b - a)))
        return EFBIG;
    if (n == b - a && !memcmp(d->data + a, text, n))
        return 0;
    if (!valid(text, n))
        return EILSEQ;
    EditChange *change = malloc(sizeof(*change) + b - a + n);
    if (!change)
        return ENOMEM;
    *change = (EditChange){a, b - a, n, d->cursor, cursor};
    memcpy(change->bytes, d->data + a, b - a);
    memcpy(change->bytes + b - a, text, n);
    int error = apply(d, change, false);
    if (error) {
        free(change);
        return error;
    }
    while (d->count > d->applied)
        drop(d, d->count - 1);
    while (d->count && (d->count == EDIT_HISTORY || d->historyBytes + n + b - a > EDIT_LIMIT))
        drop(d, 0);
    d->history[d->count++] = change;
    d->applied = d->count;
    d->historyBytes += b - a + n;
    return 0;
}

int Editor_Replace(Editor *d, uint32_t from, uint32_t to, const char *text) {
    size_t n = strlen(text);
    return replace(d, from, to, text, n, from + n);
}

bool Editor_Undo(Editor *d, bool redo) {
    if (redo ? d->applied == d->count : !d->applied)
        return false;
    if (apply(d, d->history[redo ? d->applied : d->applied - 1], !redo))
        return false;
    d->applied += redo ? 1 : -1;
    return true;
}

int Editor_Command(Editor *d, EditAction action) {
    uint32_t line = Editor_Line(d);
    uint32_t start = d->starts[line], end = Editor_End(d, line);
    uint32_t next = line + 1 < d->lines ? d->starts[line+1] : end;
    uint32_t indent = start;
    while (indent < end && (d->data[indent] == ' ' || d->data[indent] == '\t'))
        ++indent;
    uint32_t pos = d->cursor;
    switch (action) {
        case EDIT_BACKSPACE:
            if (pos <= d->bom)
                return 0;
            --pos;
            while (!boundary(d, pos))
                --pos;
            return Editor_Replace(d, pos, d->cursor, "");
        case EDIT_JOIN:
            return Editor_Replace(d, end, next, "");
        case EDIT_TAB:
            return Editor_Replace(d, pos, pos, "\t");
        case EDIT_INDENT:
            return replace(d, start, start, "    ", 4, pos + 4);
        case EDIT_OUTDENT: {
            uint32_t n = 0;
            if (d->data[start] == '\t')
                n = 1;
            else
                while (n < 4 && d->data[start+n] == ' ')
                    ++n;
            return replace(d, start, start + n, "", 0, pos < start + n ? start : pos - n);
        }
        case EDIT_DELETE:
            if (end == next && line)
                start = Editor_End(d, line-1);
            return Editor_Replace(d, start, next, "");
        case EDIT_ABOVE: case EDIT_BELOW: case EDIT_SPLIT: case EDIT_DUPLICATE:
            break;
        default: return EINVAL;
    }
    // Use this line's terminator, or its predecessor at EOF. New files use LF.
    uint32_t eolStart = end, eolEnd = next;
    if (end == next && line) {
        eolStart = Editor_End(d, line - 1);
        eolEnd = start;
    }
    const char *eol = eolStart < eolEnd ? d->data + eolStart : d->eol;
    uint32_t sep = eolStart < eolEnd ? eolEnd - eolStart : strlen(eol);
    uint32_t len = (action == EDIT_DUPLICATE ? end : indent) - start;
    if (action == EDIT_SPLIT && pos < indent)
        len = pos - start;
    char *insert = malloc(len + sep);
    if (!insert)
        return ENOMEM;
    bool above = action == EDIT_ABOVE;
    memcpy(insert + (above ? 0 : sep), d->data + start, len);
    memcpy(insert + (above ? len : 0), eol, sep);
    uint32_t at = above ? start : action == EDIT_SPLIT ? pos : end;
    int error = replace(d, at, at, insert, len + sep, at + len + (above ? 0 : sep));
    free(insert);
    return error;
}

static int checkFile(const char *path, const char *expected, uint32_t length, int mismatch) {
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return errno == ENOENT ? mismatch : errno;
    struct stat st;
    int error = 0;
    if (fstat(fd, &st))
        error = errno;
    else if (!S_ISREG(st.st_mode) || (uint64_t)st.st_size != length)
        error = mismatch;
    char chunk[4096];
    while (!error && length) {
        size_t n = length > sizeof(chunk) ? sizeof(chunk) : length;
        error = readBytes(fd, chunk, n);
        if (!error && memcmp(chunk, expected, n))
            error = mismatch;
        expected += n;
        length -= n;
    }
    close(fd);
    return error;
}

static int unusedName(const char *path) {
    struct stat st;
    if (!stat(path, &st))
        return EEXIST;
    return errno == ENOENT ? 0 : errno;
}

static int sibling(const char *path, const char *suffix, char out[512]) {
    for (unsigned i = 1; i <= 999; ++i) {
        int n = i == 1 ? snprintf(out, 512, "%s.%s", path, suffix)
                       : snprintf(out, 512, "%s.%s.%u", path, suffix, i);
        const char *slash = strrchr(out, '/');
        if (n < 0 || n >= 512 || strlen(slash ? slash + 1 : out) > 255)
            return ENAMETOOLONG;
        int error = unusedName(out);
        if (error != EEXIST)
            return error;
    }
    return EEXIST;
}

static int stage(const char *temp, const Editor *d) {
    int fd = open(temp, O_CREAT | O_EXCL | O_WRONLY, 0666);
    if (fd < 0)
        return errno;
    int error = 0;
    for (uint32_t done = 0; done < d->length;) {
        uint32_t left = d->length - done;
        ssize_t n = write(fd, d->data + done, left > 65536 ? 65536 : left);
        if (n <= 0) {
            error = n ? errno : EIO;
            break;
        }
        done += n;
    }
    if (!error && fsync(fd))
        error = errno;
    if (close(fd) && !error)
        error = errno;
    if (!error)
        error = checkFile(temp, d->data, d->length, EIO);
    if (error)
        unlink(temp);
    return error;
}

int Editor_Save(Editor *d, const char *path) {
    if (!d->dirty)
        return 0;
    char temp[512], backup[512];
    int error = sibling(path, "tmp", temp);
    if (!error && !d->creating)
        error = sibling(path, "bak", backup);
    if (error)
        return error;
    // No more allocation after we start changing files on the SD card.
    char *snapshot = malloc(d->length + 1);
    if (!snapshot)
        return ENOMEM;
    memcpy(snapshot, d->data, d->length + 1);
    error = stage(temp, d);
    if (error) {
        free(snapshot);
        return error;
    }

    if (!d->creating) {
        error = checkFile(path, d->original, d->originalLength, EDIT_CHANGED);
        if (!error)
            error = unusedName(backup);
        if (!error && rename(path, backup))
            error = errno;
    }
    if (!error) {
        error = unusedName(path);
        if (!error && rename(temp, path))
            error = errno;
        if (!d->creating) {
            if (error) {
                if (unusedName(path) || rename(backup, path)) {
                    strcpy(d->backup, backup);
                    error = EDIT_RECOVER;
                }
            } else if (!d->backup[0] || !strcmp(d->backup, backup) ||
                       unusedName(d->backup) != EEXIST || unlink(backup)) {
                // Retain the first pre-edit copy for this session. Further
                // rollback copies are temporary until installation succeeds.
                strcpy(d->backup, backup);
            }
        }
    }
    if (error) {
        unlink(temp);
        free(snapshot);
        return error;
    }
    free(d->original);
    d->original = snapshot;
    d->originalLength = d->length;
    d->creating = d->dirty = false;
    return 0;
}
