#pragma once

#include <stdbool.h>

#define BOOKMARK_LIMIT 32
typedef struct {
    int count;
    char paths[BOOKMARK_LIMIT][512];
} Bookmarks;

bool Bookmarks_Valid(const char *path, const char *root);
bool Bookmarks_Load(Bookmarks *list, const char *root);
int Bookmarks_Index(const Bookmarks *list, const char *path);
bool Bookmarks_Add(Bookmarks *list, const char *path, const char *root);
bool Bookmarks_Remove(Bookmarks *list, int index);
