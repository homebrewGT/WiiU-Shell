#include "editor.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int installFail, writeFail;
int __real_rename(const char *, const char *);
ssize_t __real_write(int, const void *, size_t);

int __wrap_rename(const char *a, const char *b) {
    if (installFail && (strstr(a, ".tmp") || (installFail == 2 && strstr(a, ".bak")))) {
        errno = EIO;
        return -1;
    }
    return __real_rename(a, b);
}

ssize_t __wrap_write(int fd, const void *data, size_t n) {
    if (writeFail == 1) {
        errno = ENOSPC;
        return -1;
    }
    if (writeFail == 2)
        return n; // Acknowledged but not written. Read-back must detect it.
    return __real_write(fd, data, n > 3 ? 3 : n);
}

static void put(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    assert(f && fputs(text, f) >= 0 && !fclose(f));
}

static void expect(const char *path, const char *text) {
    size_t n = strlen(text);
    char *actual = malloc(n + 1);
    FILE *f = fopen(path, "rb");
    assert(f && fread(actual, 1, n + 1, f) == n && !memcmp(actual, text, n));
    assert(!fclose(f));
    free(actual);
}

static void formatting(void) {
    const char *xml = "\xef\xbb\xbf<doc>\r\n\t  <a>café</a>  \n\t<!-- %s -->\r</doc>";
    put("a.xml", xml);
    put("a.xml.bak", "prior");
    put("a.xml.tmp", "prior");
    Editor d;
    assert(!Editor_Open(&d, "a.xml") && d.bom == 3 && d.cursor == 3 && d.lines == 4 && d.mixed);
    assert(!Editor_Save(&d, "a.xml") && !d.backup[0]);
    assert(Editor_Replace(&d, 0, 3, "") == EINVAL);
    uint32_t a, b;
    Editor_Seek(&d, d.starts[1] - 1);
    assert(d.cursor == Editor_End(&d, 0));
    Editor_Seek(&d, d.starts[1]);
    Editor_Range(&d, &a, &b);
    assert(a == d.starts[1] + 3 && b == Editor_End(&d, 1) - 2);
    assert(!Editor_Replace(&d, a, b, "<a>🍋</a>"));
    assert(Editor_Replace(&d, a + 4, b, "") == EINVAL);
    assert(Editor_Undo(&d, false) && !d.dirty && !strcmp(d.data, xml));
    assert(Editor_Undo(&d, true) && d.dirty);
    assert(!Editor_Save(&d, "a.xml") && !d.dirty);
    expect("a.xml", "\xef\xbb\xbf<doc>\r\n\t  <a>🍋</a>  \n\t<!-- %s -->\r</doc>");
    expect("a.xml.bak", "prior");
    expect("a.xml.tmp", "prior");
    expect("a.xml.bak.2", xml);
    assert(Editor_Undo(&d, false) && d.dirty);
    assert(!Editor_Save(&d, "a.xml"));
    expect("a.xml", xml);
    assert(access("a.xml.bak.3", F_OK));
    Editor_Close(&d);

    put("b.h", "\tint x;\r\n\tint y;\r\n");
    assert(!Editor_Open(&d, "b.h") && d.lines == 3);
    Editor_Seek(&d, 5);
    assert(!Editor_Command(&d, EDIT_SPLIT) && !strcmp(d.data, "\tint \r\n\tx;\r\n\tint y;\r\n"));
    assert(!Editor_Command(&d, EDIT_OUTDENT));
    assert(!Editor_Command(&d, EDIT_BACKSPACE) && !strcmp(d.data, d.original));
    assert(!Editor_Command(&d, EDIT_DUPLICATE) && d.lines == 4);
    assert(!Editor_Command(&d, EDIT_DELETE) && !d.dirty);
    assert(!Editor_Command(&d, EDIT_ABOVE) && Editor_Line(&d) == 1);
    assert(!Editor_Command(&d, EDIT_BELOW) && Editor_Line(&d) == 2);
    assert(!Editor_Command(&d, EDIT_JOIN) && d.lines == 4);
    assert(!Editor_Command(&d, EDIT_INDENT) && !Editor_Command(&d, EDIT_OUTDENT));
    assert(Editor_Undo(&d, false) && !Editor_Command(&d, EDIT_TAB) && !Editor_Undo(&d, true));
    Editor_Close(&d);
}

static void limits(void) {
    Editor d;
    assert(!Editor_Open(&d, NULL) && d.creating && d.dirty);
    assert(!Editor_Save(&d, "empty") && !d.dirty);
    expect("empty", "");
    for (int i = 0; i < 40; ++i)
        assert(!Editor_Command(&d, EDIT_TAB));
    for (int i = 0; i < EDIT_HISTORY; ++i)
        assert(Editor_Undo(&d, false));
    assert(!Editor_Undo(&d, false) && d.length == 8);
    Editor_Close(&d);

    put("bad", "\xed\xa0\x80");
    assert(Editor_Open(&d, "bad") == EILSEQ);
    put("bad", "\xff\xfe");
    assert(Editor_Open(&d, "bad") == EILSEQ);
    put("bad", "a");
    assert(!truncate("bad", 2) && Editor_Open(&d, "bad") == EILSEQ);
    assert(!truncate("bad", EDIT_LIMIT + 1) && Editor_Open(&d, "bad") == EFBIG);
    FILE *f = fopen("long.c", "wb");
    assert(f);
    for (int i = 0; i < 2500; ++i)
        fputs("a🍋", f);
    for (int i = 0; i < 256; ++i)
        fputc(' ', f);
    assert(!fclose(f) && !Editor_Open(&d, "long.c"));
    for (uint32_t i = 0; i <= d.length; i += 47) {
        Editor_Seek(&d, i);
        uint32_t a, b;
        Editor_Range(&d, &a, &b);
        assert(a < b && b <= 12500 && b - a <= 120);
        assert(!Editor_Replace(&d, a, b, "x"));
        assert(!memcmp(d.data, d.original, a) && !strcmp(d.data + a + 1, d.original + b));
        assert(Editor_Undo(&d, false) && !d.dirty);
    }
    Editor_Close(&d);
}

static void failures(void) {
    Editor d;
    put("test.c", "first");
    assert(!Editor_Open(&d, "test.c") && !Editor_Replace(&d, 0, 5, "second"));
    put("test.c", "third");
    assert(Editor_Save(&d, "test.c") == EDIT_CHANGED && d.dirty);
    expect("test.c", "third");
    put("test.c", "first");
    writeFail = 1;
    assert(Editor_Save(&d, "test.c") == ENOSPC && d.dirty);
    writeFail = 2;
    assert(Editor_Save(&d, "test.c") == EIO && d.dirty);
    writeFail = 0;
    expect("test.c", "first");
    installFail = 1;
    assert(Editor_Save(&d, "test.c") == EIO && d.dirty);
    expect("test.c", "first");
    installFail = 2;
    assert(Editor_Save(&d, "test.c") == EDIT_RECOVER && d.dirty);
    expect(d.backup, "first");
    assert(access("test.c.tmp", F_OK) && access("test.c", F_OK));
    installFail = 0;
    assert(!rename(d.backup, "test.c") && !Editor_Save(&d, "test.c"));
    expect("test.c", "second");
    Editor_Close(&d);
    assert(!Editor_Open(&d, NULL));
    assert(Editor_Save(&d, "test.c") == EEXIST && d.dirty);
    expect("test.c", "second");
    Editor_Close(&d);
}

int main(void) {
    formatting();
    limits();
    failures();
    puts("Editor formatting, line tools, limits, history, verification and rollback passed");
}
