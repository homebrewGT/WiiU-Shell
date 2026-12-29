#pragma once

#include <SDL_helper.h>

typedef enum {
    PAD_A, PAD_B, PAD_X, PAD_Y, PAD_L, PAD_R, PAD_ZL, PAD_ZR,
    PAD_PLUS, PAD_MINUS, PAD_DPAD, PAD_VERTICAL, PAD_HORIZONTAL, PAD_STICK
} PadButton;

void Controls_Load(void);
void Controls_Free(void);
void Pad_Draw(PadButton key, int centerX, int centerY, int height);
void Pad_Hint(PadButton key, int x, int centerY, int width, FC_Font *font, SDL_Color ink, const char *label);
void Pad_Action(int action, int centerX, int centerY, SDL_Color ink);
