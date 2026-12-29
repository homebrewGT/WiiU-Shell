#pragma once

#include <stdbool.h>

extern bool config_dark_theme, config_guide_seen;
extern int config_sort_by;
enum { TEXT_XS, TEXT_SMALL, TEXT_MEDIUM, TEXT_LARGE, TEXT_XL, TEXT_XXL, TEXT_XXXL, TEXT_SIZE_COUNT };
extern const int config_text_points[TEXT_SIZE_COUNT];
extern int config_text_size;

int Config_Save(bool config_dark_theme, int config_sort_by);
int Config_Load(void);