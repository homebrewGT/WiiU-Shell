#include "common.h"


SDL_Window *WINDOW;
SDL_Renderer *RENDERER = NULL;
FC_Font *Roboto_large = NULL;
FC_Font *Roboto = NULL;
FC_Font *Roboto_small = NULL;

int MENU_DEFAULT_STATE;
int BROWSE_STATE;

char cwd[512];
