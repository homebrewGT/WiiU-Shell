#pragma once
#include "usage.h"

// A single bounded snapshot. Load/check never takes ownership of a listing.
typedef struct {
    unsigned char *data;
    size_t length, capacity, cursor;
    int checkedTop;
    bool checking, cached, previous, disabled;
    uint64_t previousBytes;
    uint32_t previousFiles;
} UsageCache;

void UsageCache_Begin(UsageCache *cache, UsageScan *scan, bool force);
void UsageCache_Step(UsageCache *cache, UsageScan *scan);
bool UsageCache_Save(UsageCache *cache, UsageScan *scan);
void UsageCache_Close(UsageCache *cache);
void UsageCache_Invalidate(void);
