#pragma once

#include "touch_helper.h"

void FileOptions_Shutdown(void);
void FileOptions_Notify(const char *message);
void FileOptions_ResetSelection(void);
void FileOptions_SelectAll(bool clear);
void FileOptions_ToggleSelection(void);
void FileOptions_DisplayClipboard(void);
bool FileOptions_HasClipboard(void);
void FileOptions_Paste(void);
void FileOptions_DisplayNotice(void);
void Menu_ControlDeleteDialog(uint32_t input, TouchInfo touchInfo);
void Menu_DisplayDeleteDialog(void);
void Menu_ControlOptions(uint32_t input, TouchInfo touchInfo);
void Menu_DisplayOptions(void);
