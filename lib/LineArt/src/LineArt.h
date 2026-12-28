#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <vector>

namespace lineart {

constexpr int kWidth = 250;
constexpr int kHeight = 122;

// Generated drawings. Blueprints come first so the cycle alternates blueprint and sketch.
enum class Kind : uint8_t { Part = 0, Tree, FloorPlan, Flow, Ridges, Count };

struct Point {
  float x;
  float y;
};

// A drawing is an ordered list of pen strokes; the order is the order the pen draws them.
struct Drawing {
  std::vector<Point> points;
  std::vector<uint32_t> strokeStarts;  // index into points where each stroke begins
  float totalLength = 0.0f;
  bool grid = false;  // drawn on dotted grid paper

  void clear();
  void beginStroke();
  void add(float x, float y);
  void line(Point a, Point b);
};

const char *kindName(Kind kind);

// Same kind + seed + number always produces the same drawing, so a sleeping device can
// rebuild it on every wake. `number` is the drawing number printed in title blocks.
void generate(Kind kind, uint32_t seed, uint32_t number, Drawing &out);

// Parses a plot file made by scripts/svg_to_plot.py. Returns false if it is malformed.
bool loadPlot(const uint8_t *data, size_t size, Drawing &out);

// Writes text as pen strokes with the Hershey stroke font. (x, baseline) is the start of the
// baseline; angle is in radians, counter-clockwise on screen. '@' draws a diameter sign.
// Returns the advance width.
float addText(Drawing &d, const char *text, float x, float baseline, float capHeight, float angle = 0.0f);
float textWidth(const char *text, float capHeight);

// Draws the first `distance` pixels of the drawing's pen path through line(x0, y0, x1, y1).
// Returns true while the drawing is unfinished and writes the pen position to `tip`.
template <typename LineFn>
bool reveal(const Drawing &d, float distance, LineFn line, Point *tip = nullptr) {
  float budget = distance;
  const size_t strokes = d.strokeStarts.size();
  for (size_t s = 0; s < strokes; ++s) {
    const size_t first = d.strokeStarts[s];
    const size_t end = s + 1 < strokes ? d.strokeStarts[s + 1] : d.points.size();
    if (end - first == 1) {
      const Point &p = d.points[first];
      line(lroundf(p.x), lroundf(p.y), lroundf(p.x), lroundf(p.y));
      continue;
    }
    for (size_t i = first + 1; i < end; ++i) {
      const Point &p = d.points[i - 1];
      const Point &q = d.points[i];
      const float len = hypotf(q.x - p.x, q.y - p.y);
      if (len >= budget) {
        const float t = len > 0.0f ? budget / len : 0.0f;
        const Point m{p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t};
        line(lroundf(p.x), lroundf(p.y), lroundf(m.x), lroundf(m.y));
        if (tip) *tip = m;
        return true;
      }
      budget -= len;
      line(lroundf(p.x), lroundf(p.y), lroundf(q.x), lroundf(q.y));
    }
  }
  return false;
}

// Renders one frame: grid paper (if any), the pen path up to `distance`, and the pen head.
// Canvas needs line(x0, y0, x1, y1) and pixel(x, y), both in ink color.
template <typename Canvas>
bool renderFrame(const Drawing &d, float distance, Canvas &canvas) {
  if (d.grid) {
    for (int y = 10; y < kHeight - 4; y += 10)
      for (int x = 10; x < kWidth - 4; x += 10) canvas.pixel(x, y);
  }
  Point tip;
  const bool unfinished =
      reveal(d, distance, [&](int x0, int y0, int x1, int y1) { canvas.line(x0, y0, x1, y1); }, &tip);
  if (unfinished) {
    const int x = lroundf(tip.x);
    const int y = lroundf(tip.y);
    canvas.line(x - 1, y - 3, x + 1, y - 3);
    canvas.line(x - 1, y + 3, x + 1, y + 3);
    canvas.line(x - 3, y - 1, x - 3, y + 1);
    canvas.line(x + 3, y - 1, x + 3, y + 1);
    canvas.pixel(x - 2, y - 2);
    canvas.pixel(x + 2, y - 2);
    canvas.pixel(x - 2, y + 2);
    canvas.pixel(x + 2, y + 2);
    canvas.pixel(x, y);
  }
  return unfinished;
}

}  // namespace lineart
