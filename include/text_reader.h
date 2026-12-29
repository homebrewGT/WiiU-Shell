#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Each row holds one display line of validated UTF-8.
#define TEXT_ROWS 20
#define TEXT_LINE 512
typedef int (*TextWidth)(const char *glyph);

typedef struct {
    int left, right;
} TextSpan;

typedef struct {
    int fd, rows, width, count;
    TextWidth measure;
    uint32_t top, size, end, indexed;
    uint32_t hitStart, hitEnd;
    TextSpan spans[TEXT_ROWS];
    char lines[TEXT_ROWS][TEXT_LINE];
    uint32_t *starts;
    size_t capacity;
    uint32_t base, buffered;
    unsigned char data[16384];
} TextReader;

bool Text_Open(TextReader *reader, const char *path, int rows, int width, TextWidth measure);
bool Text_Scroll(TextReader *reader, int delta);
void Text_Close(TextReader *reader);

typedef enum { FIND_MATCH, FIND_NONE, FIND_CANCELED, FIND_ERROR } FindResult;
typedef bool (*FindProgress)(uint32_t position, uint32_t total, bool positioning);

FindResult Text_Seek(TextReader *reader, uint32_t pos, FindProgress progress);

// Rebuild wrapped rows around the visible text. Cancellation preserves the old layout.
FindResult Text_Reflow(TextReader *reader, int rows, int width, TextWidth measure, FindProgress progress);

// Byte offsets are inclusive. Only a successful search moves the view.
FindResult Text_Find(TextReader *reader, const char *query, uint32_t from, bool backwards,
                     FindProgress progress, uint32_t *match);
