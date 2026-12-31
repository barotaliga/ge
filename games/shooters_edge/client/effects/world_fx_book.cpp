// The game's files' effects thrown in place of the classic ones (world_fx.hpp § THE GAME'S
// FILES' EFFECTS): the book read from `particles/*.fx`, a burst, a trail, their lights.
//
// ge:summary The game's files' particle effects: read from particles/*.fx, thrown, lit
// ge:keywords load_effects throw_scripted trail_scripted scripted_lights particles-fx book
// ge:keywords mod-effects data-driven-particles
// ge:skill render shooter
// ge:test tests/particles_effect_test.cpp
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "assets/pcx.hpp"
#include "bsp/map.hpp"
#include "render/spark.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kUnitM = ge::bsp::kUnitM;  // a map unit, m

thread_local std::vector<ge::particles::Spark> sparks;  // scratch

}  // namespace

void read_fx_palette(const SearchPath& files, std::vector<uint8_t>& out) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> lmp = find_file(files, "gfx/palette.lmp", store);
  out.assign(lmp.begin(), lmp.end());
  if (!out.empty()) return;
  const std::span<const uint8_t> pcx = find_file(files, "pics/colormap.pcx", store);
  ge::assets::IndexedImage img;
  std::string why;
  if (!pcx.empty() && ge::assets::decode_pcx(pcx, "pics/colormap.pcx", &img, &why))
    out.assign(img.palette.begin(), img.palette.end());
}

void load_effects(const SearchPath& files, ge::particles::Book& book,
                  std::vector<std::string>& faults) {
  for (const ge::vfs::Listed& l : ge::vfs::list(files.vfs)) {
    if (!l.name.starts_with("particles/") || !l.name.ends_with(".fx")) continue;
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(files, l.name, store);
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    std::string error;
    if (!ge::particles::parse_effects(text, l.name, book, error)) faults.push_back(error);
  }
}

bool throw_scripted(FxState& s, std::string_view name, const double p[3], const double way[3],
                    int times, double floor_y, double t, FxFrame& out) {
  const ge::particles::Effect* e = s.book != nullptr ? s.book->find(name) : nullptr;
  if (e == nullptr) return false;
  ge::particles::Throw th;
  for (int k = 0; k < 3; ++k) {
    th.at[k] = p[k];
    th.way[k] = way[k];
  }
  th.metres = kUnitM;
  th.floor_y = floor_y;
  th.times = times;
  th.seed = s.seed++;
  th.palette = s.palette;
  sparks.clear();
  std::vector<ge::particles::Glow> glows;
  ge::particles::throw_effect(*e, th, sparks, &glows);
  ge::render::add_sparks(sparks, out.births);
  for (const ge::particles::Glow& g : glows) s.glows.push_back({g, t});
  return true;
}

bool trail_scripted(FxState& s, std::string_view name, const double from[3], const double to[3],
                    FxFrame& out) {
  const ge::particles::Effect* e = s.book != nullptr ? s.book->find(name) : nullptr;
  if (e == nullptr) return false;
  ge::particles::Throw th;
  th.metres = kUnitM;
  th.seed = s.seed++;
  th.palette = s.palette;
  sparks.clear();
  ge::particles::throw_trail(*e, from, to, th, sparks);
  ge::render::add_sparks(sparks, out.births);
  return true;
}

void light_glow(FxState& s, const LitGlow& g, double near_m) {
  for (LitGlow& had : s.glows) {
    if (had.level <= 0 || had.glow.fade_s != g.glow.fade_s) continue;
    if (!std::equal(had.glow.rgb, had.glow.rgb + 3, g.glow.rgb)) continue;
    double d2 = 0;
    for (int k = 0; k < 3; ++k)
      d2 += (had.glow.at[k] - g.glow.at[k]) * (had.glow.at[k] - g.glow.at[k]);
    if (d2 > near_m * near_m) continue;
    had = g;
    return;
  }
  s.glows.push_back(g);
}

void scripted_lights(FxState& s, double t, FxFrame& out) {
  std::erase_if(s.glows,
                [t](const LitGlow& g) { return t - g.born >= g.glow.fade_s || t < g.born; });
  for (const LitGlow& g : s.glows) {
    effects::Light l;
    const double left = 1 - (t - g.born) / g.glow.fade_s;
    for (int k = 0; k < 3; ++k) l.pos[k] = g.glow.at[k];
    // The classic rule: its reach shrinks, and its level is that reach in units over 128. One told
    // its level keeps its reach and dims.
    l.radius = g.level > 0 ? g.glow.radius_m : g.glow.radius_m * left;
    const double level = g.level > 0 ? g.level * left * left : l.radius / kUnitM / 128;
    for (int k = 0; k < 3; ++k) l.colour[k] = g.glow.rgb[k] * level;
    l.casts = true;
    out.lights.push_back(l);
  }
}

}  // namespace shooters_edge::client
