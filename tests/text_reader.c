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

static bool stopScan(uint32_t position, uint32_t total, bool indexing) {
    assert(position < total);
    return indexing;
}

static bool stopIndex(uint32_t position, uint32_t total, bool indexing) {
    assert(position < total);
    return !indexing;
}

static void searchTests(void) {
    TextReader r;
    uint32_t match = UINT32_MAX;
    const char sample[] = "\xef\xbb\xbf" "abABa\r\nCafé 100%\r\n";
    writeSample(sample, sizeof(sample) - 1);
    assert(Text_Open(&r, "reader.TXT", 3, 3, width));
    assert(Text_Find(&r, "aba", 3, false, NULL, &match) == FIND_MATCH && match == 3);
    assert(r.spans[0].left == 0 && r.spans[0].right == 3);
    assert(Text_Find(&r, "aba", 4, false, NULL, &match) == FIND_MATCH && match == 5);
    assert(r.spans[0].left == 2 && r.spans[0].right == 3 && r.spans[1].right == 2);
    assert(Text_Find(&r, "aba", 4, true, NULL, &match) == FIND_MATCH && match == 3);
    assert(Text_Find(&r, "caFé 100%", r.size, true, NULL, &match) == FIND_MATCH && match == 10);
    assert(Text_Find(&r, "", 3, false, NULL, &match) == FIND_NONE);
    assert(Text_Find(&r, "unknown", 3, false, NULL, &match) == FIND_NONE && match == 10);
    assert(Text_Find(&r, "aba", 2, true, NULL, &match) == FIND_NONE);
    Text_Close(&r);

    FILE *f = fopen("reader.TXT", "wb");
    assert(f);
    for (int i = 0; i < 16381; ++i)
        fputc('a', f);
    fputs("Needle\r\n", f);
    for (int i = 1; i <= 25000; ++i)
        fprintf(f, "%05d %s\r\n", i, i == 250 ? "FIND-ME" : "abc");
    fputs("NEEDLE", f);
    assert(!fclose(f));
    assert(Text_Open(&r, "reader.TXT", 10, 64, width));
    assert(Text_Find(&r, "needle", 0, false, stopScan, &match) == FIND_CANCELED);
    assert(Text_Find(&r, "needle", 0, false, stopIndex, &match) == FIND_CANCELED);
    assert(r.top == 0 && !strncmp(r.lines[0], "aaaa", 4) && match == 10);
    assert(Text_Find(&r, "needle", 0, false, NULL, &match) == FIND_MATCH && match == 16381);
    assert(!strcmp(r.lines[0] + 61, "Nee") && !strcmp(r.lines[1], "dle"));
    assert(r.spans[0].left == 61 && r.spans[0].right == 64 && r.spans[1].right == 3);
    assert(Text_Find(&r, "find-me", 0, false, NULL, &match) == FIND_MATCH);
    assert(!strcmp(r.lines[0], "00250 FIND-ME"));
    uint32_t top = r.top;
    assert(Text_Reflow(&r, 6, 32, width, stopIndex) == FIND_CANCELED);
    assert(r.top == top && r.rows == 10 && r.width == 64 && !strcmp(r.lines[0], "00250 FIND-ME"));
    assert(Text_Reflow(&r, 6, 32, width, NULL) == FIND_MATCH);
    assert(!strcmp(r.lines[0], "00250 FIND-ME") && r.hitStart == match);
    assert(r.spans[0].left == 6 && r.spans[0].right == 13);
    assert(Text_Reflow(&r, 10, 64, width, NULL) == FIND_MATCH);
    assert(Text_Find(&r, "needle", match + 1, false, NULL, &match) == FIND_MATCH);
    assert(match == r.size - 6 && !strcmp(r.lines[9], "NEEDLE"));
    assert(Text_Find(&r, "needle", match - 1, true, NULL, &match) == FIND_MATCH && match == 16381);
    assert(Text_Scroll(&r, -1) && !strcmp(r.lines[1] + 61, "Nee"));
    assert(Text_Find(&r, "nothing", 0, false, NULL, &match) == FIND_NONE);
    assert(!strcmp(r.lines[1] + 61, "Nee"));
    Text_Close(&r);
    puts("Text search, cancellation, wrap, 16 KiB boundary and reverse search passed");
}

int main(void) {
    searchTests();
    TextReader r;
    assert(!Text_Open(&r, "missing", 6, 80, width));
    Text_Close(&r);
    writeSample("", 0);
    assert(Text_Open(&r, "reader.TXT", 6, 80, width) && !r.count);
    assert(Text_Reflow(&r, 4, 32, width, NULL) == FIND_MATCH && !r.count);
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
    assert(Text_Reflow(&r, 2, 5, width, NULL) == FIND_MATCH);
    assert(Text_Scroll(&r, 2));
    uint32_t anchor = r.starts[r.top];
    assert(Text_Reflow(&r, 3, 8, width, NULL) == FIND_MATCH);
    assert(r.starts[r.top] <= anchor && r.end > anchor);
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
