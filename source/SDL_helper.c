#include <stdio.h>
#include <string.h>
#include "SDL_helper.h"
#include "common.h"

void SDL_ClearScreen(SDL_Renderer *renderer, SDL_Color colour) {
    SDL_SetRenderDrawColor(renderer, colour.r, colour.g, colour.b, colour.a);
    SDL_RenderClear(renderer);
}

void SDL_DrawRect(SDL_Renderer *renderer, int x, int y, int w, int h, SDL_Color colour) {
    SDL_Rect rect;
    rect.x = x;
    rect.y = y;
    rect.w = w;
    rect.h = h;
    SDL_SetRenderDrawColor(RENDERER, colour.r, colour.g, colour.b, colour.a);
    SDL_RenderFillRect(RENDERER, &rect);
}

void SDL_DrawCircle(SDL_Renderer *renderer, int x, int y, int r, SDL_Color colour) {
    filledCircleRGBA(renderer, x, y, r, colour.r, colour.g, colour.b, colour.a);
    return;
}

void SDL_DrawText(SDL_Renderer *renderer, FC_Font *font, int x, int y, SDL_Color colour, const char *str) {
    FC_DrawColor(font, renderer, x, y, colour, "%s", str);
}

void SDL_DrawTextf(SDL_Renderer *renderer, FC_Font *font, int x, int y, SDL_Color colour, const char *text, ...) {
    char buffer[256];
    va_list args;
    va_start(args, text);
    vsnprintf(buffer, 256, text, args);
    SDL_DrawText(renderer, font, x, y, colour, buffer);
    va_end(args);
}

void SDL_LoadImage(SDL_Renderer *renderer, SDL_Texture **texture, char *path) {
    *texture = NULL;
    SDL_Surface *loaded_surface = NULL;
    loaded_surface = IMG_Load(path);

    if (loaded_surface) {
        Uint32 colorkey = SDL_MapRGB(loaded_surface->format, 0, 0, 0);
        SDL_SetColorKey(loaded_surface, SDL_TRUE, colorkey);
        *texture = SDL_CreateTextureFromSurface(renderer, loaded_surface);
    }

    SDL_FreeSurface(loaded_surface);
}

void SDL_DrawImage(SDL_Renderer *renderer, SDL_Texture *texture, int x, int y) {
    SDL_Rect position;
    position.x = x;
    position.y = y;
    SDL_QueryTexture(texture, NULL, NULL, &position.w, &position.h);
    SDL_RenderCopy(renderer, texture, NULL, &position);
}

void SDL_DrawImageScale(SDL_Renderer *renderer, SDL_Texture *texture, int x, int y, int w, int h) {
    SDL_Rect position;
    position.x = x;
    position.y = y;
    position.w = w;
    position.h = h;
    SDL_RenderCopy(renderer, texture, NULL, &position);
}

// Round the byte count down to a UTF-8 boundary before measuring or drawing.
static int shorten(char label[520], const char *text, int length, int keep,
                   bool keepEnd, const char *marker) {
    while (keep && (text[keepEnd ? length - keep : keep] & 0xc0) == 0x80)
        --keep;
    if (keepEnd)
        snprintf(label, 520, "%s%s", marker, text + length - keep);
    else
        snprintf(label, 520, "%.*s%s", keep, text, marker);
    return keep;
}

static int fitLabel(FC_Font *font, char label[520], const char *text, int width,
                    bool keepEnd, const char *marker) {
    int length = strlen(text);
    int low = 0, high = SDL_min(length, 512);
    while (low < high) {
        int mid = (low + high + 1) / 2;
        shorten(label, text, length, mid, keepEnd, marker);
        if (FC_GetWidth(font, "%s", label) <= width)
            low = mid;
        else
            high = mid - 1;
    }
    return shorten(label, text, length, low, keepEnd, marker);
}

void SDL_DrawLabel(FC_Font *font, int x, int y, int width, SDL_Color colour, const char *text, bool keepEnd) {
    if (FC_GetWidth(font, "%s", text) <= width) {
        SDL_DrawText(RENDERER, font, x, y, colour, text);
        return;
    }
    if (FC_GetWidth(font, "...") > width)
        return;
    char label[520];
    fitLabel(font, label, text, width, keepEnd, "...");
    SDL_DrawText(RENDERER, font, x, y, colour, label);
}

void SDL_DrawWrappedPath(FC_Font *font, int x, int y, int width, int height, SDL_Color colour, const char *text) {
    int lineHeight = FC_GetLineHeight(font);
    int step = lineHeight + 2;
    while (*text && height >= lineHeight) {
        if (height < step + lineHeight || FC_GetWidth(font, "%s", text) <= width) {
            SDL_DrawLabel(font, x, y, width, colour, text, true);
            return;
        }
        char line[520];
        int used = fitLabel(font, line, text, width, false, "");
        if (!used)
            return;
        // Prefer a folder boundary when it still leaves room for the tail.
        char *slash = strrchr(line, '/');
        if (slash && (slash - line + 1 >= used / 2 ||
                      FC_GetWidth(font, "%s", text + (slash - line) + 1) <= width)) {
            used = slash - line + 1;
            line[used] = 0;
        }
        SDL_DrawText(RENDERER, font, x, y, colour, line);
        text += used;
        y += step;
        height -= step;
    }
}
