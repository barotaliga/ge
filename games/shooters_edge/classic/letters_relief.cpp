// Carved letters drawn large by their outline's distance (letters_relief.hpp).
//
// ge:summary The relief letters: outline rounded, distance to it, slope lit, rim laid under
// ge:keywords letter relief carved bevel rim distance-transform blur normal ramp
// ge:skill classic ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#include "shooters_edge/classic/letters_relief.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

#include "shooters_edge/classic/letters_traced.hpp"

namespace ge::classic {

namespace {

// A field of numbers, a pixel each.
struct Field {
  int w = 0, h = 0;
  std::vector<float> v;
  Field(int width, int height) : w(width), h(height), v(size_t(width) * size_t(height)) {}
  float& at(int x, int y) { return v[size_t(y) * size_t(w) + size_t(x)]; }
  float at(int x, int y) const {
    return v[size_t(std::clamp(y, 0, h - 1)) * size_t(w) + size_t(std::clamp(x, 0, w - 1))];
  }
  // Between the pixels' middles.
  float between(float x, float y) const {
    const int ax = int(std::floor(x)), ay = int(std::floor(y));
    const float tx = x - float(ax), ty = y - float(ay);
    return (at(ax, ay) * (1 - tx) + at(ax + 1, ay) * tx) * (1 - ty) +
           (at(ax, ay + 1) * (1 - tx) + at(ax + 1, ay + 1) * tx) * ty;
  }
};

// Two runs of a box blur each way, `reach` pixels each side.
void blur(Field& f, int reach) {
  if (reach <= 0) return;
  std::vector<float> line, out;
  const auto run = [&](int n, auto get) {
    line.resize(size_t(n));
    out.resize(size_t(n));
    for (int i = 0; i < n; i++) line[size_t(i)] = get(i);
    for (int pass = 0; pass < 2; pass++) {
      const auto at = [&](int i) { return line[size_t(std::clamp(i, 0, n - 1))]; };
      float sum = 0;
      for (int i = -reach; i <= reach; i++) sum += at(i);
      for (int i = 0; i < n; i++) {
        out[size_t(i)] = sum / float(2 * reach + 1);
        sum += at(i + reach + 1) - at(i - reach);
      }
      line.swap(out);
    }
  };
  for (int y = 0; y < f.h; y++) {
    run(f.w, [&](int x) { return f.at(x, y); });
    for (int x = 0; x < f.w; x++) f.at(x, y) = line[size_t(x)];
  }
  for (int x = 0; x < f.w; x++) {
    run(f.h, [&](int y) { return f.at(x, y); });
    for (int y = 0; y < f.h; y++) f.at(x, y) = line[size_t(y)];
  }
}

// The squared distance from every pixel to the nearest one that `f` holds at 0 (the rest far): the
// lower envelope of parabolas, along the rows and then down the columns.
void nearest(Field& f) {
  const int most = std::max(f.w, f.h);
  std::vector<float> g(static_cast<size_t>(most)), z(size_t(most) + 1);
  std::vector<int> at(static_cast<size_t>(most));
  const auto run = [&](int n, auto ref) {
    for (int i = 0; i < n; i++) g[size_t(i)] = ref(i);
    int k = 0;
    at[0] = 0;
    z[0] = -std::numeric_limits<float>::infinity();
    z[1] = std::numeric_limits<float>::infinity();
    const auto meet = [&](int q, int p) {
      return ((g[size_t(q)] + float(q * q)) - (g[size_t(p)] + float(p * p))) / float(2 * (q - p));
    };
    for (int q = 1; q < n; q++) {
      float s = meet(q, at[size_t(k)]);
      while (s <= z[size_t(k)]) s = meet(q, at[size_t(--k)]);
      at[size_t(++k)] = q;
      z[size_t(k)] = s;
      z[size_t(k) + 1] = std::numeric_limits<float>::infinity();
    }
    k = 0;
    for (int q = 0; q < n; q++) {
      while (z[size_t(k) + 1] < float(q)) k++;
      const int p = at[size_t(k)];
      ref(q) = float((q - p) * (q - p)) + g[size_t(p)];
    }
  };
  for (int y = 0; y < f.h; y++) run(f.w, [&](int x) -> float& { return f.at(x, y); });
  for (int x = 0; x < f.w; x++) run(f.h, [&](int y) -> float& { return f.at(x, y); });
}

constexpr float kFar = 1e9f;

// How far each pixel's middle is from the outline where `cover` is a half, more than 0 inside.
Field depth_of(const Field& cover) {
  Field in(cover.w, cover.h), out(cover.w, cover.h);
  for (size_t i = 0; i < cover.v.size(); i++) {
    in.v[i] = cover.v[i] >= 0.5f ? kFar : 0;   // to the nearest pixel outside
    out.v[i] = cover.v[i] >= 0.5f ? 0 : kFar;  // to the nearest inside
  }
  nearest(in);
  nearest(out);
  Field depth(cover.w, cover.h);
  for (size_t i = 0; i < cover.v.size(); i++) {
    const float near_side = std::sqrt(in.v[i]) - std::sqrt(out.v[i]);
    // Beside the outline what is covered says where in the pixel it runs.
    depth.v[i] = std::fabs(near_side) <= 1.0f ? std::clamp(cover.v[i] - 0.5f, -0.5f, 0.5f)
                                              : near_side - std::copysign(0.5f, near_side);
  }
  return depth;
}

// The painting's light over the face, run far beyond a texel so no stroke of it is seen, and its
// mean.
struct Painting {
  Field light;
  float mean = 0;
};
Painting painting_of(const ReliefLetter& l) {
  constexpr int kReach = 3;
  Painting p{Field(l.w, l.h)};
  if (l.light.empty()) {
    p.mean = l.tone;
    std::ranges::fill(p.light.v, l.tone);
    return p;
  }
  float all = 0;
  for (size_t i = 0; i < l.in.size(); i++)
    if (l.in[i] != 0) p.mean += l.light[i], all += 1;
  p.mean = all > 0 ? p.mean / all : 0;
  for (int y = 0; y < l.h; y++)
    for (int x = 0; x < l.w; x++) {
      float sum = 0, weight = 0;
      for (int b = std::max(0, y - kReach); b <= std::min(l.h - 1, y + kReach); b++)
        for (int a = std::max(0, x - kReach); a <= std::min(l.w - 1, x + kReach); a++) {
          const size_t i = size_t(b) * size_t(l.w) + size_t(a);
          const float near =
              1 - float((a - x) * (a - x) + (b - y) * (b - y)) / float((kReach + 1) * (kReach + 1));
          if (l.in[i] == 0 || near <= 0) continue;
          sum += near * l.light[i], weight += near;
        }
      p.light.at(x, y) = weight > 0 ? sum / weight : p.mean;
    }
  return p;
}

float smooth(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3 - 2 * t);
}

}  // namespace

