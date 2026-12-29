#pragma once

#define FILES_PER_PAGE 8
#define FILE_LIST_Y 140
#define FILE_ROW_HEIGHT 73

typedef struct {
    int first;
    int selected;
} BrowserView;

// The cursor can move within the current page without scrolling it.
void BrowserView_Select(BrowserView *view, int index, int count);
int BrowserView_HitTest(BrowserView view, int y, int count);
BrowserView BrowserView_Drag(BrowserView start, int pixels, int count);
