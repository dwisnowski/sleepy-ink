#include <string.h>

#include "HersheyFont.h"
#include "Internal.h"

namespace lineart {

void Drawing::clear() {
  points.clear();
  strokeStarts.clear();
  totalLength = 0.0f;
  grid = false;
}

void Drawing::beginStroke() { strokeStarts.push_back((uint32_t)points.size()); }

void Drawing::add(float x, float y) {
  if (strokeStarts.empty()) beginStroke();
  if (points.size() > strokeStarts.back()) {
    const Point &p = points.back();
    totalLength += hypotf(x - p.x, y - p.y);
  }
  points.push_back({x, y});
}

void Drawing::line(Point a, Point b) {
  beginStroke();
  add(a.x, a.y);
  add(b.x, b.y);
}

const char *kindName(Kind kind) {
  switch (kind) {
    case Kind::Part: return "part";
    case Kind::Tree: return "tree";
    case Kind::FloorPlan: return "floor plan";
    case Kind::Flow: return "flow";
    case Kind::Ridges: return "ridges";
    default: return "?";
  }
}

void generate(Kind kind, uint32_t seed, uint32_t number, Drawing &out) {
  out.clear();
  switch (kind) {
    case Kind::Part: generatePart(seed, number, out); break;
    case Kind::Tree: generateTree(seed, out); break;
    case Kind::FloorPlan: generateFloorPlan(seed, number, out); break;
    case Kind::Flow: generateFlow(seed, out); break;
    case Kind::Ridges: generateRidges(seed, out); break;
    default: break;
  }
}

static const hershey::Glyph *glyphFor(char c) {
  const int index = (unsigned char)c - 32;
  if (index < 0 || index >= (int)(sizeof(hershey::kGlyphs) / sizeof(hershey::kGlyphs[0]))) return nullptr;
  return &hershey::kGlyphs[index];
}

float textWidth(const char *text, float capHeight) {
  const float scale = capHeight / (hershey::kBaseline - hershey::kCapTop);
  float w = 0.0f;
  for (const char *c = text; *c; ++c) {
    if (const hershey::Glyph *g = glyphFor(*c)) w += (g->right - g->left) * scale;
  }
  return w;
}

float addText(Drawing &d, const char *text, float x, float baseline, float capHeight, float angle) {
  const float scale = capHeight / (hershey::kBaseline - hershey::kCapTop);
  const float ca = cosf(angle);
  const float sa = sinf(angle);
  float pen = 0.0f;
  for (const char *c = text; *c; ++c) {
    const hershey::Glyph *g = glyphFor(*c);
    if (!g) continue;
    const int8_t *p = &hershey::kData[g->offset];
    while (int n = *p++) {
      d.beginStroke();
      for (int i = 0; i < n; ++i, p += 2) {
        const float gx = pen + (p[0] - g->left) * scale;
        const float gy = (p[1] - hershey::kBaseline) * scale;
        d.add(x + gx * ca + gy * sa, baseline - gx * sa + gy * ca);
      }
    }
    pen += (g->right - g->left) * scale;
  }
  return pen;
}

// Plot file: "SIP1", flags (bit 0 = grid paper), stroke count (u16 LE),
// then per stroke a point count (u16 LE) and that many (x, y) byte pairs.
bool loadPlot(const uint8_t *data, size_t size, Drawing &out) {
  out.clear();
  if (size < 7 || memcmp(data, "SIP1", 4) != 0) return false;
  out.grid = data[4] & 1;
  size_t pos = 5;
  auto u16 = [&](uint16_t &v) {
    if (pos + 2 > size) return false;
    v = data[pos] | (data[pos + 1] << 8);
    pos += 2;
    return true;
  };
  uint16_t strokes;
  if (!u16(strokes)) return false;
  out.points.reserve((size - pos) / 2);
  for (uint16_t s = 0; s < strokes; ++s) {
    uint16_t n;
    if (!u16(n) || pos + 2u * n > size) return false;
    out.beginStroke();
    for (uint16_t i = 0; i < n; ++i, pos += 2) out.add(data[pos], data[pos + 1]);
  }
  return true;
}

}  // namespace lineart
