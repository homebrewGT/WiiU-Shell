#include "controls.h"
#include "common.h"

static SDL_Texture *sheet;
static const char *fallback[] = {"A","B","X","Y","L","R","ZL","ZR","+","-","D","UD","LR","O"};

void Controls_Load(void) {
    SDL_LoadImage(RENDERER, &sheet, "romfs:/res/drawable/controls.png");
}

void Controls_Free(void) {
    SDL_DestroyTexture(sheet);
    sheet = NULL;
}

static void sprite(int col, int row, int x, int y, int h, SDL_Color color) {
    int w = (h * 64 + 26) / 52;
    SDL_Rect src = {col * 64, row * 52, 64, 52};
    SDL_Rect dst = {x - w / 2, y - h / 2, w, h};
    SDL_SetTextureColorMod(sheet, color.r, color.g, color.b);
    SDL_RenderCopy(RENDERER, sheet, &src, &dst);
}

void Pad_Draw(PadButton key, int centerX, int centerY, int height) {
    if (sheet)
        sprite(key, 0, centerX, centerY, height, WHITE);
    else {
        SDL_DrawRect(RENDERER, centerX - 19, centerY - 15, 38, 30, STATUS_BAR_DARK);
        SDL_DrawText(RENDERER, Roboto_small, centerX - FC_GetWidth(Roboto_small, "%s", fallback[key]) / 2,
                     centerY - FC_GetLineHeight(Roboto_small) / 2, WHITE, fallback[key]);
    }
}

void Pad_Hint(PadButton key, int x, int centerY, int width, FC_Font *font, SDL_Color ink, const char *label) {
    int h = font == Roboto_small ? 36 : 42;
    int w = key >= PAD_L && key <= PAD_ZR ? h + 8 : h;
    Pad_Draw(key, x + w / 2, centerY, h);
    SDL_DrawLabel(font, x + w + 9, centerY - FC_GetLineHeight(font) / 2, width - w - 9, ink, label, false);
}

void Pad_Action(int action, int centerX, int centerY, SDL_Color ink) {
    if (sheet)
        sprite(action, 1, centerX, centerY, 44, ink);
}
