// Renders plotter frames on your computer with the same drawing code as the firmware.
//   c++ -std=c++17 -O2 -Ilib/LineArt/src tools/plot_preview.cpp lib/LineArt/src/*.cpp -o /tmp/plot_preview
//   /tmp/plot_preview gen <kind 0-4> <seed> <number> <out-dir> [frames] [invert]
//   /tmp/plot_preview file <plot.sip> <out-dir> [frames] [invert]
// Kinds: 0 part, 1 tree, 2 floor plan, 3 flow, 4 ridges.
// Writes <out-dir>/frame_NNN.pbm, evenly spaced along the pen path; the last frame is finished.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

#include "LineArt.h"

struct Canvas {
  bool ink[lineart::kHeight][lineart::kWidth] = {};

  void pixel(int x, int y) {
    if (x >= 0 && x < lineart::kWidth && y >= 0 && y < lineart::kHeight) ink[y][x] = true;
  }
  void line(int x0, int y0, int x1, int y1) {
    const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
      pixel(x0, y0);
      if (x0 == x1 && y0 == y1) break;
      const int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }
};

int main(int argc, char **argv) {
  lineart::Drawing drawing;
  const char *outDir;
  int argi;
  if (argc >= 6 && strcmp(argv[1], "gen") == 0) {
    lineart::generate((lineart::Kind)atoi(argv[2]), (uint32_t)strtoul(argv[3], nullptr, 0), atoi(argv[4]), drawing);
    outDir = argv[5];
    argi = 6;
  } else if (argc >= 4 && strcmp(argv[1], "file") == 0) {
    FILE *f = fopen(argv[2], "rb");
    if (!f) { perror(argv[2]); return 1; }
    std::vector<uint8_t> data;
    for (int c; (c = fgetc(f)) != EOF;) data.push_back((uint8_t)c);
    fclose(f);
    if (!lineart::loadPlot(data.data(), data.size(), drawing)) { fprintf(stderr, "bad plot file\n"); return 1; }
    outDir = argv[3];
    argi = 4;
  } else {
    fprintf(stderr, "usage: %s gen <kind> <seed> <number> <out-dir> [frames] [invert]\n"
                    "       %s file <plot.sip> <out-dir> [frames] [invert]\n", argv[0], argv[0]);
    return 1;
  }
  const int frames = argc > argi ? atoi(argv[argi]) : 48;
  const bool invert = argc > argi + 1 && atoi(argv[argi + 1]) != 0;
  fprintf(stderr, "strokes=%zu points=%zu pen path=%.0f px\n", drawing.strokeStarts.size(), drawing.points.size(),
          drawing.totalLength);

  for (int i = 1; i <= frames; ++i) {
    Canvas canvas;
    const float distance = i == frames ? drawing.totalLength + 1.0f : drawing.totalLength * i / frames;
    lineart::renderFrame(drawing, distance, canvas);

    char path[512];
    snprintf(path, sizeof(path), "%s/frame_%03d.pbm", outDir, i);
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); return 1; }
    fprintf(f, "P1\n%d %d\n", lineart::kWidth, lineart::kHeight);
    for (auto &row : canvas.ink) {
      for (bool p : row) fputc(p != invert ? '1' : '0', f);
      fputc('\n', f);
    }
    fclose(f);
  }
  return 0;
}
