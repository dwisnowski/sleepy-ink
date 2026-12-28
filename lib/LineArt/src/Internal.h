#pragma once

#include <algorithm>

#include "LineArt.h"

namespace lineart {

constexpr float kPi = 3.14159265f;
constexpr float kTau = 6.28318531f;

struct Rng {
  uint32_t s;

  explicit Rng(uint32_t seed) : s(seed * 0x9E3779B9u + 0x7F4A7C15u) {
    if (s == 0) s = 1;
    next();
    next();
  }
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  float uniform() { return (next() >> 8) * (1.0f / 16777216.0f); }
  float range(float a, float b) { return a + (b - a) * uniform(); }
  int irange(int a, int b) { return a + (int)(next() % (uint32_t)(b - a + 1)); }
  bool chance(float p) { return uniform() < p; }
  template <typename T, size_t N>
  const T &pick(const T (&items)[N]) { return items[next() % N]; }
};

inline void addStroke(Drawing &d, const std::vector<Point> &pts) {
  if (pts.size() < 2) return;
  d.beginStroke();
  for (const Point &p : pts) d.add(p.x, p.y);
}

// Adds the parts of a circle for which keep(point) is true, as contiguous arcs.
template <typename Keep>
void addArcs(Drawing &d, Point c, float r, float startAngle, Keep keep) {
  const int samples = std::max(16, (int)(r * 5.0f));
  std::vector<Point> run;
  for (int i = 0; i <= samples; ++i) {
    const float a = startAngle + kTau * i / samples;
    const Point p{c.x + cosf(a) * r, c.y + sinf(a) * r};
    if (keep(p)) {
      run.push_back(p);
    } else {
      addStroke(d, run);
      run.clear();
    }
  }
  addStroke(d, run);
}

inline void addCircle(Drawing &d, Point c, float r, float startAngle = 0.0f) {
  addArcs(d, c, r, startAngle, [](Point) { return true; });
}

void generateTree(uint32_t seed, Drawing &d);
void generateRidges(uint32_t seed, Drawing &d);
void generateFlow(uint32_t seed, Drawing &d);
void generatePart(uint32_t seed, uint32_t number, Drawing &d);
void generateFloorPlan(uint32_t seed, uint32_t number, Drawing &d);

}  // namespace lineart
