#include <stdio.h>

#include "config.h"

bool config_dark_theme, config_guide_seen;
int config_sort_by;
const int config_text_points[TEXT_SIZE_COUNT] = {16, 20, 25, 30, 36, 42, 48};
int config_text_size = TEXT_MEDIUM;

#define CONFIG_PATH "wiiu/WiiU-Shell/config.cfg"
#define CONFIG_FORMAT "theme = %d\nsortBy = %d\ntextSize = %d\nguideSeen = %d\n"

int Config_Save(bool dark, int sort) {
    FILE *file = fopen(CONFIG_PATH, "w");
    if (!file)
        return -1;
    int written = fprintf(file, CONFIG_FORMAT, dark, sort, config_text_points[config_text_size], config_guide_seen);
    return fclose(file) || written < 0 ? -1 : 0;
}

int Config_Load(void) {
    FILE *file = fopen(CONFIG_PATH, "r");
    if (!file)
        return Config_Save(false, 0);
    int dark, sort, size = 25, seen = 0;
    if (fscanf(file, CONFIG_FORMAT, &dark, &sort, &size, &seen) >= 2) {
        config_guide_seen = seen == 1;
        // test4 stored Small, Medium and Large as 0, 1 and 2.
        config_text_size = TEXT_MEDIUM;
        if (size >= 0 && size <= 2)
            config_text_size = TEXT_SMALL + size;
        else
            for (int i = 0; i < TEXT_SIZE_COUNT; ++i)
                if (config_text_points[i] == size)
                    config_text_size = i;
        config_dark_theme = dark != 0;
        config_sort_by = sort >= 0 && sort < 4 ? sort : 0;
    }
    return fclose(file);
}
