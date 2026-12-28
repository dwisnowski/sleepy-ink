# sleepy-ink

E-ink paper desk gadget that wakes up over Wi-Fi, renders live info to the screen, and deep-sleeps between updates.

Built for the **Heltec Wireless Paper** (ESP32-S3FN8 + 2.13" 250×122 e-ink display).

## Current Features

- **Weather** via [Open-Meteo](https://open-meteo.com/) (no API key): current temp, feels-like, daily high/low, rain chance, sunrise/sunset, humidity, wind, and condition
- **Stock ticker** (`PYPL` price + % change via Yahoo Finance chart endpoint)
- **QR code** linking to `https://www.wildideazone.com`
- **Deep sleep** (~18 µA on battery) for 1 hour between refreshes

## Setup

```bash
cp .env.example .env
```

Edit `.env` with your Wi-Fi credentials and location. `include/credentials.h` is auto-generated on build and gitignored.

If your screen is blank or garbled after flashing, switch the display define in `include/config.h` (`SLEEPYINK_DISPLAY_V1_1_1` vs `V1_1` / `V1_2` / `V1`).

## Build & Flash

```bash
export PATH="$HOME/.local/bin:$PATH"
pio run -t upload
pio device monitor
```

Serial output stops once the board enters deep sleep (expected). Run from a LiPo battery for true low-power sleep — USB keeps an onboard LED/rail awake.

## Plotter Mode

A second firmware that turns the screen into a slow pen plotter. Every 30 seconds the board wakes, moves the pen ~12 px further with a partial refresh (no flash), and goes back to sleep. A drawing takes a few hours, stays up for 2 hours, then the next one starts. No Wi-Fi needed.

Drawings alternate between:

- **Your SVGs**, converted to plot files in `data/plots/`
- **Generated blueprints** (gears, flanges, plates, floor plans — with dimensions and title blocks written in a Hershey stroke font) and **sketches** (trees, mountain ridges, flow fields)

Each drawing is randomly white-on-black (blueprint) or black-on-white (sketchbook).

```bash
pio run -e plotter -t upload     # firmware
pio run -e plotter -t uploadfs   # plot files in data/plots
```

Add your own SVG (vpype handles merging and ordering the strokes):

```bash
uv run --python 3.12 --with vpype python scripts/svg_to_plot.py my-drawing.svg --title "My Drawing"
pio run -e plotter -t uploadfs
```

Options: `--title` (title block), `--frame` (border), `--grid` (dotted grid paper). Text in the SVG must be converted to paths.

- **PRG button:** skip to the next drawing
- **RST / power-cycle:** start over
- Timing lives in `include/config.h` (`PLOT_WAKE_SECONDS`, `PLOT_PX_PER_WAKE`, `PLOT_FULL_REFRESH_EVERY`, `PLOT_HOLD_SECONDS`)
- Battery: each wake is ~1.5 s, so expect roughly a month on a 1000 mAh LiPo at 30 s wakes
- Preview drawings on your computer with `tools/plot_preview.cpp` (build instructions at the top of the file)

## Wake Cycle

1. Wake from deep sleep
2. Connect to Wi-Fi
3. Fetch weather + stock quote
4. Render dashboard + QR code to e-ink
5. `Platform::prepareToSleep()` + timer wakeup in 1 hour
