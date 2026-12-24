#include "progress_bar.h"
#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "textures.h"

void ProgressBar_DisplayProgress(const char *msg, const char *src, uint32_t offset, uint32_t size) {
    static Uint32 lastDraw;
    Uint32 now = SDL_GetTicks();
    if (!size || now - lastDraw < 80)
        return;
    lastDraw = now;
    SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);

    int width = 0, height = 0;
    SDL_QueryTexture(config_dark_theme ? dialog_dark : dialog, NULL, NULL, &width, &height);

    SDL_DrawImage(RENDERER, config_dark_theme ? dialog_dark : dialog, ((1280 - (width)) / 2), ((720 - (height)) / 2));

    SDL_DrawText(RENDERER, Roboto, ((1280 - (width)) / 2) + 80, ((720 - (height)) / 2) + 45, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR, msg);

    SDL_DrawLabel(Roboto, (1280 - width) / 2 + 80, (720 - height) / 2 + 111, 720,
                  config_dark_theme ? TEXT_MIN_COLOUR_DARK : TEXT_MIN_COLOUR_LIGHT, src, true);

    SDL_DrawRect(RENDERER, ((1280 - (width)) / 2) + 80, ((720 - (height)) / 2) + 178, 720, 12, config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT);
    SDL_DrawRect(RENDERER, ((1280 - (width)) / 2) + 80, ((720 - (height)) / 2) + 178, (double) offset / (double) size * 720.0, 12, config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR);

    if (strcmp(msg, "Extracting") && strcmp(msg, "Finishing move"))
        SDL_DrawText(RENDERER, Roboto_small, (1280 - width) / 2 + 80, (720 - height) / 2 + 211,
                     config_dark_theme ? WHITE : BLACK, "B   Cancel transfer");
    SDL_RenderPresent(RENDERER);
}