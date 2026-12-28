// Plotter mode: a pen draws a blueprint or sketch a few pixels at a time. The board wakes every
// PLOT_WAKE_SECONDS, extends the pen path with a partial refresh, and deep-sleeps in between.
// Drawings alternate between plot files in flash (data/plots/*.sip, made from SVGs with
// scripts/svg_to_plot.py) and generated blueprints and sketches, each randomly white-on-black
// or black-on-white. Press PRG to skip to the next drawing; RST starts over.

#include <Arduino.h>
#include <LittleFS.h>
#include <driver/rtc_io.h>
#include <LineArt.h>

#include <algorithm>
#include <vector>

#include "board_display.h"

class PlotterDisplay : public BoardDisplay {
 public:
  // Loads the current image into the panel's "previous frame" memory without refreshing, so the
  // next fast-mode update only drives the pixels that changed. The panel loses this memory when
  // its power is cut during deep sleep, so it has to be reloaded on every wake.
  void loadPreviousFrame() {
    fastmode_secondpass = true;
    writePage();
    endImageTxQuiet();
    fastmode_secondpass = false;
  }

  // Clears the local image only; clearMemory() would also send a blank image to the panel.
  void clearCanvas() { clearPage(); }
};

static PlotterDisplay display;

static constexpr uint32_t kStateMagic = 0x9107A7E5;
static constexpr uint8_t kFromFile = 0xFF;
static constexpr gpio_num_t kButtonPin = (gpio_num_t)BUTTON_PRG;
static constexpr uint32_t kKinds = (uint32_t)lineart::Kind::Count;

struct PlotState {
  uint32_t magic;
  uint32_t seed;
  uint32_t number;     // drawing number, printed in title blocks
  uint32_t wake;       // pen moves made on this drawing
  uint32_t sinceFull;  // partial refreshes since the last full refresh
  uint32_t nextKind;   // generated kinds cycle in order
  uint32_t nextFile;   // plot files cycle in name order
  uint32_t fileIndex;
  uint8_t source;      // a lineart::Kind, or kFromFile
  bool inverted;
  bool finished;
};

RTC_DATA_ATTR static PlotState state;

static bool mountFs() {
  static const bool mounted = LittleFS.begin(false);
  return mounted;
}

static std::vector<String> listPlotFiles() {
  std::vector<String> names;
  if (!mountFs()) return names;
  File dir = LittleFS.open("/plots");
  if (!dir || !dir.isDirectory()) return names;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    const String name = f.name();
    if (!f.isDirectory() && name.endsWith(".sip")) names.push_back(name);
  }
  std::sort(names.begin(), names.end());
  return names;
}

static void startDrawing() {
  state.seed = esp_random();
  state.wake = 0;
  state.finished = false;
  state.inverted = esp_random() & 1;

  bool fromFile = false;
  if (state.number % 2 == 0) {
    const std::vector<String> files = listPlotFiles();
    if (!files.empty()) {
      fromFile = true;
      state.fileIndex = state.nextFile++ % files.size();
    }
  }
  state.source = fromFile ? kFromFile : (uint8_t)(state.nextKind++ % kKinds);
}

static void loadDrawing(lineart::Drawing &d) {
  if (state.source == kFromFile) {
    const std::vector<String> files = listPlotFiles();
    if (state.fileIndex < files.size()) {
      File f = LittleFS.open("/plots/" + files[state.fileIndex], "r");
      std::vector<uint8_t> data(f ? f.size() : 0);
      if (f) {
        f.read(data.data(), data.size());
        f.close();
      }
      if (lineart::loadPlot(data.data(), data.size(), d)) {
        Serial.printf("drawing %lu: %s\n", (unsigned long)state.number, files[state.fileIndex].c_str());
        return;
      }
    }
    state.source = (uint8_t)(state.nextKind++ % kKinds);
  }
  lineart::generate((lineart::Kind)state.source, state.seed, state.number, d);
  Serial.printf("drawing %lu: %s (seed %lu)\n", (unsigned long)state.number,
                lineart::kindName((lineart::Kind)state.source), (unsigned long)state.seed);
}

struct DisplayCanvas {
  uint16_t ink;
  void pixel(int x, int y) { display.drawPixel(x, y, ink); }
  void line(int x0, int y0, int x1, int y1) { display.drawLine(x0, y0, x1, y1, ink); }
};

static void drawFrame(const lineart::Drawing &d, float distance) {
  display.clearCanvas();
  DisplayCanvas canvas{(uint16_t)(state.inverted ? WHITE : BLACK)};
  lineart::renderFrame(d, distance, canvas);
}

static void goToSleep(uint64_t seconds) {
  const uint32_t start = millis();
  pinMode(BUTTON_PRG, INPUT_PULLUP);
  while (digitalRead(BUTTON_PRG) == LOW && millis() - start < 5000) delay(10);

  Platform::prepareToSleep();
  rtc_gpio_pullup_en(kButtonPin);
  rtc_gpio_pulldown_dis(kButtonPin);
  esp_sleep_enable_ext0_wakeup(kButtonPin, 0);
  esp_sleep_enable_timer_wakeup(seconds * 1000000ULL);
  esp_deep_sleep_start();
}

void setup() {
  setCpuFrequencyMhz(80);
  Serial.begin(115200);

  const uint32_t causes = esp_sleep_get_wakeup_causes();
  const bool button = causes & BIT(ESP_SLEEP_WAKEUP_EXT0);
  const bool timer = causes & BIT(ESP_SLEEP_WAKEUP_TIMER);
  const bool resumed = state.magic == kStateMagic && (button || timer);
  if (!resumed) {
    state = PlotState{};
    state.magic = kStateMagic;
    state.number = 1;
    state.nextKind = esp_random() % kKinds;
    startDrawing();
  } else if (button || state.finished) {
    state.number++;
    startDrawing();
  }
  state.wake++;

  const uint32_t t0 = millis();
  lineart::Drawing drawing;
  loadDrawing(drawing);
  const float step = std::max(PLOT_PX_PER_WAKE, drawing.totalLength / PLOT_MAX_WAKES);
  const float distance = state.wake * step;
  const bool done = distance >= drawing.totalLength;
  const bool full = state.wake == 1 || done || state.sinceFull >= PLOT_FULL_REFRESH_EVERY;
  const uint32_t t1 = millis();

  display.landscape();
  display.setBackgroundColor(state.inverted ? BLACK : WHITE);
  if (full) {
    display.fastmodeOff();
    drawFrame(drawing, distance);
    display.update();
    state.sinceFull = 0;
  } else {
    display.fastmodeOn(false);
    drawFrame(drawing, distance - step);
    display.loadPreviousFrame();
    drawFrame(drawing, distance);
    display.update();
    state.sinceFull++;
  }
  state.finished = done;

  Serial.printf("wake %lu: %.0f/%.0f px (%.0f%%), %s refresh, %s, load %lums, display %lums\n",
                (unsigned long)state.wake, std::min(distance, drawing.totalLength), drawing.totalLength,
                100.0f * std::min(1.0f, distance / drawing.totalLength), full ? "full" : "partial",
                state.inverted ? "inverted" : "paper", (unsigned long)(t1 - t0),
                (unsigned long)(millis() - t1));
  goToSleep(done ? PLOT_HOLD_SECONDS : PLOT_WAKE_SECONDS);
}

void loop() {
  // Never reached — deep sleep restarts into setup().
}
