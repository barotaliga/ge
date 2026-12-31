// The living light's lamps, family by family (living_lamps.hpp).
//
// ge:summary Defines living_lamps and material_lights
// ge:keywords bsp brush living-light lamps panel surface-light sky sun material_lights
// ge:skill bsp render
// ge:test tests/bsp_living_test.cpp
#include "bsp/living_lamps.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

#include "bsp/fittings.hpp"
#include "bsp/srgb.hpp"
#include "relight/field.hpp"

namespace ge::bsp {

namespace {

constexpr uint32_t kSkyFlag = 0x4;  // the surface flag a sky's faces carry (`surfaceparm sky`)
constexpr double kPi = 3.14159265358979323846;
constexpr double kPanelShown = 128.0;  // a lightmap byte's worth of the bake's unit
constexpr double kLampWide = 0.25;     // m: a lamp's half width at most, for its shadows' edges
constexpr double kLampOut = 4;         // map units a panel's lamp stands out of its wall
constexpr double kJoinedAtM = 2;       // m: where lights joined into one give what they gave apart

double luma_of(const double c[3]) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

// How far a colour is from grey, 0..1.
double tint_of(const double c[3]) {
  const auto [least, most] = std::minmax({c[0], c[1], c[2]});
  return most > 0 ? 1 - least / most : 0;
}

// `c`'s hue in linear light, its brightest channel kept: the later families' compiles multiply
// their lights' colours as they are shown.
template <class T>
void linear_hue(T c[3]) {
  const double top = std::max({double{c[0]}, double{c[1]}, double{c[2]}});
  if (!(top > 0)) return;
  for (int k = 0; k < 3; k++) c[k] = static_cast<T>(top * srgb_decode(std::max(c[k] / top, 0.0)));
}

// The panels of `by_texture` as lamps: a face of strength s and area A gives s A / 4 bytes a map
// unit off in front of it, as a 46 map's compile has it (lights.hpp).
void add_panels(const Map& map, std::span<const SurfaceLight> by_texture,
                std::vector<bake::Light>* out) {
  std::vector<uint8_t> lit(map.textures.size(), 0);
  for (size_t t = 0; t < lit.size() && t < by_texture.size(); t++)
    lit[t] = by_texture[t].strength > 0 && !by_texture[t].sky;
  for (const Panel& p : lit_panels(map, lit, kStripUnits)) {
    const SurfaceLight& sl = by_texture[p.texture];
    bake::Light b;
    // A panel lights in front only, less toward its edge-on; a flame drawn on a face shines all
    // round, on the wall behind it and on what it burns on.
    const bool flame = p.texture < map.textures.size() && map.textures[p.texture].fire;
    b.kind = flame ? bake::LightKind::point : bake::LightKind::spot;
    b.cone_cos[0] = 1;
    b.cone_cos[1] = 0;
    float at[3], way[3];
    for (int k = 0; k < 3; k++) {
      at[k] = static_cast<float>(p.centre[k] + p.normal[k] * kLampOut);
      way[k] = static_cast<float>(p.normal[k]);
    }
    to_engine(at, b.pos);
    to_engine(way, b.dir);
    const double long_way =
        std::sqrt(b.dir[0] * b.dir[0] + b.dir[1] * b.dir[1] + b.dir[2] * b.dir[2]);
    for (double& v : b.dir) v /= long_way;
    // A 38 map's strength is one unit of a face's own value.
    const double bytes = sl.strength * (map.family == Family::v38 ? p.given : p.area) / 4;
    for (int k = 0; k < 3; k++) b.colour[k] = sl.colour[k] * bytes * kUnitM * kUnitM / kPanelShown;
    b.core = std::max(std::sqrt(p.area / kPi), 4.0) * kUnitM;
    b.radius = std::min(b.core, kLampWide);
    b.reach = std::min(1.2 * std::sqrt(std::max(bytes, 1.0)) * kUnitM, 64.0);
    out->push_back(b);
  }
}

// THE 38 FAMILY'S COMPILE. Its lamps are faces: a texture's value v, in its picture's mean colour,
// gives 0.4 v A / d^2 bytes d units off in front of an area A, and a sky's faces the same. A mean
// is first scaled by two, or as far as its brightest channel reaches white, for what a face gives
// and for what it throws on: the maps are lit by the second as much as by the first.
constexpr double kValueScale = 0.4;
constexpr double kTintUnits = 64;  // a bulb this near a panel is that panel's

// How far the compile scales a mean colour (linear) as it is shown.
double lift_of(const std::array<float, 3>& mean, double shown[3]) {
  for (int k = 0; k < 3; k++) shown[k] = srgb_encode(std::clamp(double{mean[size_t(k)]}, 0.0, 1.0));
  const double top = std::max({shown[0], shown[1], shown[2]});
  return top > 0 ? std::min(2.0, 1 / top) : 1;
}

// Its panels as surface lights (each by a unit of its value), and in `sky` what its sky shows. The
// colour is linear light of a brightest channel 1: the compile multiplies the means as they are
// shown. A sky's mean is `lights`', for its faces are drawn with no picture of their own.
std::vector<SurfaceLight> panels_38(const Map& map, std::span<const std::array<float, 3>> albedo,
                                    const MaterialLights* lights, float sky[3]) {
  std::vector<SurfaceLight> out(map.textures.size());
  for (size_t t = 0; t < map.textures.size(); t++) {
    const Texture& tex = map.textures[t];
    if (tex.lamp <= 0 || tex.liquid != Liquid::none) continue;
    double c[3] = {1, 1, 1}, lift = 1;
    if (!tex.sky && t < albedo.size()) lift = lift_of(albedo[t], c);
    if (tex.sky && lights != nullptr && t < lights->by_texture.size())
      std::copy_n(lights->by_texture[t].colour, 3, c);
    const double top = std::max({c[0], c[1], c[2], 1e-6});
    SurfaceLight& sl = out[t];
    sl.strength = 4 * kValueScale * std::min(top * lift, 1.0);
    for (int k = 0; k < 3; k++) sl.colour[k] = srgb_decode(c[k] / top);
    sl.sky = tex.sky;
    // A whole sky of v over a face is pi times its share.
    for (int k = 0; k < 3 && tex.sky; k++)
      sky[k] = std::max(sky[k], static_cast<float>(sl.colour[k] * sl.strength * tex.lamp / 4 * kPi /
                                                   kPanelShown));
  }
  return out;
}

// Gives each bulb the map names no colour for the colour of the panel it hangs at: a mapper sets
// one before a lit window or a lamp's glass to light the wall round it.
void tint_bulbs(const std::vector<LightEntity>& bulbs, std::span<const bake::Light> panels,
                std::span<bake::Light> lamps) {
  for (size_t i = 0; i < bulbs.size() && i < lamps.size(); i++) {
    if (bulbs[i].own_colour) continue;
    double best = kTintUnits * kUnitM * kTintUnits * kUnitM;
    const bake::Light* near = nullptr;
    for (const bake::Light& p : panels) {
      double d2 = 0;
      for (int k = 0; k < 3; k++) d2 += (p.pos[k] - bulbs[i].pos[k]) * (p.pos[k] - bulbs[i].pos[k]);
      if (d2 >= best) continue;
      best = d2;
      near = &p;
    }
    if (near == nullptr) continue;
    const double of = luma_of(near->colour), has = luma_of(lamps[i].colour);
    for (int k = 0; k < 3 && of > 0; k++) lamps[i].colour[k] = near->colour[k] * has / of;
  }
}

double off2(const bake::Light& a, const bake::Light& b) {
  double d2 = 0;
  for (int k = 0; k < 3; k++) d2 += (a.pos[k] - b.pos[k]) * (a.pos[k] - b.pos[k]);
  return d2;
}

// The lights in one lamp as one (living_lamps.hpp): each point light goes into the first of its
// style within kOneLampM, which stands where the strongest does and gives at kJoinedAtM what they
// all gave there.
void join_lamps(LivingInput& in) {
  std::vector<bake::Light>& lamps = in.light.lights;
  in.style.resize(lamps.size(), 0);
  std::vector<double> given(lamps.size());  // what each gives at kJoinedAtM, of its colour
  size_t kept = 0;
  for (size_t i = 0; i < lamps.size(); i++) {
    const bake::Light l = lamps[i];
    const double gives = relight::lamp_fall(l, kJoinedAtM);
    size_t at = kept;
    if (l.kind == bake::LightKind::point && gives > 0)
      for (size_t j = 0; j < kept && at == kept; j++)
        if (lamps[j].kind == bake::LightKind::point && given[j] > 0 && in.style[j] == in.style[i] &&
            off2(lamps[j], l) < kOneLampM * kOneLampM)
          at = j;
    if (at == kept) {
      lamps[kept] = l;
      in.style[kept] = in.style[i];
      given[kept++] = gives;
      continue;
    }
    const bake::Light had = lamps[at];
    const double was = luma_of(had.colour) * given[at], more = luma_of(l.colour) * gives;
    // One flame has one hue, that of the light in it that has most (relight/fixture.hpp).
    const bake::Light& hue = tint_of(l.colour) > tint_of(had.colour) ? l : had;
    bake::Light one = more > was ? l : had;
    one.reach = had.reach > 0 && l.reach > 0 ? std::max(had.reach, l.reach) : 0;
    const double now = relight::lamp_fall(one, kJoinedAtM);
    const double of = std::max(luma_of(hue.colour), 1e-9);
    for (int k = 0; k < 3; k++) one.colour[k] = hue.colour[k] * (was + more) / (of * now);
    lamps[at] = one;
    given[at] = now;
  }
  lamps.resize(kept);
  in.style.resize(kept);
}

bool shows_sky(const Map& map) {
  return std::any_of(map.surfaces.begin(), map.surfaces.end(), [&map](const Surface& s) {
    return s.kind == SurfaceKind::sky ||
           (s.texture < map.textures.size() && map.textures[s.texture].sky);
  });
}

}  // namespace

MaterialLights material_lights(const Map& map, const MaterialBook& book,
                               const PictureMean& mean_of) {
  MaterialLights out;
  out.by_texture.resize(map.textures.size());
  for (size_t t = 0; t < map.textures.size(); t++) {
    const Material* m = book.find(map.textures[t].name);
    if (m == nullptr || m->refused()) continue;
    if (!out.sun.set && m->sun.set) out.sun = m->sun;
    if (!(m->surface_light > 0)) continue;
    SurfaceLight& sl = out.by_texture[t];
    sl.strength = m->surface_light;
    sl.subdivide = m->light_subdivide;
    sl.sky = m->sky || (m->surface_flags & kSkyFlag) != 0;
    double c[3] = {1, 1, 1};
    bool found = false;
    for (const std::string_view name :
         {std::string_view(m->light_image), std::string_view(m->editor_image),
          std::string_view(map.textures[t].name)})
      if (!found && mean_of) found = mean_of(name, c);
    // A sky whose light picture the game never shipped: its sun's colour, else the first of the
    // pictures it is drawn with.
    if (!found && sl.sky && m->sun.set) {
      for (int k = 0; k < 3; k++) c[k] = std::max(m->sun.colour[k], 0.0f);
      found = c[0] + c[1] + c[2] > 0;
    }
    for (const Stage& stage : m->stages) {
      if (found || !sl.sky || !mean_of) break;
      for (const Picture& p : stage.layers[0].frames)
        if (!found && p.kind == PictureKind::file) found = mean_of(p.name, c);
    }
    if (!found)
      for (double& v : c) v = 1;
    const double top = std::max({c[0], c[1], c[2]});
    for (int k = 0; k < 3; k++) sl.colour[k] = top > 0 ? c[k] / top : 1;
  }
  return out;
}

namespace {

LivingInput lamps_as_told(const Map& map, std::vector<std::array<float, 3>> albedo,
                          std::span<const TextureGlow> glows, const MaterialLights* lights,
                          const std::optional<bake::SkyDome>& dome) {
  LivingInput in;
  if (const Map off = lights_off(map); !off.entities.empty())
    in.off = map.family == Family::v46 ? map46_bake_lights(off, {}, nullptr).lights
                                       : map_bake_lights(off);
  if (dome && shows_sky(map)) in.dome = dome;
  in.light.albedo = std::move(albedo);
  std::vector<bake::Light>& lamps = in.light.lights;
  if (map.family == Family::v46) {
    // The faces' own pieces are the compile's many; here they are panels.
    std::vector<SurfaceLight> sky, panels;
    // A version 47 map paints its hour by its sun: a low warm one, a moon. Ours has another.
    if (map.version == 47 && lights != nullptr && lights->sun.set && lights->sun.intensity > 0)
      in.dome.reset();
    if (lights != nullptr) sky = panels = lights->by_texture;
    for (SurfaceLight& s : sky)
      if (!s.sky) s = {};
    for (size_t t = 0; t < panels.size() && t < map.textures.size(); t++)
      if (map.textures[t].liquid != Liquid::none) panels[t] = {};  // it glows as a face
    Map46Lights m = map46_bake_lights(map, sky, lights != nullptr ? &lights->sun : nullptr);
    lamps = std::move(m.lights);
    for (bake::Light& l : lamps) linear_hue(l.colour);
    for (const LightEntity& e : light_entities(map)) {
      if (!e.fitted) continue;
      const auto it = std::find_if(lamps.begin(), lamps.end(), [&e](const bake::Light& l) {
        return std::equal(l.pos, l.pos + 3, e.pos);
      });
      if (it == lamps.end()) continue;
      const auto [least, most] = std::minmax({it->colour[0], it->colour[1], it->colour[2]});
      if (e.torch && least > 0.9 * most) {  // a white one burns a flame's colour, as bright
        const double has = luma_of(it->colour), of = luma_of(e.colour);
        for (int k = 0; k < 3 && of > 0; k++) it->colour[k] = e.colour[k] * has / of;
      }
      in.hung.push_back(*it);
    }
    for (int k = 0; k < 3; k++) in.light.sky[k] = m.sky[k];
    linear_hue(in.light.sky);
    for (SurfaceLight& s : panels) linear_hue(s.colour);
    add_panels(map, panels, &lamps);
    if (in.dome)
      std::erase_if(lamps, [](const bake::Light& l) { return l.kind == bake::LightKind::sun; });
    in.panels = true;
    return in;
  }
  std::vector<LightSource> kinds;
  lamps = sourced_bake_lights(map, glows, 1, &kinds);
  widen_sky_lights(map, kinds, lamps);
  const std::vector<LightEntity> bulbs = light_entities(map);
  for (const LightEntity& l : bulbs) in.style.push_back(l.style);
  for (size_t i = 0; i < bulbs.size() && i < lamps.size(); i++)
    if (bulbs[i].fitted) in.hung.push_back(lamps[i]);
  if (map.family == Family::v38) {
    const std::vector<SurfaceLight> panels = panels_38(map, in.light.albedo, lights, in.light.sky);
    add_panels(map, panels, &lamps);
    const size_t n = std::min(bulbs.size(), lamps.size());
    for (size_t i = 0; i < n; i++)
      if (bulbs[i].own_colour) linear_hue(lamps[i].colour);
    tint_bulbs(bulbs, std::span(lamps).subspan(n), std::span(lamps).first(n));
    for (std::array<float, 3>& a : in.light.albedo) {
      double c[3];
      const double lift = lift_of(a, c);
      for (int k = 0; k < 3; k++)
        a[size_t(k)] = static_cast<float>(srgb_decode(std::min(c[k] * lift, 1.0)));
    }
    in.panels = true;
  }
  if (in.dome) {
    in.style.resize(lamps.size(), 0);
    size_t kept = 0;
    for (size_t i = 0; i < lamps.size(); i++) {
      if (i < kinds.size() && kinds[i] == LightSource::sky && in.style[i] == 0) continue;
      lamps[kept] = lamps[i];
      in.style[kept++] = in.style[i];
    }
    lamps.resize(kept);
    in.style.resize(kept);
  }
  return in;
}

}  // namespace

LivingInput living_lamps(const Map& map, std::vector<std::array<float, 3>> albedo,
                         std::span<const TextureGlow> glows, const MaterialLights* lights,
                         const std::optional<bake::SkyDome>& dome) {
  LivingInput in = lamps_as_told(map, std::move(albedo), glows, lights, dome);
  join_lamps(in);
  return in;
}

}  // namespace ge::bsp
