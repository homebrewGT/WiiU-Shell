// Run against SDL's software renderer. The console substitutes its shared font.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "text_reader.h"

SDL_Renderer *RENDERER;
void debugPrintf(const char *fmt, ...) { (void)fmt; }
static SDL_Surface *surface;
static FC_Font *font;

static void checkBounds(int x, int y, int w, int h, bool twoLines) {
    SDL_RenderPresent(RENDERER);
    int first = surface->h, last = -1;
    for (int row = 0; row < surface->h; ++row) {
        Uint32 *pixels = (Uint32 *)((Uint8 *)surface->pixels + row * surface->pitch);
        for (int col = 0; col < surface->w; ++col) {
            if (!(pixels[col] & 0x00ffffff))
                continue;
            assert(col >= x && col < x + w && row >= y && row < y + h);
            first = SDL_min(first, row);
            last = row;
        }
    }
    assert(last >= first);
    if (twoLines)
        assert(last - first >= FC_GetLineHeight(font));
    SDL_ClearScreen(RENDERER, BLACK);
}

int main(void) {
    assert(!SDL_Init(0) && !TTF_Init());
    surface = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888);
    assert(surface);
    RENDERER = SDL_CreateSoftwareRenderer(surface);
    assert(RENDERER);
    font = FC_CreateFont();
    assert(font && FC_LoadFont(font, RENDERER, "romfs/res/Roboto-Regular.ttf", 20, WHITE, TTF_STYLE_NORMAL));
    SDL_ClearScreen(RENDERER, BLACK);
    const char *name = "2026-12-24_14.43.58.816_TV.png";
    const char *parent = "/vol/external01/wiiu/screenshots/000500001010EC00 (MARIO KART 8)/";
    SDL_DrawLabel(font, 292, 166, 936, WHITE, name, false);
    checkBounds(292, 166, 936, 58, false);
    SDL_DrawWrappedPath(font, 292, 216, 936, 58, WHITE, parent);
    checkBounds(292, 216, 936, 58, false);
    // Constrain the same path so even a narrow host font needs a line break.
    SDL_DrawWrappedPath(font, 292, 216, 430, 58, WHITE, parent);
    checkBounds(292, 216, 430, 58, true);
    char path[512];
    memset(path, 'W', sizeof(path) - 1);
    path[511] = 0;
    SDL_DrawWrappedPath(font, 52, 164, 1176, 460, WHITE, path);
    checkBounds(52, 164, 1176, 460, true);
    SDL_DrawWrappedPath(font, 292, 216, 936, 58, WHITE, path);
    checkBounds(292, 216, 936, 58, true);
    for (int i = 0; i < 510; i += 6)
        memcpy(path + i, "é%界", 6);
    path[510] = 0;
    SDL_DrawLabel(font, 110, 54, 610, WHITE, path, true);
    checkBounds(110, 54, 610, 58, false);
    SDL_DrawLabel(font, 170, 160, 920, WHITE, path, false);
    checkBounds(170, 160, 920, 58, false);
    SDL_DrawLabel(font, 255, 160, 934, WHITE, path, true);
    checkBounds(255, 160, 934, 48, false);
    SDL_DrawLabel(font, 365, 444, 806, WHITE, path, true);
    checkBounds(365, 444, 806, 56, false);
    assert(FC_GetWidth(font, "1023.99 MB  /  1023.99 GB") <= 332);
    assert(FC_GetWidth(font, "1023.99 KB/s     ETA  120:59:59") <= 425);
    SDL_DrawLabel(font, 600, 369, 425, WHITE, "1023.99 KB/s     ETA  120:59:59", false);
    checkBounds(600, 369, 425, 36, false);
    assert(FC_GetWidth(font, "ZR   Clear marks") <= 190);
    assert(FC_GetWidth(font, "256 of 65535 selected") <= 320);
    assert(FC_GetWidth(font, "SD   1023.99 GB free of 1023.99 GB") <= 480);
    SDL_DrawLabel(font, 24, 7, 320, WHITE, "256 of 65535 selected", false);
    checkBounds(24, 7, 320, 33, false);
    SDL_DrawLabel(font, 455, 7, 480, WHITE, "SD   1023.99 GB free of 1023.99 GB", false);
    checkBounds(455, 7, 480, 33, false);
    FC_FreeFont(font);
    // Verify that the largest full page of each size stays above the footer.
    for (int size = 0; size < TEXT_SIZE_COUNT; ++size) {
        font = FC_CreateFont();
        assert(font && FC_LoadFont(font, RENDERER, "romfs/res/Roboto-Regular.ttf",
                                   config_text_points[size], WHITE, TTF_STYLE_NORMAL));
        int step = FC_GetLineHeight(font) + 7;
        int rows = SDL_clamp((644 - 158) / step, 1, TEXT_ROWS);
        for (int i = 0; i < rows; ++i)
            SDL_DrawText(RENDERER, font, 48, 158 + i * step, WHITE, "Ágj 100% reader test");
        checkBounds(48, 158, 1184, 644 - 158, true);
        if (size == TEXT_MEDIUM) {
            assert(FC_GetWidth(font, "Storage analyzer") <= 282);
            assert(FC_GetWidth(font, "Y   Apply to all     OFF") <= 440);
            SDL_DrawLabel(font, 98, 220, 778, WHITE, path, true);
            checkBounds(98, 220, 778, 43, false);
            assert(FC_GetWidth(font, "Keep both (copy)") <= 250);
            assert(FC_GetWidth(font, "Y   Bookmark folder") <= 295);
            SDL_DrawLabel(font, 615, 125, 295, WHITE, "Y   Bookmark folder", false);
            checkBounds(615, 125, 295, 56, false);
        }
        FC_FreeFont(font);
    }
    SDL_DestroyRenderer(RENDERER);
    SDL_FreeSurface(surface);
    TTF_Quit();
    SDL_Quit();
    puts("Text layout bounds passed");
}
