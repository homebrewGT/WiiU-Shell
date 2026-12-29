#pragma once

#include <stdbool.h>

bool OSK_Display(const char *title, const char *initial, char result[256]);

// Accepted empty input lets the editor request explicit deletion confirmation.
bool OSK_Edit(const char *title, const char *initial, char result[256]);
