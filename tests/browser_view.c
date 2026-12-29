#include "browser_view.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    BrowserTap tap = {0};
    assert(!BrowserView_DoubleTap(&tap, 0, 0));
    assert(BrowserView_DoubleTap(&tap, 0, 400));
    assert(!BrowserView_DoubleTap(&tap, 0, 470)); // third tap starts over
    assert(!BrowserView_DoubleTap(&tap, 0, 871)); // expired
    assert(!BrowserView_DoubleTap(&tap, 1, 900)); // another item
    assert(BrowserView_DoubleTap(&tap, 1, 1080));
    assert(!BrowserView_DoubleTap(&tap, 5, UINT32_MAX - 120));
    assert(BrowserView_DoubleTap(&tap, 5, 60));

    // Selecting any visible row on a scrolled page must leave it in place.
    for (int count = 0; count <= 100; ++count) {
        int last = count > FILES_PER_PAGE ? count - FILES_PER_PAGE : 0;
        for (int first = 0; first <= last; ++first) {
            BrowserView view = {first, count ? count - 1 : 0};
            BrowserView_Select(&view, first, count);
            assert(BrowserView_HitTest(view, FILE_LIST_Y - 1, count) == -1);
            assert(BrowserView_HitTest(view, 720, count) == -1);
            for (int y = FILE_LIST_Y; y < 720; ++y) {
                int expected = first + (y - FILE_LIST_Y) / FILE_ROW_HEIGHT;
                int tapped = BrowserView_HitTest(view, y, count);
                assert(tapped == (expected < count ? expected : -1));
                if (tapped >= 0) {
                    BrowserView_Select(&view, tapped, count);
                    assert(view.first == first && view.selected == tapped);
                }
            }
        }
    }

    BrowserView view = {22, 29};
    BrowserView_Select(&view, BrowserView_HitTest(view, 395, 30), 30);
    assert(view.first == 22 && view.selected == 25);
    BrowserView_Select(&view, 21, 30);
    assert(view.first == 21);
    BrowserView_Select(&view, 28, 30);
    assert(view.first == 21);
    BrowserView_Select(&view, 29, 30);
    assert(view.first == 22);

    // Dragging after a tap starts from the actual first row, in either direction.
    BrowserView start = {12, 15};
    for (int dy = -FILE_ROW_HEIGHT + 1; dy < FILE_ROW_HEIGHT; ++dy) {
        view = BrowserView_Drag(start, dy, 30);
        assert(view.first == 12 && view.selected == 15);
    }
    view = BrowserView_Drag(start, 2 * FILE_ROW_HEIGHT, 30);
    assert(view.first == 14 && view.selected == 15);
    view = BrowserView_Drag(start, -2 * FILE_ROW_HEIGHT, 30);
    assert(view.first == 10 && view.selected == 15);
    view = BrowserView_Drag(start, 7 * FILE_ROW_HEIGHT, 30);
    assert(view.first == 19 && view.selected == 19);
    view = BrowserView_Drag(view, 7 * FILE_ROW_HEIGHT, 30);
    assert(view.first == 22 && view.selected == 22);
    view = BrowserView_Drag((BrowserView){0, 2}, -500, 3);
    assert(view.first == 0 && view.selected == 2);
    BrowserView_Select(&view, 29, 30);
    BrowserView_Select(&view, view.selected, 5);
    assert(view.first == 0 && view.selected == 4);
    BrowserView_Select(&view, view.selected, 0);
    assert(!view.first && !view.selected);
    File folders[30] = {0};
    folders[19] = (File){.name = "row200", .isDir = true};
    folders[20] = (File){.name = "row20", .isDir = true};
    Listing list = {.items = folders, .count = 30};
    view = BrowserView_Return((BrowserView){19, 20}, &list, "row20/", 5);
    assert(view.first == 19 && view.selected == 20);
    view = BrowserView_Return((BrowserView){5, 6}, &list, "row20/", 5);
    assert(view.first == 19 && view.selected == 20);
    view = BrowserView_Return((BrowserView){0}, &list, "row20/", 5);
    assert(view.first == 13 && view.selected == 20);
    list.count = 4;
    view = BrowserView_Return(view, &list, "row20/", 5);
    assert(view.first == 0 && view.selected == 3);
    puts("Browser tap, scroll, drag, parent restoration and boundary tests passed");
}
