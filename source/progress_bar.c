#include "progress_bar.h"
#include "SDL_helper.h"
#include "common.h"
#include "config.h"
#include "textures.h"
#include "utils.h"
#include <inttypes.h>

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

void ProgressBar_Transfer(const TransferProgress *p) {
    static Uint32 lastDraw;
    Uint32 now = SDL_GetTicks();
    if (now - lastDraw < 80)
        return;
    lastDraw = now;
    SDL_Color ink = config_dark_theme ? WHITE : BLACK;
    SDL_Color accent = config_dark_theme ? TITLE_COLOUR_DARK : TITLE_COLOUR;
    SDL_Color track = config_dark_theme ? SELECTOR_COLOUR_DARK : SELECTOR_COLOUR_LIGHT;
    SDL_ClearScreen(RENDERER, config_dark_theme ? BLACK_BG : WHITE);
    SDL_DrawImage(RENDERER, config_dark_theme ? dialog_dark : dialog, 200, 200);
    char label[144], amount[32], total[32], speed[32];
    snprintf(label, sizeof(label), "%s     %d / %d", p->action, p->item, p->count);
    SDL_DrawLabel(Roboto, 255, 228, 615, accent, label, false);
    SDL_DrawLabel(Roboto, 255, 280, 770, ink, p->name, true);
    SDL_DrawRect(RENDERER, 255, 334, 770, 12, track);
    if (p->total) {
        double part = p->bytes >= p->total ? 1 : (double)p->bytes / p->total;
        SDL_DrawRect(RENDERER, 255, 334, (int)(770 * part), 12, accent);
        snprintf(label, sizeof(label), "%d%%", (int)(100 * part));
        SDL_DrawLabel(Roboto, 920, 228, 105, accent, label, false);
        Utils_GetSizeString(amount, p->bytes);
        Utils_GetSizeString(total, p->total);
        snprintf(label, sizeof(label), "%s  /  %s", amount, total);
        SDL_DrawLabel(Roboto_small, 255, 369, 332, ink, label, false);
        uint64_t rate, seconds;
        if (Transfer_Estimate(p, now, &rate, &seconds)) {
            Utils_GetSizeString(speed, rate);
            snprintf(label, sizeof(label), "%s/s     ETA  %" PRIu64 ":%02u:%02u", speed, seconds / 3600,
                     (unsigned)(seconds / 60 % 60), (unsigned)(seconds % 60));
            SDL_DrawLabel(Roboto_small, 600, 369, 425, ink, label, false);
        }
    } else
        SDL_DrawRect(RENDERER, 255 + (now / 4) % 650, 334, 120, 12, accent);
    if (strcmp(p->action, "Finishing move"))
        SDL_DrawLabel(Roboto_small, 255, 449, 770, ink, p->spaceUnknown ?
                      "B   Cancel transfer       SD free space unavailable" : "B   Cancel transfer", false);
    SDL_RenderPresent(RENDERER);
}
