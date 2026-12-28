#include "Internal.h"

namespace lineart {

namespace {

uint32_t hash(int x, int y, uint32_t seed) {
  uint32_t h = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u ^ seed * 0xCB1AB31Fu;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  h ^= h >> 12;
  h *= 0x297A2D39u;
  h ^= h >> 15;
  return h;
}

float fade(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }
float lerp(float a, float b, float t) { return a + (b - a) * t; }

float gradDot(int ix, int iy, uint32_t seed, float dx, float dy) {
  const float a = (hash(ix, iy, seed) & 0xFFFF) * (kTau / 65536.0f);
  return cosf(a) * dx + sinf(a) * dy;
}

// Gradient noise, roughly -0.7..0.7.
float perlin(float x, float y, uint32_t seed) {
  const int x0 = (int)floorf(x);
  const int y0 = (int)floorf(y);
  const float fx = x - x0;
  const float fy = y - y0;
  const float u = fade(fx);
  const float v = fade(fy);
  const float n00 = gradDot(x0, y0, seed, fx, fy);
  const float n10 = gradDot(x0 + 1, y0, seed, fx - 1.0f, fy);
  const float n01 = gradDot(x0, y0 + 1, seed, fx, fy - 1.0f);
  const float n11 = gradDot(x0 + 1, y0 + 1, seed, fx - 1.0f, fy - 1.0f);
  return lerp(lerp(n00, n10, u), lerp(n01, n11, u), v);
}

float fbm(float x, float y, uint32_t seed, int octaves) {
  float sum = 0.0f;
  float amp = 0.5f;
  float freq = 1.0f;
  for (int i = 0; i < octaves; ++i) {
    sum += amp * perlin(x * freq, y * freq, seed + i * 1013u);
    freq *= 2.0f;
    amp *= 0.5f;
  }
  return sum * 2.0f;
}

void addCrescent(Drawing &d, Point c, float r, float shadowAngle) {
  const float off = r * 0.5f;
  const Point shadow{c.x + cosf(shadowAngle) * off, c.y + sinf(shadowAngle) * off};
  const float lit = shadowAngle + kPi;
  addArcs(d, c, r, lit - kPi, [&](Point p) {
    return hypotf(p.x - shadow.x, p.y - shadow.y) >= r;
  });
  addArcs(d, shadow, r, lit - kPi, [&](Point p) {
    return hypotf(p.x - c.x, p.y - c.y) < r;
  });
}

void addBird(Drawing &d, float x, float y, float s) {
  d.beginStroke();
  d.add(x - 3.0f * s, y - 1.5f * s);
  d.add(x - 1.2f * s, y - 1.2f * s);
  d.add(x, y);
  d.add(x + 1.2f * s, y - 1.2f * s);
  d.add(x + 3.0f * s, y - 1.5f * s);
}

}  // namespace

// ---------------------------------------------------------------------------
// Tree: a ground line, maybe a crescent moon, then a tree that grows outward
// one generation of branches at a time and (sometimes) blossoms at the end.

void generateTree(uint32_t seed, Drawing &d) {
  Rng rng(seed);
  const uint32_t ns = seed ^ 0x51EE7u;

  const float groundY = kHeight - rng.range(9.0f, 13.0f);
  const float hillAmp = rng.range(3.0f, 8.0f);
  const float hillPhase = rng.range(0.0f, 50.0f);
  auto groundAt = [&](float x) { return groundY + perlin(x * 0.012f, hillPhase, ns) * hillAmp; };

  std::vector<Point> ground;
  for (int x = 0; x <= kWidth; x += 2) ground.push_back({(float)x, groundAt((float)x)});
  addStroke(d, ground);

  const Point base{kWidth * rng.range(0.32f, 0.68f), 0.0f};
  const Point root{base.x, groundAt(base.x) + 1.0f};

  if (rng.chance(0.6f)) {
    const float r = rng.range(7.0f, 11.0f);
    const float mx = root.x > kWidth / 2 ? rng.range(18.0f, 48.0f) : rng.range(kWidth - 48.0f, kWidth - 18.0f);
    addCrescent(d, {mx, rng.range(r + 5.0f, 30.0f)}, r, rng.range(0.0f, kTau));
  }

  const int maxDepth = rng.irange(6, 8);
  const float spread = rng.range(0.30f, 0.58f);
  const float shrink = rng.range(0.68f, 0.78f);
  const float wobble = rng.range(0.04f, 0.12f);

  struct Bud {
    Point p;
    float angle;
    float len;
    int depth;
  };
  struct Limb {
    std::vector<Point> pts;
    int depth;
  };

  std::vector<Limb> limbs;
  std::vector<Point> tips;
  std::vector<Bud> level{{root, kPi / 2 + rng.range(-0.12f, 0.12f), rng.range(22.0f, 28.0f), 0}};
  while (!level.empty()) {
    std::vector<Bud> next;
    for (const Bud &b : level) {
      Limb limb{{b.p}, b.depth};
      Point p = b.p;
      float a = b.angle;
      const int segs = std::max(2, (int)(b.len / 3.0f));
      for (int s = 0; s < segs; ++s) {
        a += rng.range(-wobble, wobble) + (kPi / 2 - a) * 0.03f;
        p.x += cosf(a) * b.len / segs;
        p.y -= sinf(a) * b.len / segs;
        limb.pts.push_back(p);
      }
      limbs.push_back(std::move(limb));

      if (b.depth >= maxDepth || (b.depth >= 3 && rng.chance(0.07f))) {
        tips.push_back(p);
        continue;
      }
      const int kids = rng.chance(0.18f) ? 3 : 2;
      for (int k = 0; k < kids; ++k) {
        const float side = kids == 2 ? (k == 0 ? -1.0f : 1.0f) : (float)(k - 1);
        const float turn = side * spread * rng.range(0.6f, 1.25f);
        next.push_back({p, a + turn, b.len * shrink * rng.range(0.85f, 1.12f), b.depth + 1});
      }
    }
    level.swap(next);
  }

  // Scale the tree about its root so the crown fits on screen.
  float minX = root.x, maxX = root.x, minY = root.y;
  for (const Limb &l : limbs) {
    for (const Point &p : l.pts) {
      minX = std::min(minX, p.x);
      maxX = std::max(maxX, p.x);
      minY = std::min(minY, p.y);
    }
  }
  float scale = 1.25f;
  if (minY < root.y) scale = std::min(scale, (root.y - 3.0f) / (root.y - minY));
  if (minX < root.x) scale = std::min(scale, (root.x - 3.0f) / (root.x - minX));
  if (maxX > root.x) scale = std::min(scale, (kWidth - 4.0f - root.x) / (maxX - root.x));
  auto fit = [&](Point p) { return Point{root.x + (p.x - root.x) * scale, root.y + (p.y - root.y) * scale}; };

  for (Limb &l : limbs) {
    for (Point &p : l.pts) p = fit(p);
    static const float kOffsets[] = {0.0f, -1.0f, 1.0f, -2.0f, 2.0f};
    const int strands = l.depth == 0 ? 5 : l.depth == 1 ? 3 : l.depth == 2 ? 2 : 1;
    for (int k = 0; k < strands; ++k) {
      const float off = kOffsets[k] * 0.9f;
      d.beginStroke();
      for (size_t i = 0; i < l.pts.size(); ++i) {
        const Point &a = l.pts[i == 0 ? 0 : i - 1];
        const Point &b = l.pts[i == 0 ? 1 : i];
        const float len = std::max(0.001f, hypotf(b.x - a.x, b.y - a.y));
        d.add(l.pts[i].x - (b.y - a.y) / len * off, l.pts[i].y + (b.x - a.x) / len * off);
      }
    }
  }

  const int finish = rng.irange(0, 2);  // 0 bare, 1 blossoms, 2 leaves
  if (finish == 0) return;
  for (size_t i = tips.size(); i > 1; --i) std::swap(tips[i - 1], tips[rng.next() % i]);
  for (const Point &raw : tips) {
    if (!rng.chance(0.75f)) continue;
    const Point t = fit(raw);
    if (finish == 1) {
      d.beginStroke();
      for (int k = 0; k <= 6; ++k) {
        const float a = kTau * k / 6;
        d.add(t.x + cosf(a) * 1.4f, t.y + sinf(a) * 1.4f);
      }
    } else {
      const float a = rng.range(0.0f, kTau);
      d.beginStroke();
      d.add(t.x, t.y);
      d.add(t.x + cosf(a) * 2.5f, t.y + sinf(a) * 2.5f);
    }
  }
}

// ---------------------------------------------------------------------------
// Ridges: stacked lines with hidden-line removal, drawn near-to-far. Either
// layered mountain ranges (with a sun and birds) or a pulsar-style plot.

void generateRidges(uint32_t seed, Drawing &d) {
  Rng rng(seed);
  const bool pulsar = rng.chance(0.45f);
  const int lines = pulsar ? rng.irange(16, 22) : rng.irange(6, 10);
  const float top = pulsar ? 30.0f : rng.range(40.0f, 52.0f);
  const float bottom = kHeight - 4.0f;
  const float freq = pulsar ? rng.range(0.035f, 0.06f) : rng.range(0.008f, 0.014f);
  const float amp = pulsar ? rng.range(14.0f, 19.0f) : rng.range(24.0f, 34.0f);
  const float center = kWidth * rng.range(0.4f, 0.6f);
  const float width = kWidth * rng.range(0.16f, 0.24f);

  std::vector<float> horizon(kWidth + 1, 1e9f);
  std::vector<Point> run;
  for (int i = lines - 1; i >= 0; --i) {
    const float t = lines > 1 ? (float)i / (lines - 1) : 1.0f;  // 0 = farthest
    const float base = top + (bottom - top) * (pulsar ? t : powf(t, 1.3f));
    run.clear();
    for (int x = 0; x <= kWidth; ++x) {
      float lift;
      if (pulsar) {
        const float dx = (x - center) / width;
        const float n = fbm(x * freq, i * 0.83f, seed, 3);
        lift = expf(-dx * dx) * amp * std::max(0.0f, n + 0.25f) * 1.1f +
               perlin(x * 0.35f, i * 2.1f, seed + 11u) * 0.9f;
      } else {
        float r = 0.0f, a = 1.0f, f = freq, norm = 0.0f;
        for (int o = 0; o < 3; ++o) {
          const float v = 1.0f - fabsf(perlin(x * f + i * 3.7f, i * 0.61f + o * 17.0f, seed + o) * 2.0f);
          r += v * v * a;
          norm += a;
          a *= 0.35f;
          f *= 2.3f;
        }
        lift = r / norm * amp * (1.1f - 0.75f * t);
      }
      const float y = base - lift;
      if (y < horizon[x] - 0.3f) {
        run.push_back({(float)x, y});
        horizon[x] = y;
      } else {
        addStroke(d, run);
        run.clear();
      }
    }
    addStroke(d, run);
  }

  if (pulsar) return;

  auto unhidden = [&](Point p) {
    const int x = (int)lroundf(p.x);
    return x >= 0 && x <= kWidth && p.y >= 0.0f && p.y < horizon[x] - 0.3f;
  };
  if (rng.chance(0.7f)) {
    const float r = rng.range(6.0f, 12.0f);
    addArcs(d, {rng.range(30.0f, kWidth - 30.0f), rng.range(r + 4.0f, top)}, r, 0.0f, unhidden);
  }
  if (rng.chance(0.6f)) {
    const int birds = rng.irange(2, 5);
    const float bx = rng.range(30.0f, kWidth - 60.0f);
    const float by = rng.range(8.0f, top - 18.0f);
    for (int b = 0; b < birds; ++b) {
      addBird(d, bx + b * rng.range(6.0f, 11.0f), by + rng.range(-5.0f, 5.0f), rng.range(0.7f, 1.1f));
    }
  }
}

// ---------------------------------------------------------------------------
// Flow: evenly spaced streamlines through a noise field, seeded outward from
// a random focal point. Sometimes leaves a round clearing that gets drawn last.

void generateFlow(uint32_t seed, Drawing &d) {
  Rng rng(seed);
  const float sep = rng.range(3.0f, 4.5f);
  const float stop = sep * 0.5f;
  const float scale = rng.range(0.006f, 0.016f);
  const float swirl = rng.range(1.5f, 4.0f);
  const float baseAngle = rng.range(0.0f, kTau);
  const float margin = 3.0f;
  const float step = 1.25f;
  const int maxSteps = 260;

  const bool hasVoid = rng.chance(0.55f);
  const float vr = rng.range(14.0f, 26.0f);
  const Point vc{rng.range(vr + 10.0f, kWidth - vr - 10.0f), rng.range(vr + 6.0f, kHeight - vr - 6.0f)};
  const bool rings = rng.chance(0.5f);

  std::vector<uint8_t> occ(kWidth * kHeight, 0);
  auto isClear = [&](Point p, float r) {
    if (p.x < margin || p.y < margin || p.x > kWidth - 1 - margin || p.y > kHeight - 1 - margin) return false;
    if (hasVoid && hypotf(p.x - vc.x, p.y - vc.y) < vr + 2.5f) return false;
    const int ri = (int)ceilf(r);
    const int cx = (int)lroundf(p.x);
    const int cy = (int)lroundf(p.y);
    const float r2 = r * r;
    for (int dy = -ri; dy <= ri; ++dy) {
      const int yy = cy + dy;
      if (yy < 0 || yy >= kHeight) continue;
      for (int dx = -ri; dx <= ri; ++dx) {
        const int xx = cx + dx;
        if (xx < 0 || xx >= kWidth || dx * dx + dy * dy > r2) continue;
        if (occ[yy * kWidth + xx]) return false;
      }
    }
    return true;
  };
  auto mark = [&](Point p) {
    const int x = (int)lroundf(p.x);
    const int y = (int)lroundf(p.y);
    if (x >= 0 && x < kWidth && y >= 0 && y < kHeight) occ[y * kWidth + x] = 1;
  };
  auto angleAt = [&](Point p) { return baseAngle + fbm(p.x * scale, p.y * scale, seed, 2) * swirl; };

  struct Sample {
    Point p;
    int idx;  // position along the line, negative = traced backward
  };
  const int window = (int)ceilf(stop * 2.0f / step) + 2;
  std::vector<Sample> own;
  auto hitsSelf = [&](Point q, int idx) {
    for (const Sample &s : own) {
      if (abs(s.idx - idx) <= window) continue;
      const float dx = s.p.x - q.x;
      const float dy = s.p.y - q.y;
      if (dx * dx + dy * dy < stop * stop) return true;
    }
    return false;
  };
  auto trace = [&](Point start, int dir) {
    Point p = start;
    for (int k = 1; k <= maxSteps; ++k) {
      const float a = angleAt(p);
      const Point mid{p.x + cosf(a) * step * 0.5f * dir, p.y + sinf(a) * step * 0.5f * dir};
      const float a2 = angleAt(mid);
      const Point q{p.x + cosf(a2) * step * dir, p.y + sinf(a2) * step * dir};
      if (!isClear(q, stop) || hitsSelf(q, k * dir)) break;
      own.push_back({q, k * dir});
      p = q;
    }
  };

  struct Candidate {
    Point p;
    float key;
  };
  std::vector<Candidate> candidates;
  const Point focal{rng.range(0.0f, (float)kWidth), rng.range(0.0f, (float)kHeight)};
  for (float y = margin; y < kHeight - margin; y += sep) {
    for (float x = margin; x < kWidth - margin; x += sep) {
      const Point p{x + rng.range(-0.4f, 0.4f) * sep, y + rng.range(-0.4f, 0.4f) * sep};
      candidates.push_back({p, hypotf(p.x - focal.x, p.y - focal.y) + rng.range(0.0f, 25.0f)});
    }
  }
  std::sort(candidates.begin(), candidates.end(),
            [](const Candidate &a, const Candidate &b) { return a.key < b.key; });

  std::vector<Point> line;
  for (const Candidate &c : candidates) {
    if (!isClear(c.p, sep)) continue;
    own.clear();
    own.push_back({c.p, 0});
    trace(c.p, -1);
    trace(c.p, 1);
    if ((own.size() - 1) * step < 10.0f) continue;

    std::sort(own.begin(), own.end(), [](const Sample &a, const Sample &b) { return a.idx < b.idx; });
    line.clear();
    for (const Sample &s : own) line.push_back(s.p);
    addStroke(d, line);
    for (size_t i = 0; i < line.size(); ++i) {
      mark(line[i]);
      if (i > 0) mark({(line[i].x + line[i - 1].x) * 0.5f, (line[i].y + line[i - 1].y) * 0.5f});
    }
  }

  if (!hasVoid) return;
  auto all = [](Point) { return true; };
  addArcs(d, vc, vr, rng.range(0.0f, kTau), all);
  if (rings) {
    for (float r = vr - sep * 1.6f; r > 2.5f; r -= sep * 1.6f) addArcs(d, vc, r, rng.range(0.0f, kTau), all);
  }
}

}  // namespace lineart
