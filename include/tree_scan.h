#pragma once

#include <dirent.h>
#include <stdbool.h>
#include <stdint.h>

#define SEARCH_LIMIT 4096

typedef struct {
    char *path;
    bool isDir;
} SearchHit;

typedef struct {
    uint64_t bytes;
    unsigned files, folders, skipped;
    SearchHit *hits;
    int count, capacity;
    bool running, limited;
    const char *query;
    void (*onFile)(void *context, const char *path, uint64_t bytes);
    void *context;
    const char *ignore;
    void (*onDir)(void *context, const char *path, int64_t modified);
    void *dirContext;
    struct PendingDir *pending;
    DIR *dir;
    char current[512];
} TreeScan;

// Pass a NULL query for totals only. The query must survive until Tree_Free.
// Each step reads at most one entry so the UI can service input between reads.
void Tree_Start(TreeScan *scan, const char *path, const char *query);
void Tree_Step(TreeScan *scan);
void Tree_Free(TreeScan *scan);
