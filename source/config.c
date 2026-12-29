#include <stdio.h>

#include "config.h"

bool config_dark_theme;
int config_sort_by;
int config_text_size = 1;

#define CONFIG_PATH "wiiu/WiiU-Shell/config.cfg"
#define CONFIG_FORMAT "theme = %d\nsortBy = %d\ntextSize = %d\n"

int Config_Save(bool dark, int sort) {
    FILE *file = fopen(CONFIG_PATH, "w");
    if (!file)
        return -1;
    int written = fprintf(file, CONFIG_FORMAT, dark, sort, config_text_size);
    return fclose(file) || written < 0 ? -1 : 0;
}

int Config_Load(void) {
    FILE *file = fopen(CONFIG_PATH, "r");
    if (!file)
        return Config_Save(false, 0);
    int dark, sort, size = 1;
    if (fscanf(file, CONFIG_FORMAT, &dark, &sort, &size) >= 2) {
        config_text_size = size >= 0 && size <= 2 ? size : 1;
        config_dark_theme = dark != 0;
        config_sort_by = sort >= 0 && sort < 4 ? sort : 0;
    }
    return fclose(file);
}
