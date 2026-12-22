// The living light's lamps, family by family (living_lamps.hpp).
//
// ge:summary Defines living_lamps and material_lights
// ge:keywords bsp brush living-light lamps panel surface-light sky sun material_lights
// ge:skill brush render
// ge:test tests/brush_living_test.cpp
#include "brush/living_lamps.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace ge::brush {

namespace {

constexpr uint32_t kSkyFlag = 0x4;  // the surface flag a sky's faces carry (`surfaceparm sky`)
constexpr double kPi = 3.14159265358979323846;
constexpr double kPanelShown = 128.0;  // a lightmap byte's worth of the bake's unit
constexpr double kLampWide = 0.25;     // m: a lamp's half width at most, for its shadows' edges
constexpr double kLampOut = 4;         // map units a panel's lamp stands out of its wall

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
    b.kind = bake::LightKind::spot;  // lit in front only, less toward its edge-on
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
    const double bytes = sl.strength * p.area / 4;
    for (int k = 0; k < 3; k++) b.colour[k] = sl.colour[k] * bytes * kUnitM * kUnitM / kPanelShown;
    b.core = std::max(std::sqrt(p.area / kPi), 4.0) * kUnitM;
    b.radius = std::min(b.core, kLampWide);
    b.reach = std::min(1.2 * std::sqrt(std::max(bytes, 1.0)) * kUnitM, 64.0);
    out->push_back(b);
  }
}

// A 38 map's panels as surface lights: a panel shows its texture's colour, saturated as a lamp's
// glass is, at its value (map_scene.cpp's glow, which is what the faces gave before they were
// lamps), and a face that shows L lights a point d off by L A / (pi d^2).
std::vector<SurfaceLight> panels_38(const Map& map, std::span<const std::array<float, 3>> albedo,
                                    float sky[3]) {
  constexpr double kLampUnit = 250;  // a panel of this value shows white
  std::vector<SurfaceLight> out(map.textures.size());
  for (size_t t = 0; t < map.textures.size(); t++) {
    const Texture& tex = map.textures[t];
    if (tex.lamp <= 0 || tex.liquid != Liquid::none) continue;
    const std::array<float, 3> a = t < albedo.size() ? albedo[t] : std::array<float, 3>{1, 1, 1};
    const double top = std::max({double{a[0]}, double{a[1]}, double{a[2]}, 1e-6});
    const double shown = tex.lamp / kLampUnit;
    SurfaceLight& sl = out[t];
    sl.strength = shown * kPanelShown * 4 / kPi;
    for (int k = 0; k < 3; k++) {
      const double c = a[size_t(k)] / top;
      sl.colour[k] = c * c;
    }
    sl.sky = tex.sky;
    for (int k = 0; k < 3 && tex.sky; k++)
      sky[k] = std::max(sky[k], static_cast<float>(sl.colour[k] * shown));
  }
  return out;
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
    if (!found)
      for (double& v : c) v = 1;
    const double top = std::max({c[0], c[1], c[2]});
    for (int k = 0; k < 3; k++) sl.colour[k] = top > 0 ? c[k] / top : 1;
  }
  return out;
}

LivingInput living_lamps(const Map& map, std::vector<std::array<float, 3>> albedo,
                         std::span<const TextureGlow> glows, const MaterialLights* lights) {
  LivingInput in;
  in.light.albedo = std::move(albedo);
  std::vector<bake::Light>& lamps = in.light.lights;
  if (map.family == Family::v46) {
    // The faces' own pieces are the compile's many; here they are panels.
    std::vector<SurfaceLight> sky, panels;
    if (lights != nullptr) sky = panels = lights->by_texture;
    for (SurfaceLight& s : sky)
      if (!s.sky) s = {};
    for (size_t t = 0; t < panels.size() && t < map.textures.size(); t++)
      if (map.textures[t].liquid != Liquid::none) panels[t] = {};  // it glows as a face
    Map46Lights m = map46_bake_lights(map, sky, lights != nullptr ? &lights->sun : nullptr);
    lamps = std::move(m.lights);
    for (int k = 0; k < 3; k++) in.light.sky[k] = m.sky[k];
    add_panels(map, panels, &lamps);
    in.panels = true;
    return in;
  }
  lamps = sourced_bake_lights(map, glows);
  for (const LightEntity& l : light_entities(map)) in.style.push_back(l.style);
  if (map.family == Family::v38) {
    const std::vector<SurfaceLight> panels = panels_38(map, in.light.albedo, in.light.sky);
    add_panels(map, panels, &lamps);
    in.panels = true;
  }
  return in;
}

}  // namespace ge::brush
