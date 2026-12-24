#include "text_reader.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int width(const char *glyph) {
    assert(strlen(glyph) >= 1 && strlen(glyph) <= 4);
    return glyph[0] == 'W' ? 2 : 1;
}

static void writeSample(const char *sample, size_t bytes) {
    FILE *f = fopen("reader.TXT", "wb");
    assert(f && fwrite(sample, 1, bytes, f) == bytes && !fclose(f));
}

int main(void) {
    TextReader r;
    assert(!Text_Open(&r, "missing", 6, 80, width));
    Text_Close(&r);
    writeSample("", 0);
    assert(Text_Open(&r, "reader.TXT", 6, 80, width) && !r.count);
    Text_Close(&r);

    const char sample[] = "\xef\xbb\xbf" "100% %s\r\n\nA\tB\rCafé 界\nWii U";
    writeSample(sample, sizeof(sample) - 1);
    assert(Text_Open(&r, "reader.TXT", 3, 80, width));
    assert(r.count == 3 && !strcmp(r.lines[0], "100% %s") && !strcmp(r.lines[1], ""));
    assert(!strcmp(r.lines[2], "A    B"));
    assert(Text_Scroll(&r, 3) && r.top == 2 && r.end == r.size);
    assert(!strcmp(r.lines[1], "Café 界") && !strcmp(r.lines[2], "Wii U"));
    assert(Text_Scroll(&r, 1) && r.top == 2);
    assert(Text_Scroll(&r, -3) && !r.top && !strcmp(r.lines[0], "100% %s"));
    Text_Close(&r);

    const char bad[] = "A\0B\xff\xc0\x80\n\xe2\x82";
    writeSample(bad, sizeof(bad) - 1);
    assert(Text_Open(&r, "reader.TXT", 6, 80, width));
    assert(!strcmp(r.lines[0], "A?B???") && !strcmp(r.lines[1], "??"));
    Text_Close(&r);

    const char wrap[] = "alpha beta\nWWWWWW\n界界界界界界界";
    writeSample(wrap, sizeof(wrap) - 1);
    assert(Text_Open(&r, "reader.TXT", 6, 6, width) && r.count == 6);
    assert(!strcmp(r.lines[0], "alpha ") && !strcmp(r.lines[1], "beta"));
    assert(!strcmp(r.lines[2], "WWW") && !strcmp(r.lines[3], "WWW"));
    assert(!strcmp(r.lines[4], "界界界界界界") && !strcmp(r.lines[5], "界"));
    Text_Close(&r);

    FILE *f = fopen("reader.TXT", "wb");
    assert(f);
    for (int i = 0; i < 16383; ++i)
        assert(fputc('a', f) == 'a');
    assert(fputs("界\r\n", f) >= 0);
    for (int i = 0; i < 6000; ++i)
        fprintf(f, "row %04d\n", i);
    assert(!fclose(f));
    assert(Text_Open(&r, "reader.TXT", 10, 64, width));
    assert(r.end == 640 && r.buffered < r.size);
    while (r.top < 250)
        assert(Text_Scroll(&r, 10));
    assert(!strcmp(r.lines[5] + 63, "界") && !strcmp(r.lines[6], "row 0000"));
    for (int i = 0; i < 601 && r.end != r.size; ++i)
        assert(Text_Scroll(&r, 10));
    assert(r.end == r.size && !strcmp(r.lines[9], "row 5999"));
    for (int i = 0; i < 626; ++i)
        assert(Text_Scroll(&r, -10));
    assert(!r.top && r.end == 640);
    Text_Close(&r);

    // The first page of a large sparse file should require only one buffer.
    assert(!truncate("reader.TXT", 512 * 1024 * 1024));
    assert(Text_Open(&r, "reader.TXT", 10, 64, width));
    assert(r.buffered == sizeof(r.data) && r.end == 640);
    Text_Close(&r);
    puts("Text reader, wrapping, UTF-8 and paging tests passed");
}
