#pragma once
#include <stdint.h>

char *Utils_Basename(const char *filename);
void Utils_GetSizeString(char *string, uint32_t size);
void Utils_SetMax(int *set, int value, int max);
void Utils_SetMin(int *set, int value, int min);
void debugInit();
void debugPrintf(const char *str, ...);