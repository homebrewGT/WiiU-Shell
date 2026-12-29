#pragma once

#include "clipboard.h"

typedef struct {
    const char *action;
    char name[512];
    int item, count;
    uint64_t bytes, total;
    uint32_t started;
    bool spaceUnknown;
} TransferProgress;

typedef bool (*TransferService)(const TransferProgress *progress);

// Return false from service to request a stop at the next safe point.
int Transfer_Run(Clipboard *clip, const char *destination, TransferService service, PasteBatch *batch);
bool Transfer_Estimate(const TransferProgress *p, uint32_t now, uint64_t *rate, uint64_t *seconds);
