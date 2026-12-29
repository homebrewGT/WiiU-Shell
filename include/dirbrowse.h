#pragma once

#include "browser_view.h"
#include "listing.h"

extern BrowserView browserView;
extern Listing listing;
#define MAX_SELECTED 256
extern int multi_select_index;
extern char multi_select_dir[512];
extern char (*multi_select_paths)[512];

enum { PANEL_WIDTH = 640, PANEL_LIST_Y = 208, PANEL_ROW_H = 64 };
bool Dirbrowse_Split(void);
bool Dirbrowse_Right(void);
bool Dirbrowse_ToggleSplit(void);
void Dirbrowse_Focus(bool right);
void Dirbrowse_CloseSplit(void);
void Dirbrowse_SortPanels(void);

int Dirbrowse_SelectionIndex(const File *file);
bool Dirbrowse_ReloadActive(void);
void Dirbrowse_PopulateFiles(bool clear);
void Dirbrowse_DisplayFiles(void);
File *Dirbrowse_GetFileIndex(int index);
void Dirbrowse_OpenFile(void);
int Dirbrowse_Navigate(bool parent);
bool Dirbrowse_Reveal(const char *path);

bool Dirbrowse_Jump(const char *path);
