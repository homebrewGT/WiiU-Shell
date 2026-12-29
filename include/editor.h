#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EDIT_LIMIT (2u * 1024 * 1024)
#define EDIT_HISTORY 32

typedef struct EditChange EditChange;
typedef struct {
    char *data, *original;
    uint32_t length, originalLength, cursor, bom;
    uint32_t *starts, lines, capacity;
    bool dirty, creating, mixed;
    const char *eol;
    EditChange *history[EDIT_HISTORY];
    unsigned applied, count;
    size_t historyBytes;
    char backup[512];
} Editor;

typedef enum {
    EDIT_ABOVE, EDIT_BELOW, EDIT_SPLIT, EDIT_JOIN, EDIT_TAB,
    EDIT_INDENT, EDIT_OUTDENT, EDIT_BACKSPACE, EDIT_DUPLICATE, EDIT_DELETE
} EditAction;

// NULL opens an unsaved, empty document. Errors are errno values.
int Editor_Open(Editor *doc, const char *path);
void Editor_Close(Editor *doc);
uint32_t Editor_Line(const Editor *doc);
uint32_t Editor_End(const Editor *doc, uint32_t line);
void Editor_Seek(Editor *doc, uint32_t pos);
void Editor_Range(const Editor *doc, uint32_t *from, uint32_t *to);
int Editor_Replace(Editor *doc, uint32_t from, uint32_t to, const char *text);
int Editor_Command(Editor *doc, EditAction action);
bool Editor_Undo(Editor *doc, bool redo);
// The original must match the opened bytes. Never overwrite a prior backup.
enum { EDIT_CHANGED = -1, EDIT_RECOVER = -2 };
int Editor_Save(Editor *doc, const char *path);
