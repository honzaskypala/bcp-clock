// The modes of the build in the order of switching, shared by the devices
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <buildfeatures.h>
#include "mode.h"
#if BCP_MODE_BCP
#include "bcpmode.h"
#endif
#if BCP_MODE_OFFLINE
#include "offlinemode.h"
#endif
#if BCP_MODE_CHESS
#include "chessmode.h"
#endif

// Include only from the main.cpp of a device (one copy of the list)
static Mode *const modes[] = {
#if BCP_MODE_BCP
    &bcpMode,
#endif
#if BCP_MODE_OFFLINE
    &offlineMode,
#endif
#if BCP_MODE_CHESS
    &chessMode,
#endif
};
static constexpr int MODE_COUNT = sizeof(modes) / sizeof(modes[0]);
