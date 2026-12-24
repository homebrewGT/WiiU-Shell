#pragma once

#include "clipboard.h"

// The caller owns the UI. Returning false from service requests a stop
// at the next safe point. Only one modal transfer may run at a time.
int Transfer_Run(Clipboard *clip, const char *destination, CopyProgress service);
