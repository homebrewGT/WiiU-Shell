#pragma once

#include <stdbool.h>
#include <stdint.h>

// Synchronous. Pass NULL for capacity during transfer checks.
bool Storage_Query(uint64_t *available, uint64_t *capacity);

void Storage_Refresh(void);
const char *Storage_Label(void);
void Storage_Shutdown(void);
