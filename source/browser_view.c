#include "browser_view.h"
#include <string.h>

static int clamp(int value, int min, int max) {
    return value < min ? min : value > max ? max : value;
}

static int lastPage(int count) {
    return count > FILES_PER_PAGE ? count - FILES_PER_PAGE : 0;
}

bool BrowserView_DoubleTap(BrowserTap *tap, int index, uint32_t now) {
    // Unsigned subtraction also handles an SDL tick counter rollover.
    bool open = tap->pending && tap->index == index && now - tap->released <= 400u;
    *tap = (BrowserTap){.index = index, .released = now, .pending = !open};
    return open;
}

void BrowserView_Select(BrowserView *view, int index, int count) {
    if (count <= 0) {
        *view = (BrowserView){0};
        return;
    }
    view->selected = clamp(index, 0, count - 1);
    view->first = clamp(view->first, 0, lastPage(count));
    if (view->selected < view->first)
        view->first = view->selected;
    else if (view->selected - view->first >= FILES_PER_PAGE)
        view->first = view->selected - FILES_PER_PAGE + 1;
}

BrowserView BrowserView_Return(BrowserView saved, const Listing *list, const char *child, size_t length) {
    int index = saved.selected;
    for (int i = 0; i < list->count; ++i) {
        const File *file = &list->items[i];
        if (file->isDir && strlen(file->name) == length && !memcmp(file->name, child, length)) {
            // Keep the same screen row even if entries were added or sorted.
            if (saved.selected || saved.first)
                saved.first += i - saved.selected;
            index = i;
            break;
        }
    }
    BrowserView_Select(&saved, index, list->count);
    return saved;
}

int BrowserView_HitTest(BrowserView view, int y, int count) {
    if (y < FILE_LIST_Y || y >= 720)
        return -1;
    int row = (y - FILE_LIST_Y) / FILE_ROW_HEIGHT;
    int index = view.first + row;
    return row < FILES_PER_PAGE && index < count ? index : -1;
}

BrowserView BrowserView_Drag(BrowserView start, int pixels, int count) {
    if (count <= 0)
        return (BrowserView){0};
    // Use the original page throughout the gesture. Integer division ignores
    // partial rows in either direction, including small downward movements.
    int first = clamp(start.first + pixels / FILE_ROW_HEIGHT, 0, lastPage(count));
    int last = count < FILES_PER_PAGE ? count - 1 : first + FILES_PER_PAGE - 1;
    return (BrowserView){first, clamp(start.selected, first, last)};
}
