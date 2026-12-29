#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "controls.h"
#include "config.h"
#include "dirbrowse.h"
#include "editor.h"
#include "menu_editor.h"
#include "osk.h"
#include "SDL_helper.h"
#include "state.h"
#include "status_bar.h"
#include "touch_helper.h"
#include "utils.h"
#include "usage_cache.h"

enum { ROWS = 12, CELL = 14, COLS = 82, GUTTER = 116, LINE_H = 36, PAGE_Y = 136,
       PAGE_END = PAGE_Y + ROWS * LINE_H, TOOLS_Y = 644 };

// Loaded only during editing. Fall back to the shared UI font if memory is tight.
static FC_Font *codeFont;

static uint32_t nextChar(const Editor *d, uint32_t pos) {
    if (pos >= d->length)
        return d->length;
    if (d->data[pos] == '\r' && d->data[pos+1] == '\n')
        return pos + 2;
    do {
        ++pos;
    } while ((d->data[pos] & 0xc0) == 0x80);
    return pos;
}

static uint32_t advanceCol(uint32_t col, char c) {
    return c == '\t' ? col + 4 - col % 4 : col + 1;
}

static uint32_t cursorCol(const Editor *d) {
    uint32_t col = 0;
    for (uint32_t i = d->starts[Editor_Line(d)]; i < d->cursor; i = nextChar(d, i))
        col = advanceCol(col, d->data[i]);
    return col;
}

static void setCol(Editor *d, uint32_t line, uint32_t goal) {
    uint32_t col = 0, end = Editor_End(d, line);
    uint32_t i = d->starts[line];
    while (i < end) {
        col = advanceCol(col, d->data[i]);
        if (col > goal)
            break;
        i = nextChar(d, i);
    }
    Editor_Seek(d, i);
}

static SDL_Color editAccent(void) {
    return config_dark_theme ? SDL_MakeColour(91, 217, 204, 255) : STATUS_BAR_LIGHT;
}

