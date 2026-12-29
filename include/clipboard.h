#pragma once

#include "fs.h"

#include <time.h>

typedef enum { PASTE_ASK, PASTE_KEEP_BOTH, PASTE_SKIP, PASTE_REPLACE } PasteChoice;

// Choices are valid for one top-level collision at a specific destination.
typedef struct {
    char path[512], alternative[512];
    bool sameItem, replaceable;
    uint64_t size;
    time_t modified;
    PasteChoice choice;
} PasteConflict;

enum { PASTE_RESTORE_FAILED = -2, PASTE_BACKUP_LEFT = -1 };

typedef struct {
    char (*paths)[512];
    int next, count;
    bool move;
    PasteConflict conflict;
} Clipboard;

// The clipboard owns its source paths, independently of browser selection.
int Clipboard_Set(Clipboard *clip, const char paths[][512], int count, bool move);
void Clipboard_Clear(Clipboard *clip);
// Skip leaves the source untouched. Cancel keeps the current item queued.
void Clipboard_Skip(Clipboard *clip);
// Returns zero, an errno value or a backup status. No automatic replacement.
int Clipboard_Paste(Clipboard *clip, const char *destination, CopyProgress progress);
