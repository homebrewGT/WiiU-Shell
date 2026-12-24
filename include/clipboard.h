#pragma once

#include "fs.h"

typedef struct {
    char (*paths)[512];
    int next, count;
    bool move;
} Clipboard;

// The clipboard owns its source paths, independently of browser selection.
int Clipboard_Set(Clipboard *clip, const char paths[][512], int count, bool move);
void Clipboard_Clear(Clipboard *clip);
// Returns zero or an errno value. Only completed items leave the queue.
int Clipboard_Paste(Clipboard *clip, const char *destination, CopyProgress progress);
