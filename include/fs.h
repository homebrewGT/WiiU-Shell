#pragma once

#include <stdbool.h>
#include <stdint.h>

int FS_MakeDir(const char *path);
int FS_RecursiveMakeDir(const char *dir);
bool FS_DirExists(const char *path);
uint32_t FS_GetFileSize(const char *filename);
#define FS_COPY_CHUNK (512 * 1024)
typedef bool (*CopyProgress)(const char *, const char *, uint32_t, uint32_t);
int FS_CopyTree(const char *src, const char *dst, void *buffer, CopyProgress progress);
int FS_CopyVerifiedFile(const char *src, const char *dst, void *buffer, CopyProgress progress);
int FS_MoveFolder(const char *src, const char *dst, void *buffer, CopyProgress progress);
int FS_RemoveTree(const char *path);
