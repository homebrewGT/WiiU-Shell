#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Each row holds one display line of validated UTF-8.
#define TEXT_ROWS 20
#define TEXT_LINE 512
typedef int (*TextWidth)(const char *glyph);

typedef struct {
    int fd, rows, width, count;
    TextWidth measure;
    uint32_t top, size, end;
    char lines[TEXT_ROWS][TEXT_LINE];
    uint32_t *starts;
    size_t capacity;
    uint32_t base, buffered;
    unsigned char data[16384];
} TextReader;

bool Text_Open(TextReader *reader, const char *path, int rows, int width, TextWidth measure);
bool Text_Scroll(TextReader *reader, int delta);
void Text_Close(TextReader *reader);
