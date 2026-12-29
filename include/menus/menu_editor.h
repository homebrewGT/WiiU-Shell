#pragma once
#include <stdbool.h>
#include <stdint.h>

// Returns a message if the document cannot be opened.
const char *Menu_EditText(const char *path, bool creating, uint32_t *offset);
