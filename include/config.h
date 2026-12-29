#pragma once

#include <stdbool.h>

extern bool config_dark_theme;
extern int config_sort_by;
extern int config_text_size;

int Config_Save(bool config_dark_theme, int config_sort_by);
int Config_Load(void);