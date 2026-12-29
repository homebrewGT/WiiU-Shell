#pragma once

#include "browser_view.h"
#include "listing.h"

extern BrowserView browserView;
extern Listing listing;
#define MAX_SELECTED 256
extern int multi_select_index;
extern char multi_select_dir[512];
extern char multi_select_paths[MAX_SELECTED][512];

int Dirbrowse_SelectionIndex(const File *file);
void Dirbrowse_PopulateFiles(bool clear);
void Dirbrowse_DisplayFiles(void);
File *Dirbrowse_GetFileIndex(int index);
void Dirbrowse_OpenFile(void);
int Dirbrowse_Navigate(bool parent);
bool Dirbrowse_Reveal(const char *path);

bool Dirbrowse_Jump(const char *path);
