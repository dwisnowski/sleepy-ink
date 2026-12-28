#pragma once

#include "credentials.h"

// How long to sleep between refreshes
static const uint64_t SLEEP_SECONDS = 60ULL * 60ULL;  // 1 hour

// Wi-Fi give-up time before showing an error and sleeping anyway
static const uint32_t WIFI_TIMEOUT_MS = 20000;

// Plotter mode (pio run -e plotter): the pen draws a little more on every wake
static const uint64_t PLOT_WAKE_SECONDS = 30;             // time between pen moves
static const float PLOT_PX_PER_WAKE = 12.0f;              // pen travel per wake, in pixels
static const uint32_t PLOT_MAX_WAKES = 720;               // long drawings speed up to finish within 6 h
static const uint32_t PLOT_FULL_REFRESH_EVERY = 60;       // full refresh (one flash) every 30 min clears ghosting
static const uint64_t PLOT_HOLD_SECONDS = 2ULL * 3600ULL; // finished drawing stays up this long

// Pick ONE display driver for your board revision:
//   V1.2 / V1.1.1  -> EInkDisplay_WirelessPaperV1_1_1  (most common newer boards)
//   V1.1           -> EInkDisplay_WirelessPaperV1_1
//   V1.0           -> EInkDisplay_WirelessPaperV1
//   V1.2 explicit  -> EInkDisplay_WirelessPaperV1_2
#define SLEEPYINK_DISPLAY_V1_1_1
