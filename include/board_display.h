#pragma once

#include <heltec-eink-modules.h>

#include "config.h"

#if defined(SLEEPYINK_DISPLAY_V1_2)
using BoardDisplay = EInkDisplay_WirelessPaperV1_2;
#elif defined(SLEEPYINK_DISPLAY_V1_1)
using BoardDisplay = EInkDisplay_WirelessPaperV1_1;
#elif defined(SLEEPYINK_DISPLAY_V1)
using BoardDisplay = EInkDisplay_WirelessPaperV1;
#else
using BoardDisplay = EInkDisplay_WirelessPaperV1_1_1;
#endif