static void drawEditor(const Editor *d, const char *path, int top, int left, int col, const char *notice) {
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_Color muted = config_dark_theme ? TEXT_MIN_COLOUR_DARK : SDL_MakeColour(83, 96, 109, 255);
    SDL_Color accent = editAccent();
    SDL_Color panel = config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT;
    SDL_Color bar = config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT;
    int line = Editor_Line(d);
    const char *ending = d->mixed ? "Mixed" : d->eol[1] ? "CRLF" : d->eol[0] == '\r' ? "CR" : "LF";
    SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawRect(RENDERER, 0, 0, 1280, 40, config_dark_theme ? STATUS_BAR_DARK : STATUS_BAR_LIGHT);
    SDL_DrawTextf(RENDERER, Roboto_small, 24, 7, WHITE, "Line %d / %u     Col %d     UTF-8%s     %s     Tab 4",
                  line + 1, (unsigned)d->lines, col + 1, d->bom ? " BOM" : "", ending);
    StatusBar_DisplayTime();
    SDL_DrawRect(RENDERER, 0, 40, 1280, PAGE_Y - 40, bar);
    Pad_Hint(PAD_B, 24, 88, 140, Roboto, WHITE, "Back");
    char title[272];
    snprintf(title, sizeof(title), "%s%s", d->dirty ? "*  " : "", Utils_Basename(path));
    SDL_DrawLabel(Roboto_large, 176, 68, 493, WHITE, title, true);
    SDL_Color dim = SDL_MakeColour(176, 194, 211, 255);
    Pad_Hint(PAD_ZL, 685, 88, 175, Roboto, d->applied ? WHITE : dim, "Undo");
    Pad_Hint(PAD_ZR, 878, 88, 180, Roboto, d->applied < d->count ? WHITE : dim, "Redo");
    Pad_Hint(PAD_PLUS, 1096, 88, 175, Roboto, d->dirty ? WHITE : dim, "Save");
    SDL_DrawRect(RENDERER, GUTTER - 15, PAGE_Y, 2, ROWS * LINE_H, panel);
    uint32_t from, to;
    Editor_Range(d, &from, &to);
    for (int row = 0; row < ROWS && top + row < (int)d->lines; ++row) {
        int n = top + row, y = PAGE_Y + row * LINE_H;
        if (n == line) {
            SDL_DrawRect(RENDERER, 0, y, 1280, LINE_H, panel);
            SDL_DrawRect(RENDERER, 0, y, 6, LINE_H, accent);
        }
        char number[16];
        snprintf(number, sizeof(number), "%d", n + 1);
        SDL_DrawText(RENDERER, Roboto_small, GUTTER - 26 - FC_GetWidth(Roboto_small, "%s", number),
                     y + 4, n == line ? accent : muted, number);
        uint32_t end = Editor_End(d, n);
        int c = 0;
        char cells[COLS + 1];
        memset(cells, ' ', COLS);
        cells[COLS] = 0;
        int underline = -1, until = 0;
        for (uint32_t i = d->starts[n]; i < end && c < left + COLS; ) {
            uint32_t next = nextChar(d, i);
            if (c >= left && d->data[i] != '\t') {
                int x = GUTTER + (c - left) * CELL;
                if (n == line && i >= from && i < to) {
                    if (underline < 0)
                        underline = x;
                    until = x + CELL;
                }
                if (codeFont && next == i + 1)
                    cells[c - left] = d->data[i];
                else if (d->data[i] != ' ') {
                    char glyph[5] = {0};
                    memcpy(glyph, d->data + i, next - i);
                    FC_Font *font = codeFont ? codeFont : Roboto_small;
                    int width = FC_GetWidth(font, "%s", glyph);
                    SDL_DrawText(RENDERER, font, x + (CELL - width) / 2, y + 4, ink, glyph);
                }
            }
            c = advanceCol(c, d->data[i]);
            i = next;
        }
        if (codeFont && c > left) {
            cells[SDL_min(c - left, COLS)] = 0;
            SDL_DrawText(RENDERER, codeFont, GUTTER, y + 4, ink, cells);
        }
        if (underline >= 0)
            SDL_DrawRect(RENDERER, underline, y + LINE_H - 3, until - underline, 2, accent);
        if (n == line)
            SDL_DrawRect(RENDERER, GUTTER + (col - left) * CELL - 2, y + 2, 3, LINE_H - 5, accent);
    }
    SDL_DrawRect(RENDERER, 0, PAGE_END, 1280, TOOLS_Y - PAGE_END, panel);
    SDL_DrawLabel(Roboto_small, 26, 593, 722, ink,
                  notice[0] ? notice : "Tap to place the cursor. Edit changes the underlined text.", false);
    SDL_DrawText(RENDERER, Roboto_small, 778, 593, accent, "Go to line");
    Pad_Hint(PAD_L, 952, 606, 129, Roboto_small, accent, "Prev");
    Pad_Hint(PAD_R, 1100, 606, 163, Roboto_small, accent, "Next");
    SDL_DrawRect(RENDERER, 0, TOOLS_Y, 1280, 720 - TOOLS_Y, bar);
    Pad_Hint(PAD_A, 33, 682, 200, Roboto, WHITE, "Edit");
    Pad_Hint(PAD_X, 293, 682, 230, Roboto, WHITE, "Insert");
    Pad_Hint(PAD_Y, 583, 682, 286, Roboto, WHITE, "Line tools");
    SDL_DrawText(RENDERER, Roboto, 958, 665, WHITE, "Backspace");
    SDL_RenderPresent(RENDERER);
}

