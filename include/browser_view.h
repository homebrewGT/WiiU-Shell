#pragma once

#include <stddef.h>
#include "listing.h"

#define FILES_PER_PAGE 8
#define FILE_LIST_Y 140
#define FILE_ROW_HEIGHT 73

typedef struct {
    int first;
    int selected;
} BrowserView;

typedef struct {
    int index;
    uint32_t released;
    bool pending;
} BrowserTap;

// Only consecutive short taps on the same entry form an open gesture.
bool BrowserView_DoubleTap(BrowserTap *tap, int index, uint32_t now);

// The cursor can move within the current page without scrolling it.
void BrowserView_Select(BrowserView *view, int index, int count);
BrowserView BrowserView_Return(BrowserView saved, const Listing *list, const char *child, size_t length);
int BrowserView_HitTest(BrowserView view, int y, int count);
BrowserView BrowserView_Drag(BrowserView start, int pixels, int count);
