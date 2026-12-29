#pragma once

#include "listing.h"
#include "tree_scan.h"

#define USAGE_TOP 50

typedef struct {
    const File *entry;
    uint64_t bytes;
    bool partial;
} UsageItem;

typedef struct {
    uint64_t bytes;
    char path[512];
} UsageFile;

typedef struct {
    TreeScan tree;
    const char *root;
    UsageItem *items;
    int count, index;
    uint64_t bytes;
    unsigned files, skipped;
    UsageFile *largest;
    int top;
} UsageScan;

// Borrow the browser listing until the scan closes. Sorting the results
// never changes the order or the selection in the browser.
bool Usage_Start(UsageScan *usage, const Listing *listing, const char *root);
void Usage_Step(UsageScan *usage);
void Usage_Free(UsageScan *usage);
