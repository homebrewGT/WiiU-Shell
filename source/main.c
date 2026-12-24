#include <proc_ui/procui.h>
#include <romfs-wiiu.h>
#include <stdio.h>
#include <whb/proc.h>

#include "common.h"
#include "config.h"
#include "fs.h"
#include "dirbrowse.h"
#include "menu_main.h"
#include "state.h"
#include "textures.h"
#include "utils.h"

#include <coreinit/memory.h>

#define SCREEN_COLOR_BLACK ((SDL_Color){.r = 0x00, .g = 0x00, .b = 0x00, .a = 0xFF})

#ifdef DEBUG

#include <sys/iosupport.h>
#include <unistd.h>
#include <whb/log.h>
#include <whb/log_udp.h>

static devoptab_t dotab_stdout;
static ssize_t wiiu_log_write(struct _reent *r, void *fd, const char *ptr, size_t len) {
    WHBLogPrintf("%*.*s", len, len, ptr);
    return len;
}

#endif


#define LAST_DIR "wiiu/WiiU-Shell/lastdir.txt"
static char startDirectory[sizeof(cwd)];

static void Term_Services(void) {
    if (cwd[0] && strcmp(cwd, startDirectory)) {
        FILE *file = fopen(LAST_DIR, "w");
        if (file) {
            fputs(cwd, file);
            fclose(file);
        }
    }
    free(listing.items);
    Textures_Free();

    FC_FreeFont(Roboto_small);
    FC_FreeFont(Roboto);
    FC_FreeFont(Roboto_large);
    TTF_Quit();

    Mix_CloseAudio();
    Mix_Quit();

    IMG_Quit();
    SDL_DestroyRenderer(RENDERER);
    SDL_DestroyWindow(WINDOW);

#ifdef DEBUG
    WHBLogUdpDeinit();
#endif

    SDL_Quit();
    romfsExit();
}

static bool Init_Services(void) {
    initState();
    romfsInit();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER))
        return false;

#ifdef DEBUG
    WHBLogUdpInit();
    memset(&dotab_stdout, 0, sizeof(devoptab_t));
    dotab_stdout.name = "stdout_udp";
    dotab_stdout.write_r = &wiiu_log_write;
    devoptab_list[STD_OUT] = &dotab_stdout;
    devoptab_list[STD_ERR] = &dotab_stdout;
#endif

    WINDOW = SDL_CreateWindow(NULL, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 0, 0, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!WINDOW)
        return false;
    RENDERER = SDL_CreateRenderer(WINDOW, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    if (!RENDERER)
        return false;
    SDL_RenderSetLogicalSize(RENDERER, 1280, 720);

    SDL_SetRenderDrawBlendMode(RENDERER, SDL_BLENDMODE_BLEND);

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "2");

    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);

    Mix_Init(MIX_INIT_FLAC | MIX_INIT_MOD | MIX_INIT_MP3 | MIX_INIT_OGG | MIX_INIT_MID);
    Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, MIX_DEFAULT_CHANNELS, 4096);

    void *fontData = NULL;
    uint32_t fontSize = 0;
    if (!OSGetSharedData(OS_SHAREDDATATYPE_FONT_STANDARD, 0, &fontData, &fontSize) || TTF_Init())
        return false;
    Roboto_large = FC_CreateFont();
    Roboto = FC_CreateFont();
    Roboto_small = FC_CreateFont();
    if (!Roboto_large || !Roboto || !Roboto_small)
        return false;
    if (!FC_LoadFont_RW(Roboto_large, RENDERER, SDL_RWFromMem(fontData, fontSize), 1, 30, SCREEN_COLOR_BLACK, TTF_STYLE_NORMAL))
        return false;
    if (!FC_LoadFont_RW(Roboto, RENDERER, SDL_RWFromMem(fontData, fontSize), 1, 25, SCREEN_COLOR_BLACK, TTF_STYLE_NORMAL))
        return false;
    if (!FC_LoadFont_RW(Roboto_small, RENDERER, SDL_RWFromMem(fontData, fontSize), 1, 20, SCREEN_COLOR_BLACK, TTF_STYLE_NORMAL))
        return false;

    Textures_Load();

    FS_RecursiveMakeDir("wiiu/WiiU-Shell/");

    strcpy(cwd, START_PATH);
    FILE *file = fopen(LAST_DIR, "r");
    if (file) {
        if (fgets(startDirectory, sizeof(startDirectory), file)) {
            startDirectory[strcspn(startDirectory, "\r\n")] = 0;
            if (!strncmp(startDirectory, ROOT_PATH, strlen(ROOT_PATH)) &&
                startDirectory[strlen(startDirectory) - 1] == '/' &&
                !strstr(startDirectory, "/../") && FS_DirExists(startDirectory))
                strcpy(cwd, startDirectory);
        }
        fclose(file);
    }
    Config_Load();
    return true;
}

int main(int argc, char **argv) {
    if (Init_Services())
        Menu_Main();
    Term_Services();
    if (isAroma())
        ProcUIShutdown();
    else
        WHBProcShutdown();
    return 0;
}
