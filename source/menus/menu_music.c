#include <dirent.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include <whb/proc.h>

#include "SDL_helper.h"
#include "common.h"
#include "controls.h"
#include "dirbrowse.h"
#include "fs.h"
#include "input_helper.h"
#include "menu_music.h"
#include "state.h"
#include "status_bar.h"
#include "textures.h"
#include "touch_helper.h"
#include "utils.h"

#define MUSIC_GENRE_COLOUR     SDL_MakeColour(97, 97, 97, 255)
#define MUSIC_STATUS_BG_COLOUR SDL_MakeColour(43, 53, 61, 255)
#define MUSIC_SEPARATOR_COLOUR SDL_MakeColour(34, 41, 48, 255)

typedef enum {
    MUSIC_STATE_NONE,   // 0
    MUSIC_STATE_REPEAT, // 1
    MUSIC_STATE_SHUFFLE // 2
} Music_State;

static int selection, state;
static Mix_Music *audio;
static bool isPlaying;

static void Music_Play(const char *path) {
    audio = Mix_LoadMUS(path);
    if (audio && Mix_PlayMusic(audio, 0) != 0) {
        Mix_FreeMusic(audio);
        audio = NULL;
    }
    isPlaying = audio != NULL;
}

static void Music_HandleNext(bool forward, int mode) {
    int index = selection;
    if (mode == MUSIC_STATE_NONE)
        index = Listing_Next(&listing, selection, FILE_AUDIO, forward);
    else if (mode == MUSIC_STATE_SHUFFLE) {
        int choices = 0;
        for (int i = 0; i < listing.count; ++i)
            if (i != selection && listing.items[i].kind == FILE_AUDIO) {
                ++choices;
                if (rand() % choices == 0)
                    index = i;
            }
    }
    char path[512];
    if (index < 0 || !Listing_MakePath(path, cwd, listing.items[index].name))
        return;
    selection = index;
    Mix_HaltMusic();
    Mix_FreeMusic(audio);
    Music_Play(path);
}

static void Music_HandlePause(bool *status) {
    if (*status) {
        Mix_PauseMusic();
        *status = false;
    } else {
        Mix_ResumeMusic();
        *status = true;
    }
}

