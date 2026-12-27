// The map's bake scene (map_scene.hpp) charted, a chart a lit face, the bake run, and the cache's
// codec.
//
// ge:summary Defines rebake_map (map to bake scene, charts, the bake) and the rebake cache codec
// ge:keywords bsp brush rebake bake scene chart rgb9e5 cache codec
// ge:skill brush render
// ge:test tests/brush_rebake_test.cpp
#include "brush/rebake.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "bake/chart.hpp"
#include "brush/map_scene.hpp"

namespace ge::brush {

namespace {

constexpr uint32_t kMagic = 0x42524547u;  // "GERB" little-endian
constexpr uint32_t kVersion = 2;          // 1: no bounce

void put32(std::vector<uint8_t>& b, uint32_t v) {
  for (int k = 0; k < 4; k++) b.push_back(static_cast<uint8_t>(v >> (8 * k)));
}

uint32_t get32(const uint8_t* p) {
  return uint32_t{p[0]} | uint32_t{p[1]} << 8 | uint32_t{p[2]} << 16 | uint32_t{p[3]} << 24;
}

}  // namespace

uint32_t pack_rgb9e5(const float rgb[3]) {
  constexpr double kMax = 65408.0;  // (511 / 512) x 2^16
  double c[3];
  for (int k = 0; k < 3; k++) c[k] = std::clamp(static_cast<double>(rgb[k]), 0.0, kMax);
  if (!(c[0] == c[0])) c[0] = 0;  // NaN
  if (!(c[1] == c[1])) c[1] = 0;
  if (!(c[2] == c[2])) c[2] = 0;
  const double most = std::max(c[0], std::max(c[1], c[2]));
  int e = 0;
  static_cast<void>(std::frexp(most, &e));  // most = m 2^e, m in [0.5, 1): floor(log2 most) = e - 1
  int shared = most > 0 ? std::max(-16, e - 1) + 16 : 0;
  double denom = std::ldexp(1.0, shared - 15 - 9);
  if (std::floor(most / denom + 0.5) >= 512) {
    denom *= 2;
    shared++;
  }
  uint32_t out = static_cast<uint32_t>(shared) << 27;
  for (int k = 0; k < 3; k++) {
    const auto m = static_cast<uint32_t>(std::min(511.0, std::floor(c[k] / denom + 0.5)));
    out |= m << (9 * k);
  }
  return out;
}

void unpack_rgb9e5(uint32_t packed, float rgb[3]) {
  const double scale = std::ldexp(1.0, static_cast<int>(packed >> 27) - 15 - 9);
  for (int k = 0; k < 3; k++) rgb[k] = static_cast<float>(((packed >> (9 * k)) & 511u) * scale);
}

bool rebake_map(const Map& map, const RebakeInput& input, const RebakeOptions& options,
                Rebaked* out, std::string* error) {
  MapScene made = map_scene(map, input);
  bake::Scene& scene = made.scene;
  std::vector<uint32_t> tris;
  std::vector<uint32_t> chart_of(map.surfaces.size(), bake::kNoChart);
  for (size_t si = 0; si < map.surfaces.size(); si++) {
    if (!made.flat[si]) continue;
    tris.clear();
    for (uint32_t i = made.first[si]; i + 3 <= made.first[si] + map.surfaces[si].count; i += 3)
      tris.push_back(i / 3);
    chart_of[si] = bake::add_chart(scene, tris, options.luxel_m);
  }
  if (!bake::pack_charts(scene, options.atlas_width)) {
    *error = "the rebake's charts do not fit an atlas " + std::to_string(options.atlas_width) +
             " luxels wide; pass a wider atlas or a coarser luxel (RebakeOptions). Skill: brush.";
    return false;
  }
  const bake::Lightmap lm = bake::bake_scene(scene, options.bake, &out->stats);
  if (lm.stopped) {
    *error = "cancelled";
    return false;
  }
  out->width = lm.width;
  out->height = lm.height;
  const size_t n = size_t{lm.width} * lm.height;
  out->rgb9e5.resize(n);
  out->bounce.resize(n);
  out->dir.resize(n * 4);
  for (size_t i = 0; i < n; i++) {
    out->rgb9e5[i] = pack_rgb9e5(&lm.rgb[i * 3]);
    float b[3];
    for (int k = 0; k < 3; k++) b[k] = std::max(lm.rgb[i * 3 + k] - lm.direct[i * 3 + k], 0.0f);
    out->bounce[i] = pack_rgb9e5(b);
    for (int k = 0; k < 3; k++) {
      const double v = std::clamp(static_cast<double>(lm.dir[i * 4 + k]), -1.0, 1.0);
      out->dir[i * 4 + k] = static_cast<uint8_t>(std::floor(v * 127.5 + 128.0));  // -1..1 to 0..255
    }
    out->dir[i * 4 + 3] = lm.dir[i * 4 + 3] > 0 ? 255 : 0;
  }
  out->lm.assign(map.vertices.size() * 2, -1.0f);
  for (size_t si = 0; si < map.surfaces.size(); si++) {
    if (chart_of[si] == bake::kNoChart) continue;
    const bake::Chart& ch = scene.charts[chart_of[si]];
    const Surface& s = map.surfaces[si];
    for (uint32_t i = s.first; i < s.first + s.count; i++) {
      const uint32_t v = map.indices[i];
      const double p[3] = {scene.positions[size_t{v} * 3], scene.positions[size_t{v} * 3 + 1],
                           scene.positions[size_t{v} * 3 + 2]};
      bake::chart_uv(ch, lm.width, lm.height, p, &out->lm[size_t{v} * 2]);
    }
  }
  return true;
}

std::vector<uint8_t> write_rebaked(const Rebaked& baked) {
  std::vector<uint8_t> b;
  const size_t luxels = baked.rgb9e5.size();
  b.reserve(20 + luxels * 12 + baked.lm.size() * 4);
  put32(b, kMagic);
  put32(b, kVersion);
  put32(b, baked.width);
  put32(b, baked.height);
  put32(b, static_cast<uint32_t>(baked.lm.size() / 2));
  for (const uint32_t v : baked.rgb9e5) put32(b, v);
  b.insert(b.end(), baked.dir.begin(), baked.dir.end());
  for (size_t i = 0; i < luxels; i++) put32(b, i < baked.bounce.size() ? baked.bounce[i] : 0);
  for (const float f : baked.lm) {
    uint32_t u = 0;
    std::memcpy(&u, &f, 4);
    put32(b, u);
  }
  return b;
}

bool read_rebaked(std::span<const uint8_t> bytes, Rebaked* out, std::string* error) {
  auto refuse = [&](const std::string& what) {
    *error =
        "rebaked lightmap cache: " + what + "; delete the cache file and rebake. Skill: brush.";
    return false;
  };
  if (bytes.size() < 20 || get32(bytes.data()) != kMagic) return refuse("not a rebake file");
  const uint32_t version = get32(bytes.data() + 4);
  if (version != 1 && version != kVersion) return refuse("written by another version");
  const uint32_t w = get32(bytes.data() + 8), h = get32(bytes.data() + 12);
  const uint32_t verts = get32(bytes.data() + 16);
  const uint64_t luxels = uint64_t{w} * h;
  const uint64_t per = version == 1 ? 8 : 12;
  if (w > 16384 || h > 16384 || bytes.size() != 20 + luxels * per + uint64_t{verts} * 8) {
    return refuse("its size does not match its header");
  }
  const auto count = static_cast<size_t>(luxels);  // at most 16384 squared: fits any size_t
  out->width = w;
  out->height = h;
  out->rgb9e5.resize(count);
  const uint8_t* p = bytes.data() + 20;
  for (size_t i = 0; i < count; i++, p += 4) out->rgb9e5[i] = get32(p);
  out->dir.assign(p, p + count * 4);
  p += count * 4;
  out->bounce.clear();
  if (version >= 2) {
    out->bounce.resize(count);
    for (size_t i = 0; i < count; i++, p += 4) out->bounce[i] = get32(p);
  }
  out->lm.resize(size_t{verts} * 2);
  for (float& f : out->lm) {
    const uint32_t u = get32(p);
    std::memcpy(&f, &u, 4);
    p += 4;
  }
  return true;
}

}  // namespace ge::brush