static int editChoice(const char *title, const char *const *labels, int count) {
    TouchInfo t = {0};
    int selected = 0;
    bool redraw = true;
    int columns = count > 6 ? 2 : 1;
    int rows = count / columns, width = 1080 / columns;
    while (AppRunning()) {
        if (redraw) {
            SDL_Color ink = config_dark_theme ? WHITE : BLACK;
            SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
            SDL_DrawRect(RENDERER, 0, 0, 1280, 106, config_dark_theme ? MENU_BAR_DARK : MENU_BAR_LIGHT);
            SDL_DrawLabel(Roboto_large, 100, 32, 1080, WHITE, title, false);
            for (int i = 0; i < count; ++i) {
                int x = 100 + (i % columns) * width, y = 130 + (i / columns) * 80;
                if (i == selected) {
                    SDL_DrawRect(RENDERER, x, y, width, 78, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
                    SDL_DrawRect(RENDERER, x, y, 6, 78, editAccent());
                }
                SDL_DrawText(RENDERER, Roboto, x + 28, y + 22, i == selected ? editAccent() : ink, labels[i]);
            }
            Pad_Hint(PAD_B, 100, 666, 246, Roboto, ink, "Cancel");
            Pad_Hint(PAD_A, 957, 666, 278, Roboto, ink, "Choose");
            SDL_RenderPresent(RENDERER);
            redraw = false;
        }
        Input_Update();
        Touch_Process(&t);
        uint32_t k = Input_KeysDown();
        bool tap = t.state == TouchEnded && t.tapType != TapNone;
        if ((k & KEY_B) || (tap && tapped_inside(t, 0, 618, 400, 719)))
            return -1;
        if (tap && tapped_inside(t, 100, 130, 1179, 129 + rows * 80))
            return (t.firstTouch.py - 130) / 80 * columns + (t.firstTouch.px - 100) / width;
        if ((k & KEY_A) || (tap && tapped_inside(t, 900, 618, 1279, 719)))
            return selected;
        if (columns == 2 && (k & (KEY_LEFT | KEY_RIGHT)))
            selected ^= 1;
        else if (k & (KEY_UP | KEY_DOWN))
            selected = (selected + ((k & KEY_UP) ? count - columns : columns)) % count;
        else {
            SDL_Delay(5);
            continue;
        }
        redraw = true;
    }
    return -1;
}

static const char *editError(int error) {
    switch (error) {
        case EILSEQ: return "Unsupported text or binary data. Use UTF-8.";
        case EFBIG: return "Editing is limited to 2 MiB.";
        case EDIT_CHANGED: return "File changed on SD. Use Line tools > Save a copy.";
        case EEXIST: return "Name already in use. Choose another name.";
        case ENAMETOOLONG: return "Path too long for a safe save. Try a shorter name.";
        default: return strerror(error);
    }
}

static int editKeyboard(Editor *d, bool insert, char *message) {
    uint32_t a = d->cursor, b = a;
    if (!insert)
        Editor_Range(d, &a, &b);
    char initial[121] = {0}, result[256];
    memcpy(initial, d->data + a, b - a);
    if (!OSK_Edit(insert ? "Insert at cursor" : "Edit underlined text", initial, result)) {
        strcpy(message, "No change. Canceled or over 255 bytes.");
        return 0;
    }
    if (!result[0] && b > a) {
        static const char *const clear[] = {"Keep text", "Remove underlined text"};
        if (editChoice("Empty keyboard result", clear, 2) != 1)
            return 0;
    }
    return Editor_Replace(d, a, b, result);
}

static void goToLine(Editor *d, char *message) {
    char value[256];
    if (!OSK_Display("Go to line number", "", value))
        return;
    char *end;
    unsigned long n = strtoul(value, &end, 10);
    if (*end || !n || n > d->lines)
        snprintf(message, 320, "Enter a line from 1 to %u.", (unsigned)d->lines);
    else
        Editor_Seek(d, d->starts[n - 1]);
}

static int saveCopy(Editor *d, bool *refresh, char *message) {
    char name[256], path[512];
    if (!OSK_Display("Save a copy in this folder", "", name))
        return 0;
    if (!Listing_MakePath(path, cwd, name))
        return EINVAL;
    // The original document and its undo stack stay open and unchanged.
    Editor copy = {.data = d->data, .length = d->length, .dirty = true, .creating = true};
    int error = Editor_Save(&copy, path);
    if (!error) {
        free(copy.original);
        UsageCache_Invalidate();
        *refresh = true;
        snprintf(message, 320, "Copy saved. Still editing original.   %s", name);
    }
    return error;
}

const char *Menu_EditText(const char *path, bool creating, uint32_t *offset) {
    static const char *const tools[] = {
        "Add line above", "Add line below", "Split at cursor", "Join next line",
        "Insert tab", "Indent 4 spaces", "Outdent", "Backspace",
        "Duplicate line", "Delete line", "Go to line", "Save a copy"
    };
    static const char *const confirm[] = {"Keep editing", "Save and close", "Discard changes"};
    Editor d;
    int error = Editor_Open(&d, creating ? NULL : path);
    if (error)
        return editError(error);
    codeFont = FC_CreateFont();
    if (codeFont && (!FC_LoadFont(codeFont, RENDERER, "romfs:/res/DejaVuSansMono.ttf", 23,
                                  WHITE, TTF_STYLE_NORMAL) || FC_GetWidth(codeFont, "M") != CELL)) {
        FC_FreeFont(codeFont);
        codeFont = NULL;
    }
    Editor_Seek(&d, *offset);
    int top = 0, left = 0, dragY = 0, dragX = 0;
    int goal = -1;
    TouchInfo t = {0};
    bool refresh = false, redraw = true;
    char message[320] = "";
    Uint32 last = 0, repeat = 0;
    while (AppRunning()) {
        Uint32 now = SDL_GetTicks();
        if (redraw || now - last >= 1000) {
            int line = Editor_Line(&d), col = cursorCol(&d);
            top = SDL_clamp(top, line - ROWS + 1, line);
            left = SDL_clamp(left, col - COLS + 1, col);
            if (col < COLS && goal >= 0)
                left = 0;
            drawEditor(&d, path, top, left, col, message);
            last = now;
            redraw = false;
        }
        Input_Update();
        Touch_Process(&t);
        uint32_t k = Input_KeysDown();
        uint32_t arrows = KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_L | KEY_R;
        uint32_t held = Input_KeysHeld() & arrows;
        if (k & arrows)
            repeat = now + 320;
        else if (held && SDL_TICKS_PASSED(now, repeat)) {
            k |= held;
            repeat = now + 68;
        }
        bool tap = t.state == TouchEnded && t.tapType != TapNone;
        int x = t.firstTouch.px, y = t.firstTouch.py;
        int delta = 0;
        bool backspace = false, jump = false;
        if (t.state == TouchStart) {
            dragY = y;
            dragX = x;
        }
        bool dragging = t.state == TouchMoving && t.tapType == TapNone && y >= PAGE_Y && y < PAGE_END;
        if (dragging) {
            int px = t.prevTouch.px, py = t.prevTouch.py;
            if (abs(x - px) > abs(y - py)) {
                int shift = (dragX - px) / CELL;
                if (shift) {
                    dragX -= shift * CELL;
                    int line = SDL_min(top + (y - PAGE_Y) / LINE_H, (int)d.lines - 1);
                    int target = SDL_max(0, left + shift);
                    int anchor = SDL_clamp((x - GUTTER) / CELL, 0, COLS - 1);
                    setCol(&d, line, target + COLS - 1);
                    if (d.cursor == Editor_End(&d, line))
                        target = SDL_max(0, (int)cursorCol(&d) - COLS + 1);
                    left = target;
                    setCol(&d, line, left + anchor);
                    goal = -1;
                    redraw = true;
                }
                continue;
            }
            delta = (dragY - py) / LINE_H;
            dragY -= delta * LINE_H;
        }
        if (tap && y >= 40 && y < PAGE_Y)
            k = x < 160 ? KEY_B : x < 676 ? 0 : x < 865 ? KEY_ZL : x < 1068 ? KEY_ZR : KEY_PLUS;
        if (tap && y >= TOOLS_Y) {
            k = x < 248 ? KEY_A : x < 532 ? KEY_X : x < 903 ? KEY_Y : 0;
            backspace = x >= 903;
        } else if (tap && y >= PAGE_END) {
            jump = x >= 740 && x < 935;
            k = x < 935 ? 0 : x < 1084 ? KEY_L : KEY_R;
        }
        if (!k && !tap && !delta) {
            SDL_Delay(5);
            continue;
        }

        error = 0;
        redraw = true;
        message[0] = 0;
        if (k & (KEY_UP | KEY_DOWN | KEY_L | KEY_R))
            delta = k & KEY_L ? -ROWS : k & KEY_R ? ROWS : k & KEY_UP ? -1 : 1;
        if (delta) {
            if (goal < 0)
                goal = cursorCol(&d);
            int target = SDL_clamp((int)Editor_Line(&d) + delta, 0, (int)d.lines - 1);
            setCol(&d, target, goal);
            top = SDL_clamp(top + (dragging || abs(delta) > 1 ? delta : 0), 0, SDL_max(0, (int)d.lines - ROWS));
            continue;
        }
        goal = -1;
        bool close = (k & KEY_B) != 0;
        if (close) {
            if (!d.dirty)
                break;
            int choice = editChoice("Unsaved changes", confirm, 3);
            Touch_Init(&t);
            if (choice <= 0)
                continue;
            if (choice == 2)
                break;
            k = KEY_PLUS;
        }
        if (k & KEY_PLUS) {
            bool dirty = d.dirty;
            error = Editor_Save(&d, path);
            if (!error) {
                if (dirty)
                    UsageCache_Invalidate();
                refresh |= dirty;
                if (close)
                    break;
                if (d.backup[0])
                    snprintf(message, sizeof(message), "Saved. Backup   %s", Utils_Basename(d.backup));
                else
                    strcpy(message, dirty ? "Saved." : "No unsaved changes.");
            }
        } else if (k & (KEY_ZL | KEY_ZR)) {
            bool redo = (k & KEY_ZR) != 0;
            if (!Editor_Undo(&d, redo))
                strcpy(message, redo ? "Redo unavailable." : "Undo unavailable.");
        } else if (k & (KEY_A | KEY_X)) {
            error = editKeyboard(&d, (k & KEY_X) != 0, message);
            Touch_Init(&t);
        } else if ((k & KEY_Y) || backspace || jump) {
            int choice = jump ? 10 : backspace ? EDIT_BACKSPACE : editChoice("Line tools", tools, 12);
            if (choice == 10)
                goToLine(&d, message);
            else if (choice == 11)
                error = saveCopy(&d, &refresh, message);
            else if (choice >= 0)
                error = Editor_Command(&d, (EditAction)choice);
            Touch_Init(&t);
        } else if (k & KEY_LEFT) {
            if (d.cursor > d.bom)
                Editor_Seek(&d, d.cursor - 1);
        } else if (k & KEY_RIGHT)
            Editor_Seek(&d, nextChar(&d, d.cursor));
        else if (tap && y >= PAGE_Y && y < PAGE_END) {
            int line = top + (y - PAGE_Y) / LINE_H;
            if (line < (int)d.lines)
                setCol(&d, line, x < GUTTER ? 0 : left + (x - GUTTER + CELL / 2) / CELL);
        }
        if (error == EDIT_RECOVER) {
            refresh = true;
            snprintf(message, sizeof(message), "Restore original from   %s", Utils_Basename(d.backup));
        } else if (error)
            snprintf(message, sizeof(message), "%s", editError(error));
    }
    *offset = d.cursor;
    if (codeFont) {
        FC_FreeFont(codeFont);
        codeFont = NULL;
    }
    Editor_Close(&d);
    if (refresh) {
        Dirbrowse_PopulateFiles(false);
        Dirbrowse_Reveal(path);
    }
    return NULL;
}