void Menu_PlayMusic(char *path) {
    Textures_LoadMusic();
    selection = browserView.selected;
    srand((unsigned)time(NULL));
    Music_Play(path);

    int title_height = FC_GetLineHeight(Roboto_large);

    int btn_width = 0, btn_height = 0;
    SDL_QueryTexture(btn_pause, NULL, NULL, &btn_width, &btn_height);

    TouchInfo touchInfo;
    Touch_Init(&touchInfo);

    bool locked = false;

    while (audio && AppRunning()) {
        SDL_ClearScreen(RENDERER, MUSIC_STATUS_BG_COLOUR);

        SDL_DrawImage(RENDERER, default_artwork_blur, 0, 0);
        SDL_DrawRect(RENDERER, 0, 0, 1280, 40, MUSIC_GENRE_COLOUR);      // Status bar
        SDL_DrawRect(RENDERER, 0, 140, 1280, 1, MUSIC_SEPARATOR_COLOUR); // Separator

        if (locked)
            SDL_DrawImage(RENDERER, icon_lock, 5, 3);

        SDL_DrawImage(RENDERER, icon_back, 40, 66);

        SDL_DrawLabel(Roboto_large, 128, 40 + ((100 - title_height) / 2), 1132, WHITE, listing.items[selection].name, false);

        SDL_DrawRect(RENDERER, 0, 141, 560, 560, MUSIC_GENRE_COLOUR); // Draw album art background
        SDL_DrawImage(RENDERER, default_artwork, 0, 141);             // Default album art

        SDL_DrawRect(RENDERER, 570, 141, 710, 559, SDL_MakeColour(45, 48, 50, 255)); // Draw info box (outer)
        SDL_DrawRect(RENDERER, 575, 146, 700, 549, SDL_MakeColour(46, 49, 51, 255)); // Draw info box (inner)

        /*if (strlen(ID3.artist) != 0)
			SDL_DrawText(RENDERER, Roboto_large, 590, 161, WHITE, ID3.artist);
		if (strlen(ID3.album) != 0)
			SDL_DrawText(RENDERER, Roboto_large, 590, 201, WHITE, ID3.album);
		if (strlen(ID3.year) != 0)
			SDL_DrawText(RENDERER, Roboto_large, 590, 241, WHITE, ID3.year);
		if (strlen(ID3.genre) != 0)
			SDL_DrawText(RENDERER, Roboto_large, 590, 281, WHITE, ID3.genre);*/

        SDL_DrawCircle(RENDERER, 615 + ((710 - btn_width) / 2), 186 + ((559 - btn_height) / 2), 80, SDL_MakeColour(98, 100, 101, 255));   // Render outer circle
        SDL_DrawCircle(RENDERER, (615 + ((710 - btn_width) / 2)), (186 + ((559 - btn_height) / 2)), 60, SDL_MakeColour(46, 49, 51, 255)); // Render inner circle

        if (isPlaying)
            SDL_DrawImage(RENDERER, btn_pause, 570 + ((710 - btn_width) / 2), 141 + ((559 - btn_height) / 2)); // Playing
        else
            SDL_DrawImage(RENDERER, btn_play, 570 + ((710 - btn_width) / 2), 141 + ((559 - btn_height) / 2)); // Paused

        SDL_DrawImage(RENDERER, btn_rewind, (560 + ((710 - btn_width) / 2)) - (btn_width * 2), 141 + ((559 - btn_height) / 2));                                                                                                                           // Rewind
        SDL_DrawImage(RENDERER, btn_forward, (580 + ((710 - btn_width) / 2)) + (btn_width * 2), 141 + ((559 - btn_height) / 2));                                                                                                                          // Forward
        SDL_DrawImageScale(RENDERER, state == MUSIC_STATE_SHUFFLE ? btn_shuffle_overlay : btn_shuffle, (590 + ((710 - (btn_width - 10)) / 2)) - ((btn_width - 10) * 2), 141 + ((559 - (btn_height - 10)) / 2) + 90, (btn_width - 10), (btn_height - 10)); // Shuffle
        SDL_DrawImageScale(RENDERER, state == MUSIC_STATE_REPEAT ? btn_repeat_overlay : btn_repeat, (550 + ((710 - (btn_width - 10)) / 2)) + ((btn_width - 10) * 2), 141 + ((559 - (btn_height - 10)) / 2) + 90, (btn_width - 10), (btn_height - 10));    // Repeat
        Pad_Hint(PAD_L, 590, 647, 128, Roboto_small, WHITE, "Prev");
        Pad_Hint(PAD_A, 737, 647, 140, Roboto_small, WHITE, Mix_PausedMusic() ? "Play" : "Pause");
        Pad_Hint(PAD_R, 897, 647, 140, Roboto_small, WHITE, "Next");
        Pad_Hint(PAD_B, 1090, 647, 155, Roboto_small, WHITE, "Back");
        Pad_Hint(PAD_X, 634, 225, 235, Roboto_small, WHITE, "Shuffle");
        Pad_Hint(PAD_Y, 964, 225, 235, Roboto_small, WHITE, "Repeat");
        StatusBar_DisplayTime();

        SDL_RenderPresent(RENDERER);

        Uint32 lastDraw = SDL_GetTicks();
        while (AppRunning()) {
            Input_Update();
            Touch_Process(&touchInfo);
            if (Input_KeysDown() || touchInfo.state == TouchEnded || !Mix_PlayingMusic() ||
                SDL_GetTicks() - lastDraw >= 1000)
                break;
            SDL_Delay(8);
        }
        uint32_t kDown = Input_KeysDown();
        if (!Mix_PlayingMusic()) {
            if (state == MUSIC_STATE_NONE)
                break;
            Music_HandleNext(true, state);
            continue;
        }

        if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
            if (tapped_inside(touchInfo, 577, 606, 726, 690))
                kDown |= KEY_L;
            else if (tapped_inside(touchInfo, 727, 606, 886, 690))
                kDown |= KEY_A;
            else if (tapped_inside(touchInfo, 887, 606, 1058, 690))
                kDown |= KEY_R;
            else if (tapped_inside(touchInfo, 1059, 606, 1279, 690))
                kDown |= KEY_B;
            else if (tapped_inside(touchInfo, 590, 170, 888, 269))
                kDown |= KEY_X;
            else if (tapped_inside(touchInfo, 925, 170, 1243, 269))
                kDown |= KEY_Y;
            if (kDown)
                Touch_Init(&touchInfo);
        }
        if (kDown & KEY_B) {
            Mix_HaltMusic();
            break;
        }

        if (kDown & KEY_A)
            Music_HandlePause(&isPlaying);

        if (kDown & KEY_Y) {
            if (state == MUSIC_STATE_REPEAT)
                state = MUSIC_STATE_NONE;
            else
                state = MUSIC_STATE_REPEAT;
        } else if (kDown & KEY_X) {
            if (state == MUSIC_STATE_SHUFFLE)
                state = MUSIC_STATE_NONE;
            else
                state = MUSIC_STATE_SHUFFLE;
        }

        if (!locked) {
            if ((kDown & KEY_LEFT) || (kDown & KEY_L)) {
                Music_HandleNext(false, MUSIC_STATE_NONE);
            } else if ((kDown & KEY_RIGHT) || (kDown & KEY_R)) {
                Music_HandleNext(true, MUSIC_STATE_NONE);
            }
        }

        if (touchInfo.state == TouchEnded && touchInfo.tapType != TapNone) {
            if (tapped_inside(touchInfo, 40, 66, 108, 114)) {
                Mix_HaltMusic();
                break;
            }

            if (tapped_inside(touchInfo, 570 + ((710 - btn_width) / 2), 141 + ((559 - btn_height) / 2), (570 + ((710 - btn_width) / 2)) + btn_width, (141 + ((559 - btn_height) / 2) + btn_height)))
                Music_HandlePause(&isPlaying);
            else if (tapped_inside(touchInfo, (590 + ((710 - (btn_width - 10)) / 2)) - ((btn_width - 10) * 2), 141 + ((559 - (btn_height - 10)) / 2) + 90, ((590 + ((710 - (btn_width - 10)) / 2)) - ((btn_width - 10) * 2)) + (btn_width - 10), (141 + ((559 - (btn_height - 10)) / 2) + 90) + (btn_height - 10))) {
                if (state == MUSIC_STATE_SHUFFLE)
                    state = MUSIC_STATE_NONE;
                else
                    state = MUSIC_STATE_SHUFFLE;
            } else if (tapped_inside(touchInfo, (550 + ((710 - (btn_width - 10)) / 2)) + ((btn_width - 10) * 2), 141 + ((559 - (btn_height - 10)) / 2) + 90, ((550 + ((710 - (btn_width - 10)) / 2)) + ((btn_width - 10) * 2)) + (btn_width - 10), (141 + ((559 - (btn_height - 10)) / 2) + 90) + (btn_height - 10))) {
                if (state == MUSIC_STATE_REPEAT)
                    state = MUSIC_STATE_NONE;
                else
                    state = MUSIC_STATE_REPEAT;
            }

            if (!locked) {
                if (tapped_inside(touchInfo, (570 + ((710 - btn_width) / 2)) - (btn_width * 2), 141 + ((559 - btn_height) / 2), (570 + ((710 - btn_width) / 2)) - (btn_width * 2) + btn_width, (141 + ((559 - btn_height) / 2) + btn_height))) {
                    Music_HandleNext(false, MUSIC_STATE_NONE);
                } else if (tapped_inside(touchInfo, (570 + ((710 - btn_width) / 2)) + (btn_width * 2), 141 + ((559 - btn_height) / 2), (570 + ((710 - btn_width) / 2)) + (btn_width * 2) + btn_width, (141 + ((559 - btn_height) / 2) + btn_height))) {
                    Music_HandleNext(true, MUSIC_STATE_NONE);
                }
            }
        }
    }

    Mix_HaltMusic();
    Mix_FreeMusic(audio);
    audio = NULL;
    MENU_DEFAULT_STATE = MENU_STATE_HOME;
}
