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
    // Prepared by the transfer worker for a contiguous set of copies.
    uint64_t plannedBytes, availableBytes;
    int plannedEnd;
    bool spaceKnown;
} Clipboard;

// Lives for one paste command, including pauses for decisions. The caller
// discards this on cancel, failure or completion. Never save it in settings.
typedef struct {
    PasteChoice apply;
    int skipped;
    bool duplicated;
    char first[512];
} PasteBatch;

int Clipboard_PasteBatch(Clipboard *clip, const char *destination, CopyProgress progress, PasteBatch *batch);

// The clipboard owns its source paths, independently of browser selection.
int Clipboard_Set(Clipboard *clip, const char paths[][512], int count, bool move);
void Clipboard_Clear(Clipboard *clip);
// Skip leaves the source untouched. Cancel keeps the current item queued.
void Clipboard_Skip(Clipboard *clip);
// Returns zero, an errno value or a backup status. No automatic replacement.
int Clipboard_Paste(Clipboard *clip, const char *destination, CopyProgress progress);