void MetalRamp::take(const uint8_t* rgb) {
  const float light = 0.3f * float(rgb[0]) + 0.6f * float(rgb[1]) + 0.1f * float(rgb[2]);
  auto& s = sum_[std::min(sum_.size() - 1, size_t(light / 8))];
  for (size_t k = 0; k < 3; k++) s[k] += float(rgb[k]);
  s[3] += 1;
}

bool MetalRamp::empty() const {
  return std::ranges::all_of(sum_, [](const auto& s) { return s[3] <= 0; });
}

std::array<float, 3> MetalRamp::at(float light) const {
  const float at = light / 8 - 0.5f;
  // The steps near it weighed together by how much of the metal each is and set to the lightness:
  // a step of a few odd texels (a stain) would else stand as a line of its own along every slope.
  constexpr float kReach = 3.5f;
  std::array<float, 4> near{};
  for (size_t i = 0; i < sum_.size(); i++)
    if (const float w = 1 - std::abs(static_cast<float>(i) - at) / kReach; w > 0)
      for (size_t k = 0; k < 4; k++) near[k] += sum_[i][k] * w;
  if (near[3] > 0) {
    const float own = (0.3f * near[0] + 0.6f * near[1] + 0.1f * near[2]) / near[3];
    const float to = light / std::max(own, 1.0f) / near[3];
    return {std::min(255.0f, near[0] * to), std::min(255.0f, near[1] * to),
            std::min(255.0f, near[2] * to)};
  }
  int below = -1, above = -1;
  for (int i = 0; i < int(sum_.size()); i++) {
    if (sum_[size_t(i)][3] <= 0) continue;
    if (float(i) <= at || below < 0) below = i;
    if (float(i) >= at && above < 0) above = i;
  }
  if (below < 0) return {light, light, light};
  if (above < 0) above = below;
  const auto& a = sum_[size_t(below)];
  const auto& b = sum_[size_t(above)];
  const float t =
      above > below ? std::clamp((at - float(below)) / float(above - below), 0.0f, 1.0f) : 0.0f;
  // Past the ramp's ends its last colour, lighter or darker.
  const float past =
      above == below ? std::clamp((at + 0.5f) / (float(below) + 0.5f), 0.4f, 1.5f) : 1.0f;
  std::array<float, 3> out{};
  for (size_t k = 0; k < 3; k++)
    out[k] = std::min(255.0f, (a[k] / a[3] * (1 - t) + b[k] / b[3] * t) * past);
  return out;
}

