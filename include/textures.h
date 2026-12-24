#pragma once

#include <SDL2/SDL.h>

extern SDL_Texture *icon_app, *icon_archive, *icon_audio, *icon_dir, *icon_file, *icon_image, *icon_text, *icon_dir_dark,
        *icon_check, *icon_uncheck, *icon_check_dark, *icon_uncheck_dark, *icon_radio_off, *icon_radio_on,
        *icon_radio_dark_off, *icon_radio_dark_on, *icon_toggle_on, *icon_toggle_dark_on, *icon_toggle_off,
        *dialog, *options_dialog, *properties_dialog, *dialog_dark, *options_dialog_dark, *properties_dialog_dark,
        *bg_header, *icon_settings, *icon_sd, *icon_settings_dark, *icon_sd_dark,
        *default_artwork, *default_artwork_blur, *btn_play, *btn_pause, *btn_rewind, *btn_forward,
        *btn_repeat, *btn_shuffle, *btn_repeat_overlay, *btn_shuffle_overlay, *icon_lock,
        *icon_nav_drawer, *icon_actions, *icon_back,
        *battery_20, *battery_30, *battery_50, *battery_50_charging,
        *battery_80,
        *battery_full, *battery_low, *battery_unknown;

void Textures_Load(void);
void Textures_LoadMusic(void);
void Textures_Free(void);