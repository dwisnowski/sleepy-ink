#include <stdio.h>

#include "Internal.h"

namespace lineart {

namespace {

Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
Point operator*(Point a, float s) { return {a.x * s, a.y * s}; }
float length(Point a) { return hypotf(a.x, a.y); }
Point unit(Point a) {
  const float l = std::max(0.0001f, length(a));
  return {a.x / l, a.y / l};
}
Point perp(Point a) { return {-a.y, a.x}; }
Point polar(Point c, float r, float a) { return {c.x + cosf(a) * r, c.y + sinf(a) * r}; }

const float kCenterPattern[] = {7.0f, 1.5f, 1.5f, 1.5f};
const float kHiddenPattern[] = {3.0f, 2.0f};
constexpr float kLabelCap = 4.4f;

void rect(Drawing &d, float x0, float y0, float x1, float y1) {
  d.beginStroke();
  d.add(x0, y0);
  d.add(x1, y0);
  d.add(x1, y1);
  d.add(x0, y1);
  d.add(x0, y0);
}

template <size_t N>
void patterned(Drawing &d, Point a, Point b, const float (&pattern)[N]) {
  const float len = length(b - a);
  const Point u = unit(b - a);
  float t = 0.0f;
  for (size_t i = 0; t < len; ++i) {
    const float seg = std::min(pattern[i % N], len - t);
    if (i % 2 == 0) d.line(a + u * t, a + u * (t + seg));
    t += seg;
  }
}

template <size_t N>
void patternedCircle(Drawing &d, Point c, float r, const float (&pattern)[N]) {
  const float circumference = kTau * r;
  float t = 0.0f;
  for (size_t i = 0; t < circumference; ++i) {
    const float seg = std::min(pattern[i % N], circumference - t);
    if (i % 2 == 0) {
      const int samples = std::max(1, (int)(seg / 2.0f));
      d.beginStroke();
      for (int k = 0; k <= samples; ++k) {
        const Point p = polar(c, r, (t + seg * k / samples) / r);
        d.add(p.x, p.y);
      }
    }
    t += seg;
  }
}

void centerLine(Drawing &d, Point a, Point b) { patterned(d, a, b, kCenterPattern); }
void hiddenLine(Drawing &d, Point a, Point b) { patterned(d, a, b, kHiddenPattern); }

void centerMark(Drawing &d, Point c, float r) {
  centerLine(d, {c.x - r, c.y}, {c.x + r, c.y});
  centerLine(d, {c.x, c.y - r}, {c.x, c.y + r});
}

// Arrowhead with its tip at `tip`, pointing away from `from`.
void arrowHead(Drawing &d, Point tip, Point from) {
  const Point u = unit(tip - from);
  const Point n = perp(u);
  const Point back = tip - u * 3.0f;
  d.beginStroke();
  d.add(back.x + n.x * 1.3f, back.y + n.y * 1.3f);
  d.add(tip.x, tip.y);
  d.add(back.x - n.x * 1.3f, back.y - n.y * 1.3f);
}

void extensionLine(Drawing &d, Point feature, Point dimPoint) {
  const Point u = unit(dimPoint - feature);
  d.line(feature + u * 1.5f, dimPoint + u * 2.0f);
}

// Dimension line from a to b with arrowheads and a label that reads left-to-right or upward.
void dimension(Drawing &d, Point a, Point b, const char *label) {
  if (b.x < a.x - 0.01f || (fabsf(b.x - a.x) < 0.01f && b.y > a.y)) std::swap(a, b);
  const Point u = unit(b - a);
  const float len = length(b - a);
  const float angle = atan2f(-u.y, u.x);
  const Point down{sinf(angle), cosf(angle)};
  const float w = textWidth(label, kLabelCap);
  const Point mid = (a + b) * 0.5f;

  if (w + 3.0f < len - 8.0f) {
    d.line(a, mid - u * (w / 2 + 1.5f));
    d.line(mid + u * (w / 2 + 1.5f), b);
    const Point start = mid - u * (w / 2) + down * (kLabelCap / 2);
    addText(d, label, start.x, start.y, kLabelCap, angle);
  } else {
    d.line(a, b);
    const Point start = b + u * 2.5f + down * (kLabelCap / 2);
    addText(d, label, start.x, start.y, kLabelCap, angle);
  }
  arrowHead(d, a, b);
  arrowHead(d, b, a);
}

// Leader from a feature point to an elbow, then a horizontal shelf (to the right) carrying the label.
void leader(Drawing &d, Point at, Point elbow, const char *label) {
  const float w = textWidth(label, kLabelCap);
  const Point shelfEnd{elbow.x + w + 2.0f, elbow.y};
  d.beginStroke();
  d.add(at.x, at.y);
  d.add(elbow.x, elbow.y);
  d.add(shelfEnd.x, shelfEnd.y);
  arrowHead(d, at, elbow);
  addText(d, label, elbow.x + 1.0f, elbow.y - 1.5f, kLabelCap);
}

void border(Drawing &d) { rect(d, 2, 2, kWidth - 3, kHeight - 3); }

void titleBlock(Drawing &d, const char *name, const char *dwg, const char *scale) {
  const float x0 = 158, y0 = 98, ym = 108, xm = 204;
  const float x1 = kWidth - 3, y1 = kHeight - 3;
  d.beginStroke();
  d.add(x1, y0);
  d.add(x0, y0);
  d.add(x0, y1);
  d.line({x0, ym}, {x1, ym});
  d.line({xm, ym}, {xm, y1});
  addText(d, name, x0 + 3, ym - 2.5f, 5.5f);
  addText(d, dwg, x0 + 2.5f, y1 - 3, 4.2f);
  addText(d, scale, xm + 2.5f, y1 - 3, 4.2f);
}

void notes(Drawing &d, float x, float y, const char *const *lines, int count) {
  addText(d, "NOTES:", x, y, 5.0f);
  for (int i = 0; i < count; ++i) addText(d, lines[i], x, y + 10.0f + i * 8.5f, 4.4f);
}

// ---------------------------------------------------------------------------
// Mechanical part: front view + side view of a gear, flange or plate.

struct Units {
  float mmPerPx;
  const char *scale;
  int mm(float px) const { return (int)lroundf(px * mmPerPx); }
};

void roundPartViews(Rng &rng, Drawing &d, const Units &u, bool gear, const char *&name, char *note) {
  const float R = rng.range(30.0f, 38.0f);
  const Point c{14.0f + R, 65.0f};
  const float bore = R * rng.range(0.18f, 0.26f);
  const float hub = R * rng.range(0.42f, 0.52f);
  const float keyW = bore * 0.7f;
  const float keyD = 2.5f;
  char buf[32];

  // Front view
  float rootR = R;
  int holes = 0;
  float holeR = 0.0f, boltR = 0.0f;
  if (gear) {
    const int teeth = rng.irange(16, 28);
    const float depth = std::max(3.0f, R * 0.12f);
    rootR = R - depth;
    const float pitch = kTau / teeth;
    d.beginStroke();
    for (int k = 0; k <= teeth; ++k) {
      const float a0 = k * pitch - kPi / 2;
      const Point p0 = polar(c, rootR, a0);
      d.add(p0.x, p0.y);
      if (k == teeth) break;
      const float fractions[] = {0.25f, 0.37f, 0.63f, 0.75f};
      const float radii[] = {rootR, R, R, rootR};
      for (int i = 0; i < 4; ++i) {
        const Point p = polar(c, radii[i], a0 + fractions[i] * pitch);
        d.add(p.x, p.y);
      }
    }
    addCircle(d, c, hub, kPi / 2);
    if (rng.chance(0.6f)) {
      holes = rng.irange(4, 6);
      holeR = R * 0.11f;
      boltR = (hub + rootR) / 2;
      for (int k = 0; k < holes; ++k) addCircle(d, polar(c, boltR, kTau * k / holes - kPi / 2), holeR);
    }
    snprintf(note, 32, "3. %dT MOD %.1f", teeth, 2.0f * R * u.mmPerPx / teeth);
    name = "SPUR GEAR";
  } else {
    addCircle(d, c, R, kPi / 2);
    addCircle(d, c, hub, kPi / 2);
    holes = rng.pick({4, 6, 8});
    holeR = std::min(3.5f, std::max(2.0f, R * 0.08f));
    boltR = (hub + R) / 2;
    for (int k = 0; k < holes; ++k) addCircle(d, polar(c, boltR, kTau * k / holes - kPi / 2), holeR);
    snprintf(note, 32, "3. %dX EQ SPACED", holes);
    name = rng.chance(0.5f) ? "HUB FLANGE" : "MOUNT FLANGE";
  }
  addArcs(d, c, bore, kPi / 2, [&](Point p) { return !(fabsf(p.x - c.x) < keyW / 2 && p.y < c.y); });
  const float keyY = c.y - sqrtf(bore * bore - keyW * keyW / 4);
  d.beginStroke();
  d.add(c.x - keyW / 2, keyY);
  d.add(c.x - keyW / 2, c.y - bore - keyD);
  d.add(c.x + keyW / 2, c.y - bore - keyD);
  d.add(c.x + keyW / 2, keyY);

  // Side view
  const float x0 = c.x + R + 18.0f;
  float right;
  if (gear) {
    const float t = rng.range(10.0f, 16.0f);
    const float boss = rng.range(3.0f, 6.0f);
    rect(d, x0, c.y - R, x0 + t, c.y + R);
    rect(d, x0 - boss, c.y - hub, x0, c.y + hub);
    rect(d, x0 + t, c.y - hub, x0 + t + boss, c.y + hub);
    hiddenLine(d, {x0, c.y - rootR}, {x0 + t, c.y - rootR});
    hiddenLine(d, {x0, c.y + rootR}, {x0 + t, c.y + rootR});
    hiddenLine(d, {x0 - boss, c.y - bore}, {x0 + t + boss, c.y - bore});
    hiddenLine(d, {x0 - boss, c.y + bore}, {x0 + t + boss, c.y + bore});
    hiddenLine(d, {x0 - boss, c.y - bore - keyD}, {x0 + t + boss, c.y - bore - keyD});
    centerLine(d, {x0 - 3, c.y - (R + rootR) / 2}, {x0 + t + 3, c.y - (R + rootR) / 2});
    centerLine(d, {x0 - 3, c.y + (R + rootR) / 2}, {x0 + t + 3, c.y + (R + rootR) / 2});
    right = x0 + t + boss;
    const Point a{x0, c.y + R + 7}, b{x0 + t, c.y + R + 7};
    extensionLine(d, {x0, c.y + R}, a);
    extensionLine(d, {x0 + t, c.y + R}, b);
    snprintf(buf, sizeof(buf), "%d", u.mm(t));
    dimension(d, a, b, buf);
  } else {
    const float t1 = rng.range(6.0f, 10.0f);
    const float t2 = rng.range(8.0f, 14.0f);
    d.beginStroke();
    d.add(x0, c.y - R);
    d.add(x0 + t1, c.y - R);
    d.add(x0 + t1, c.y - hub);
    d.add(x0 + t1 + t2, c.y - hub);
    d.add(x0 + t1 + t2, c.y + hub);
    d.add(x0 + t1, c.y + hub);
    d.add(x0 + t1, c.y + R);
    d.add(x0, c.y + R);
    d.add(x0, c.y - R);
    hiddenLine(d, {x0, c.y - bore}, {x0 + t1 + t2, c.y - bore});
    hiddenLine(d, {x0, c.y + bore}, {x0 + t1 + t2, c.y + bore});
    if (holes % 2 == 0) {
      for (float side : {-1.0f, 1.0f}) {
        hiddenLine(d, {x0, c.y + side * boltR - holeR}, {x0 + t1, c.y + side * boltR - holeR});
        hiddenLine(d, {x0, c.y + side * boltR + holeR}, {x0 + t1, c.y + side * boltR + holeR});
        centerLine(d, {x0 - 3, c.y + side * boltR}, {x0 + t1 + 3, c.y + side * boltR});
      }
    }
    right = x0 + t1 + t2;
    const Point a{x0, c.y + R + 7}, b{right, c.y + R + 7};
    extensionLine(d, {x0, c.y + R}, a);
    extensionLine(d, {right, c.y + hub}, b);
    snprintf(buf, sizeof(buf), "%d", u.mm(t1 + t2));
    dimension(d, a, b, buf);
  }

  // Center lines through both views
  centerLine(d, {c.x - R - 5, c.y}, {right + 5, c.y});
  centerLine(d, {c.x, c.y - R - 5}, {c.x, c.y + R + 5});
  if (gear) {
    patternedCircle(d, c, (R + rootR) / 2, kCenterPattern);
  } else {
    patternedCircle(d, c, boltR, kCenterPattern);
  }
  if (holes) {
    for (int k = 0; k < holes; ++k) centerMark(d, polar(c, boltR, kTau * k / holes - kPi / 2), holeR + 2);
  }

  // Outside diameter
  const float dimY = c.y - R - 8;
  extensionLine(d, {c.x - R, c.y - 2}, {c.x - R, dimY});
  extensionLine(d, {c.x + R, c.y - 2}, {c.x + R, dimY});
  snprintf(buf, sizeof(buf), "@%d", u.mm(2 * R));
  dimension(d, {c.x - R, dimY}, {c.x + R, dimY}, buf);

  // Bore and hole callouts
  const float shelfY = c.y + R + 7;
  snprintf(buf, sizeof(buf), "@%d", u.mm(2 * bore));
  leader(d, polar(c, bore, 1.0f), {c.x + R * 0.3f, shelfY}, buf);
  if (holes) {
    int best = 0;
    float bestScore = -2.0f;
    for (int k = 0; k < holes; ++k) {
      const float score = cosf(kTau * k / holes - kPi / 2 - 2.2f);
      if (score > bestScore) bestScore = score, best = k;
    }
    const float a = kTau * best / holes - kPi / 2;
    const Point hc = polar(c, boltR, a);
    const Point elbow{c.x - R * 0.8f, shelfY};
    snprintf(buf, sizeof(buf), "%dX @%d", holes, u.mm(2 * holeR));
    leader(d, hc + unit(elbow - hc) * holeR, elbow, buf);
  }
}

void plateViews(Rng &rng, Drawing &d, const Units &u, const char *&name, char *note) {
  const float w = rng.range(72.0f, 100.0f);
  const float h = rng.range(48.0f, 70.0f);
  const float x0 = 18.0f, y0 = 65.0f - h / 2, x1 = x0 + w, y1 = y0 + h;
  const float rc = rng.range(3.0f, 7.0f);
  const float inset = rng.range(6.0f, 9.0f);
  const float holeR = rng.range(2.0f, 3.2f);
  char buf[32];

  // Rounded outline
  d.beginStroke();
  const Point corners[] = {{x1 - rc, y0 + rc}, {x1 - rc, y1 - rc}, {x0 + rc, y1 - rc}, {x0 + rc, y0 + rc}};
  for (int k = 0; k <= 4; ++k) {
    const Point cc = corners[k % 4];
    const float a0 = -kPi / 2 + (k % 4) * kPi / 2;
    for (int s = 0; s <= 4; ++s) {
      if (k == 4 && s > 0) break;
      const Point p = polar(cc, rc, a0 + s * kPi / 8);
      d.add(p.x, p.y);
    }
  }

  const Point holes[] = {{x0 + inset, y0 + inset}, {x1 - inset, y0 + inset}, {x1 - inset, y1 - inset}, {x0 + inset, y1 - inset}};
  for (const Point &p : holes) addCircle(d, p, holeR);

  const Point c{(x0 + x1) / 2, (y0 + y1) / 2};
  const bool slot = rng.chance(0.6f);
  const float slotR = rng.range(3.0f, 5.0f);
  const float slotL = slot ? rng.range(w * 0.2f, w * 0.4f) : 0.0f;
  if (slot) {
    d.beginStroke();
    for (int s = 0; s <= 8; ++s) {
      const Point p = polar({c.x + slotL / 2, c.y}, slotR, -kPi / 2 + s * kPi / 8);
      d.add(p.x, p.y);
    }
    for (int s = 0; s <= 8; ++s) {
      const Point p = polar({c.x - slotL / 2, c.y}, slotR, kPi / 2 + s * kPi / 8);
      d.add(p.x, p.y);
    }
    d.add(c.x + slotL / 2, c.y - slotR);
  } else {
    addCircle(d, c, slotR * 2.2f);
  }

  // Side view
  const float t = rng.range(4.0f, 8.0f);
  const float sx = x1 + 20.0f;
  rect(d, sx, y0, sx + t, y1);
  for (float hy : {y0 + inset, y1 - inset}) {
    hiddenLine(d, {sx, hy - holeR}, {sx + t, hy - holeR});
    hiddenLine(d, {sx, hy + holeR}, {sx + t, hy + holeR});
    centerLine(d, {sx - 3, hy}, {sx + t + 3, hy});
  }
  const float cr = slot ? slotR : slotR * 2.2f;
  hiddenLine(d, {sx, c.y - cr}, {sx + t, c.y - cr});
  hiddenLine(d, {sx, c.y + cr}, {sx + t, c.y + cr});

  // Center lines
  for (const Point &p : holes) centerMark(d, p, holeR + 2.5f);
  centerLine(d, {x0 - 4, c.y}, {sx + t + 4, c.y});
  centerLine(d, {c.x, y0 - 4}, {c.x, y1 + 4});

  // Dimensions
  extensionLine(d, {x0, y0 + rc}, {x0, y0 - 7});
  extensionLine(d, {x1, y0 + rc}, {x1, y0 - 7});
  snprintf(buf, sizeof(buf), "%d", u.mm(w));
  dimension(d, {x0, y0 - 7}, {x1, y0 - 7}, buf);

  extensionLine(d, {x0 + rc, y1}, {x0 - 7, y1});
  extensionLine(d, {x0 + rc, y0}, {x0 - 7, y0});
  snprintf(buf, sizeof(buf), "%d", u.mm(h));
  dimension(d, {x0 - 7, y1}, {x0 - 7, y0}, buf);

  const Point ta{sx, y1 + 7}, tb{sx + t, y1 + 7};
  extensionLine(d, {sx, y1}, ta);
  extensionLine(d, {sx + t, y1}, tb);
  snprintf(buf, sizeof(buf), "%d", u.mm(t));
  dimension(d, ta, tb, buf);

  snprintf(buf, sizeof(buf), "4X @%d", u.mm(2 * holeR));
  leader(d, polar(holes[3], holeR, 2.4f), {x0 + 4, y1 + 8}, buf);
  if (slot) {
    snprintf(buf, sizeof(buf), "SLOT %d", u.mm(slotL + 2 * slotR));
  } else {
    snprintf(buf, sizeof(buf), "@%d", u.mm(slotR * 4.4f));
  }
  leader(d, polar(c, cr, 0.9f) + Point{slot ? slotL / 2 : 0.0f, 0.0f}, {c.x + w * 0.2f, y1 + 8}, buf);

  snprintf(note, 32, "3. CORNER R%d", u.mm(rc));
  name = rng.chance(0.5f) ? "BASE PLATE" : "MOUNT PLATE";
}

// ---------------------------------------------------------------------------
// Floor plan: rooms from recursive splits, every interior wall gets a door.

struct Room {
  float x0, y0, x1, y1;
};
struct Wall {
  Point a, b;
  float doorAt;  // distance along the wall to the start of the door gap
  bool flip;     // which side the door swings into
};
struct Opening {
  float s, e;
  bool door;
};

constexpr float kWallT = 3.0f;
constexpr float kDoorW = 9.0f;
constexpr float kMinRoom = 26.0f;

void split(Rng &rng, Room r, int depth, std::vector<Room> &rooms, std::vector<Wall> &walls) {
  const float w = r.x1 - r.x0, h = r.y1 - r.y0;
  const bool canV = w >= 2 * kMinRoom, canH = h >= 2 * kMinRoom;
  if ((!canV && !canH) || depth >= 3 || (depth >= 2 && rng.chance(0.35f))) {
    rooms.push_back(r);
    return;
  }
  const bool vertical = canV && (!canH || rng.chance(w > h ? 0.75f : 0.25f));
  const float span = vertical ? w : h;
  const float wallLen = vertical ? h : w;

  // A new wall must not end inside a doorway of the wall it runs into.
  auto blocksDoor = [&](float pos) {
    for (const Wall &o : walls) {
      const bool oVertical = o.a.x == o.b.x;
      if (oVertical == vertical) continue;
      const float line = vertical ? o.a.y : o.a.x;
      if (line != (vertical ? r.y0 : r.x0) && line != (vertical ? r.y1 : r.x1)) continue;
      const float start = (vertical ? o.a.x : o.a.y) + o.doorAt;
      if (pos > start - 2.0f && pos < start + kDoorW + 2.0f) return true;
    }
    return false;
  };
  float at = 0.0f;
  for (int attempt = 0;; ++attempt) {
    at = roundf(std::min(std::max(span * rng.range(0.3f, 0.7f), kMinRoom), span - kMinRoom));
    if (!blocksDoor((vertical ? r.x0 : r.y0) + at)) break;
    if (attempt == 8) {
      rooms.push_back(r);
      return;
    }
  }
  const float doorAt = rng.range(3.0f, wallLen - kDoorW - 3.0f);
  if (vertical) {
    walls.push_back({{r.x0 + at, r.y0}, {r.x0 + at, r.y1}, doorAt, rng.chance(0.5f)});
    split(rng, {r.x0, r.y0, r.x0 + at, r.y1}, depth + 1, rooms, walls);
    split(rng, {r.x0 + at, r.y0, r.x1, r.y1}, depth + 1, rooms, walls);
  } else {
    walls.push_back({{r.x0, r.y0 + at}, {r.x1, r.y0 + at}, doorAt, rng.chance(0.5f)});
    split(rng, {r.x0, r.y0, r.x1, r.y0 + at}, depth + 1, rooms, walls);
    split(rng, {r.x0, r.y0 + at, r.x1, r.y1}, depth + 1, rooms, walls);
  }
}

// Door leaf + quarter swing arc. Hinge at `hinge`, opening runs along `along`, swings toward `into`.
void doorSwing(Drawing &d, Point hinge, Point along, Point into) {
  const Point leafEnd = hinge + into * kDoorW;
  d.line(hinge, leafEnd);
  d.beginStroke();
  for (int s = 0; s <= 6; ++s) {
    const float a = s * (kPi / 2) / 6;
    const Point p = hinge + into * (cosf(a) * kDoorW) + along * (sinf(a) * kDoorW);
    d.add(p.x, p.y);
  }
}

void generatePlan(Rng &rng, Drawing &d, uint32_t number) {
  const float x0 = 18.0f, y0 = 18.0f;
  const float x1 = x0 + roundf(rng.range(112.0f, 134.0f));
  const float y1 = y0 + roundf(rng.range(72.0f, 90.0f));
  std::vector<Room> rooms;
  std::vector<Wall> walls;
  split(rng, {x0, y0, x1, y1}, 0, rooms, walls);

  // Exterior openings: a front door on the bottom wall and windows for most rooms.
  std::vector<Opening> sides[4];  // top, right, bottom, left
  for (const Room &r : rooms) {
    if (fabsf(r.y1 - y1) < 0.5f && sides[2].empty() && r.x1 - r.x0 >= 22.0f && rng.chance(0.7f)) {
      const float s = r.x0 + rng.range(4.0f, r.x1 - r.x0 - kDoorW - 4.0f);
      sides[2].push_back({s, s + kDoorW + 1, true});
    }
  }
  if (sides[2].empty()) {
    const Room &r = rooms.front();
    sides[2].push_back({r.x0 + 4, r.x0 + 5 + kDoorW, true});
  }
  for (const Room &r : rooms) {
    const float spansX = r.x1 - r.x0, spansY = r.y1 - r.y0;
    auto window = [&](int side, float a, float b) {
      const float span = b - a;
      if (span < 18.0f || !rng.chance(0.85f)) return;
      const float w = std::min(16.0f, span * 0.45f);
      const float s = (a + b) / 2 - w / 2;
      for (const Opening &o : sides[side])
        if (s < o.e + 3 && s + w > o.s - 3) return;
      sides[side].push_back({s, s + w, false});
    };
    if (fabsf(r.y0 - y0) < 0.5f) window(0, r.x0, r.x0 + spansX);
    if (fabsf(r.x1 - x1) < 0.5f) window(1, r.y0, r.y0 + spansY);
    if (fabsf(r.y1 - y1) < 0.5f) window(2, r.x0, r.x0 + spansX);
    if (fabsf(r.x0 - x0) < 0.5f) window(3, r.y0, r.y0 + spansY);
  }

  // Exterior walls: inner and outer lines with gaps, caps, glass lines and the front door.
  for (int side = 0; side < 4; ++side) {
    std::vector<Opening> &ops = sides[side];
    std::sort(ops.begin(), ops.end(), [](const Opening &a, const Opening &b) { return a.s < b.s; });
    const bool horizontal = side % 2 == 0;
    const float a = horizontal ? x0 : y0;
    const float b = horizontal ? x1 : y1;
    auto at = [&](float s, float off) -> Point {
      switch (side) {
        case 0: return {s, y0 - off};
        case 1: return {x1 + off, s};
        case 2: return {s, y1 + off};
        default: return {x0 - off, s};
      }
    };
    const Point inward = side == 0 ? Point{0, 1} : side == 1 ? Point{-1, 0} : side == 2 ? Point{0, -1} : Point{1, 0};
    for (float off : {kWallT, 0.0f}) {
      float s = off > 0 ? a - kWallT : a;
      for (const Opening &o : ops) {
        d.line(at(s, off), at(o.s, off));
        s = o.e;
      }
      d.line(at(s, off), at(off > 0 ? b + kWallT : b, off));
    }
    for (const Opening &o : ops) {
      d.line(at(o.s, 0), at(o.s, kWallT));
      d.line(at(o.e, 0), at(o.e, kWallT));
      if (o.door) {
        const Point along = unit(at(o.e, 0) - at(o.s, 0));
        doorSwing(d, at(o.s, 0), along, inward);
      } else {
        d.line(at(o.s, kWallT / 2), at(o.e, kWallT / 2));
      }
    }
  }

  // Interior walls with doors
  for (const Wall &w : walls) {
    const Point along = unit(w.b - w.a);
    const Point hinge = w.a + along * w.doorAt;
    const Point gapEnd = hinge + along * kDoorW;
    d.line(w.a, hinge);
    d.line(gapEnd, w.b);
    doorSwing(d, hinge, along, perp(along) * (w.flip ? -1.0f : 1.0f));
  }

  // Room labels, biggest room first
  std::vector<Room> byArea = rooms;
  std::sort(byArea.begin(), byArea.end(), [](const Room &a, const Room &b) {
    return (a.x1 - a.x0) * (a.y1 - a.y0) > (b.x1 - b.x0) * (b.y1 - b.y0);
  });
  static const char *const kNames[] = {"LIVING", "KITCHEN", "BEDROOM", "BEDROOM", "OFFICE", "DINING", "STUDY", "DEN"};
  char buf[40];
  for (size_t i = 0; i < byArea.size(); ++i) {
    const Room &r = byArea[i];
    const char *label = i + 1 == byArea.size() && byArea.size() > 2 ? "BATH" : kNames[std::min(i, (size_t)7)];
    const float cx = (r.x0 + r.x1) / 2, cy = (r.y0 + r.y1) / 2;
    float cap = 4.6f;
    if (textWidth(label, cap) > r.x1 - r.x0 - 6) cap = 3.8f;
    if (textWidth(label, cap) > r.x1 - r.x0 - 3) continue;
    addText(d, label, cx - textWidth(label, cap) / 2, cy + cap / 2, cap);
  }

  // Overall dimensions
  const float ox0 = x0 - kWallT, oy0 = y0 - kWallT, ox1 = x1 + kWallT, oy1 = y1 + kWallT;
  extensionLine(d, {ox0, oy0}, {ox0, oy0 - 6});
  extensionLine(d, {ox1, oy0}, {ox1, oy0 - 6});
  snprintf(buf, sizeof(buf), "%.1f", (ox1 - ox0) * 0.1f);
  dimension(d, {ox0, oy0 - 6}, {ox1, oy0 - 6}, buf);
  extensionLine(d, {ox0, oy0}, {ox0 - 6, oy0});
  extensionLine(d, {ox0, oy1}, {ox0 - 6, oy1});
  snprintf(buf, sizeof(buf), "%.1f", (oy1 - oy0) * 0.1f);
  dimension(d, {ox0 - 6, oy1}, {ox0 - 6, oy0}, buf);

  // Side panel: heading, facts, north arrow, scale bar
  const float px = 168.0f;
  addText(d, "FLOOR PLAN", px, 16, 6.0f);
  addText(d, "LEVEL 1", px, 28, 4.6f);
  snprintf(buf, sizeof(buf), "AREA %d M2", (int)lroundf((x1 - x0) * (y1 - y0) * 0.01f));
  addText(d, buf, px, 38, 4.6f);
  snprintf(buf, sizeof(buf), "%d ROOMS", (int)rooms.size());
  addText(d, buf, px, 48, 4.6f);

  const Point north{226.0f, 66.0f};
  addCircle(d, north, 9.0f, -kPi / 2);
  d.line({north.x, north.y + 7}, {north.x, north.y - 7});
  arrowHead(d, {north.x, north.y - 7}, north);
  addText(d, "N", north.x - textWidth("N", 4.6f) / 2, north.y - 11, 4.6f);

  const float sy = 84.0f;
  d.line({px, sy}, {px + 50, sy});
  for (int k = 0; k <= 5; ++k) d.line({px + k * 10.0f, sy - (k % 5 == 0 ? 3.0f : 2.0f)}, {px + k * 10.0f, sy});
  addText(d, "0", px - 1, sy + 7, 4.0f);
  addText(d, "5M", px + 46, sy + 7, 4.0f);

  static const char *const kPlans[] = {"COTTAGE", "STUDIO", "RESIDENCE", "CABIN", "BUNGALOW", "LOFT", "BOATHOUSE"};
  snprintf(buf, sizeof(buf), "DWG A-%03u", (unsigned)(number % 1000));
  titleBlock(d, rng.pick(kPlans), buf, "1:100");
}

}  // namespace

void generatePart(uint32_t seed, uint32_t number, Drawing &d) {
  Rng rng(seed);
  d.grid = true;
  border(d);

  const Units units = rng.pick<Units>({{0.5f, "SCALE 2:1"}, {1.0f, "SCALE 1:1"}, {2.0f, "SCALE 1:2"}});
  const char *name = "PART";
  char note[32];
  const int type = rng.irange(0, 2);
  if (type == 2) {
    plateViews(rng, d, units, name, note);
  } else {
    roundPartViews(rng, d, units, type == 0, name, note);
  }

  static const char *const kMaterials[] = {"4. MATL 6061-T6", "4. MATL 4140", "4. MATL C360",
                                           "4. MATL 304 SS", "4. MATL DELRIN"};
  const char *lines[] = {"1. DIMS IN MM", "2. DEBURR EDGES", note, rng.pick(kMaterials)};
  notes(d, 160, 15, lines, 4);

  char dwg[16];
  snprintf(dwg, sizeof(dwg), "DWG M-%03u", (unsigned)(number % 1000));
  titleBlock(d, name, dwg, units.scale);
}

void generateFloorPlan(uint32_t seed, uint32_t number, Drawing &d) {
  Rng rng(seed);
  d.grid = true;
  border(d);
  generatePlan(rng, d, number);
}

}  // namespace lineart