void smooth_relief(ReliefLetter& l, int speck, int pit) {
  const auto at = [&](int x, int y) { return size_t(y) * size_t(l.w) + size_t(x); };
  const auto in = [&](int x, int y) {
    return x >= 0 && y >= 0 && x < l.w && y < l.h && l.in[at(x, y)] != 0;
  };
  // A texel made metal is as light as the metal round it.
  const auto fill = [&](int x, int y) {
    float sum = 0, count = 0;
    for (int b = y - 1; b <= y + 1; b++)
      for (int a = x - 1; a <= x + 1; a++)
        if (in(a, b)) sum += l.light[at(a, b)], count += 1;
    if (count > 0) l.light[at(x, y)] = sum / count;
    l.in[at(x, y)] = 1;
  };
  // The parts of one kind, each its texels and whether it touches the picture's side.
  const auto each_part = [&](uint8_t kind, bool corners, auto done) {
    std::vector<uint8_t> seen(l.in.size(), 0);
    for (int y = 0; y < l.h; y++)
      for (int x = 0; x < l.w; x++) {
        if (seen[at(x, y)] != 0 || l.in[at(x, y)] != kind) continue;
        std::vector<std::array<int, 2>> part = {{x, y}};
        seen[at(x, y)] = 1;
        bool open = false;
        for (size_t i = 0; i < part.size(); i++) {
          const int px = part[i][0], py = part[i][1];
          for (int b = -1; b <= 1; b++)
            for (int a = -1; a <= 1; a++) {
              if (a != 0 && b != 0 && !corners) continue;
              const int qx = px + a, qy = py + b;
              if (qx < 0 || qy < 0 || qx >= l.w || qy >= l.h) {
                open = true;
                continue;
              }
              if (seen[at(qx, qy)] != 0 || l.in[at(qx, qy)] != kind) continue;
              seen[at(qx, qy)] = 1;
              part.push_back({qx, qy});
            }
        }
        done(part, open);
      }
  };
  each_part(1, true, [&](const auto& part, bool) {
    if (int(part.size()) < speck)
      for (const auto& [x, y] : part) l.in[at(x, y)] = 0;
  });
  each_part(0, false, [&](const auto& part, bool open) {
    if (!open && int(part.size()) <= pit)
      for (const auto& [x, y] : part) fill(x, y);
  });
  std::vector<std::array<int, 2>> nicks;
  for (int y = 0; y < l.h; y++)
    for (int x = 0; x < l.w; x++)
      // Never one open upward or downward, which is where two strokes meet.
      if (!in(x, y) && in(x, y - 1) && in(x, y + 1) && (in(x - 1, y) || in(x + 1, y)))
        nicks.push_back({x, y});
  for (const auto& [x, y] : nicks) fill(x, y);
}

