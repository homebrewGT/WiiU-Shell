#pragma once

#include "transfer.h"

void ProgressBar_DisplayProgress(const char *msg, const char *src, uint32_t offset, uint32_t size);

void ProgressBar_Transfer(const TransferProgress *p);
