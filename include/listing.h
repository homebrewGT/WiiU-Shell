#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    FILE_GENERIC, FILE_APP, FILE_ZIP, FILE_ARCHIVE, FILE_AUDIO, FILE_IMAGE, FILE_TEXT
} FileKind;

typedef struct {
    char name[256];
    uint32_t size;
    FileKind kind;
    bool isDir;
} File;

typedef struct {
    File *items;
    int count;
} Listing;

// Paths include the trailing slash. Returning false from progress cancels a scan.
bool Listing_Read(Listing *out, const char *path, bool parent, int sort, bool (*progress)(int));
void Listing_Sort(Listing *list, int sort);
bool Listing_MakePath(char out[512], const char *dir, const char *name);
int Listing_Next(const Listing *list, int current, FileKind kind, bool forward);