assets::Image draw_relief(const ReliefLetter& letter, const ReliefLook& look, int width, int height,
                          const ReliefRoom& room, int d) {
  assets::Image out{width, height, {}};
  out.rgba.assign(size_t(width) * size_t(height) * 4, 0);
  const int rw = std::max(1, int(std::lround(room.w))), rh = std::max(1, int(std::lround(room.h)));
  const int rx = int(std::lround(room.x)), ry = int(std::lround(room.y));
  const std::vector<float> traced = trace_shape(letter.in, letter.w, letter.h, rw, rh);
  Field cover(width, height);
  for (int y = std::max(0, -ry); y < rh && ry + y < height; y++)
    for (int x = std::max(0, -rx); x < rw && rx + x < width; x++)
      cover.at(rx + x, ry + y) = traced[size_t(y) * size_t(rw) + size_t(x)];
  const float unit = float(d);
  blur(cover, int(std::lround(look.round * unit)));
  // The blur spread the outline's crossing over its reach: a pixel wide again.
  const float steep = std::max(1.0f, 2 * look.round * unit);
  for (float& c : cover.v) c = std::clamp(0.5f + (c - 0.5f) * steep, 0.0f, 1.0f);
  const Field depth = depth_of(cover);
  Field soft = depth;  // the slope's turns, without the creases where two edges meet
  blur(soft, std::max(1, d / 5));
  const Painting painting = painting_of(letter);
  const float tw = float(letter.w) / float(rw), th = float(letter.h) / float(rh);
  const int off_x = int(std::lround(look.drop_x * unit)),
            off_y = int(std::lround(look.drop_y * unit));
  for (int y = 0; y < height; y++)
    for (int x = 0; x < width; x++) {
      const float face = cover.at(x, y);
      // The rim, under the face.
      const float away = std::min(-depth.at(x - off_x, y - off_y), -depth.at(x, y)) / unit;
      float rim = std::clamp((look.rim_w - away) * unit + 0.5f, 0.0f, 1.0f);
      if (look.rim_fade > 0) rim = 1 - smooth((away - look.rim_w) / look.rim_fade);
      const float alpha = face + (1 - face) * rim;
      if (alpha <= 0) continue;
      std::array<float, 3> metal = look.rim;
      if (face > 0) {
        const float gx = soft.at(x + 1, y) - soft.at(x - 1, y),
                    gy = soft.at(x, y + 1) - soft.at(x, y - 1);
        const float long_ = std::max(std::sqrt(gx * gx + gy * gy), 1e-3f);
        // An edge turned up: the letter lies below it, so the depth grows downward.
        const float up = (0.95f * gy + 0.3f * gx) / std::max(long_, 0.6f);
        const float edge = 1 - smooth(std::max(depth.at(x, y), 0.0f) / (look.slope * unit));
        const float own = painting.light.between((float(x - rx) + 0.5f) * tw - 0.5f,
                                                 (float(y - ry) + 0.5f) * th - 0.5f);
        const float light = painting.mean + (own - painting.mean) * look.painted +
                            edge * up * (up > 0 ? look.lit : look.dark);
        metal = look.metal.at(light);
      }
      uint8_t* to = &out.rgba[(size_t(y) * size_t(width) + size_t(x)) * 4];
      const float share = face / alpha;
      for (size_t k = 0; k < 3; k++)
        to[k] = uint8_t(
            std::lround(std::clamp(metal[k] * share + look.rim[k] * (1 - share), 0.0f, 255.0f)));
      to[3] = uint8_t(std::lround(255 * std::min(alpha, 1.0f)));
    }
  return out;
}

}  // namespace ge::classic
