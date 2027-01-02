// A shooter's looks (look.hpp): the switch's options, the liquids' alphas, the textures' filters,
// the world's options and post settings by the look, the light scales and the palette grade. The
// settings themselves are look_cvars.cpp's.
//
// ge:summary A shooter's looks: the switch's options, liquids' alphas, world options, post
// ge:summary settings, the palette grade
// ge:keywords look classic modern palette grade quantize see-through-liquids watervis liquid_alphas
// ge:keywords fbskins fullbright_allowed
// ge:keywords parse_forced_colours world_options post_settings light_scale palette_grade
// ge:keywords gamma_grade
// ge:skill classic shooter render
// ge:test tests/classic_look_test.cpp
#include "shooters_edge/classic/app/look.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "bsp/map_fog.hpp"
#include "console/words.hpp"
#include "core/libm/libm.hpp"
#include "shooters_edge/classic/map_look.hpp"

namespace ge::classic::look {

namespace ba = ge::bsp::app;
namespace gr = ge::render;
namespace gc = ge::console;

void apply_enhance(Picture& picture, const gc::Cvars& cvars) {
  if (!picture.enhance) {
    for (const ge::classic::SwitchSpec& s : ge::classic::switches()) picture.ce.*s.field = false;
  } else if (!picture.enhance_applied) {
    for (const ge::classic::SwitchSpec& s : ge::classic::switches())
      if (const gc::Cvar* c = cvars.find(s.id); c != nullptr) picture.ce.*s.field = c->on();
  }
  picture.enhance_applied = picture.enhance;
}

Look look_of(const Picture& picture) { return picture.classic ? Look::classic : Look::modern; }

bool parse_look(std::string_view word, Look* out) {
  if (word == "classic") {
    *out = Look::classic;
    return true;
  }
  if (word == "modern") {
    *out = Look::modern;
    return true;
  }
  return false;
}

const char* look_name(Look look) { return look == Look::classic ? "classic" : "modern"; }

bool parse_level(std::string_view word, Stop* out) {
  if (word == "low")
    *out = Stop::low;
  else if (word == "medium")
    *out = Stop::medium;
  else if (word == "high")
    *out = Stop::high;
  else
    return false;
  return true;
}

const char* stop_name(Stop stop) {
  constexpr const char* kNames[] = {"off", "low", "medium", "high"};
  return kNames[static_cast<size_t>(stop)];
}

Stops custom_stops(const Picture& picture) {
  const auto stop = [](bool on, const std::string& level) {
    Stop s = Stop::high;
    if (!on) return Stop::off;
    parse_level(level, &s);
    return s;
  };
  return {stop(picture.ce.shadows, picture.shadows_quality),
          stop(picture.ce.water, picture.water_quality),
          stop(picture.ce.skies, picture.skies_quality)};
}

bool figures_cast(const Picture& picture) {
  const Stop shadows = custom_stops(picture).shadows;
  if (look_of(picture) != Look::modern || shadows == Stop::off) return false;
  return shadows != Stop::low || picture.living < 0 || picture.living > 0.5 ||
         picture.raytrace > 0.5;
}

namespace {

// THE SHADOWS' STOPS on the renderer: the lights whose cubes the moving casters draw into, their
// edges and the capsules. Low keeps the walls' kept cubes alone (no figure casts); medium the
// figures' from the kCasterLights lights that light them most, hard-edged (one compare: their
// soft edges are nearly all of what the casters cost), with no capsules for the other lights; high
// soft by each light's size, and the capsules.
// At medium and high r_shadows_lights says how many lights get the casters' cube and
// r_shadows_moving how many moving lights a cube of the walls drawn afresh every frame (six passes
// of the world's casters).
constexpr bool kCastsAt[] = {false, false, true, true};
constexpr bool kSoftAt[] = {false, false, false, true};
constexpr bool kCapsulesAt[] = {false, false, false, true};

// The map's lights softened near them over this share of their half reach (bsp_draw.hpp's
// Options::near_soft): a torch's wall a few times its half-reach light, never a white disc.
constexpr double kNearSoft = 0.4;

}  // namespace

void liquid_alphas(const Picture& picture, const double map[4], bool allowed, double out[4]) {
  const double water = map[0] >= 0 ? map[0] : picture.water_alpha;
  out[0] = water;
  for (int i = 1; i < 4; ++i) out[i] = map[i] >= 0 ? map[i] : water;
  const bool clear = allowed && picture.water_clear == 1;
  for (int i = 0; i < 4; ++i) out[i] = clear ? std::clamp(out[i], 0.0, 1.0) : 1.0;
}

ge::classic::Switches liquids_drawn(const Picture& picture) {
  ge::classic::Switches on = picture.ce;
  // The ooze and the melt are solid from above and from below as they are; the air over them goes,
  // which would stand between two players.
  if (picture.water_clear != 1) on.fumes = on.heathaze = false;
  if (picture.mirrors == 0) on.water = false;
  return on;
}

void map_liquid_alphas(const ge::bsp::Map& map, double out[4]) {
  const char* keys[4] = {"wateralpha", "slimealpha", "lavaalpha", "telealpha"};
  for (int i = 0; i < 4; ++i) {
    out[i] = -1;
    if (map.entities.empty()) continue;
    const ge::bsp::Entity& world = map.entities[0];
    std::string text = world.get(keys[i]);
    if (text.empty()) text = world.get(std::string("_") + keys[i]);
    double v = 0;
    if (!text.empty() && console::parse_number(text, v)) out[i] = std::max(v, 0.0);
  }
}

bool watervis_allowed(const std::vector<std::pair<std::string, std::string>>& serverinfo) {
  for (const auto& [key, value] : serverinfo) {
    if (key != "watervis") continue;
    double v = 0;
    return !console::parse_number(value, v) || v > 0;
  }
  return true;
}

double fullbright_allowed(const std::vector<std::pair<std::string, std::string>>& serverinfo) {
  double unsaid = 1;
  for (const auto& [key, value] : serverinfo) {
    double v = 0;
    if (key == "fbskins" && console::parse_number(value, v)) return std::clamp(v, 0.0, 1.0);
    if (key == "*gamedir" && value == "fortress") unsaid = 0;
  }
  return unsaid;
}

bool crisp_textures(const Picture& picture, Look look) {
  std::string mode;
  for (const char ch : picture.texture_mode)
    if (ch != ' ' && ch != '\t')
      mode += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  if (mode.starts_with("GL_")) mode.erase(0, 3);
  if (mode.starts_with("NEAREST")) return true;
  if (mode.starts_with("LINEAR")) return false;
  // As the look draws them: the classic look's crisp in the software renderer's picture
  // (vid_ref soft), filtered in the 3D-card renderer's.
  return look == Look::classic && picture.software();
}

namespace {

// The 3D-card renderer's filter: the mip nearest the footprint (r_texturemode as the classic look
// draws them, or a MIPMAP_NEAREST mode).
bool mip_nearest(const Picture& picture) {
  std::string mode;
  for (const char ch : picture.texture_mode)
    if (ch != ' ' && ch != '\t')
      mode += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  return mode.empty() || mode.ends_with("MIPMAP_NEAREST");
}

}  // namespace

bool parse_forced_colours(std::string_view top, std::string_view bottom, int* out_top,
                          int* out_bottom) {
  if (top == "off" && bottom.empty()) {
    *out_top = *out_bottom = -1;
    return true;
  }
  const auto number = [](std::string_view v, int* out) {
    if (v.empty() || v.size() > 3) return false;
    int n = 0;
    for (char c : v) {
      if (c < '0' || c > '9') return false;
      n = n * 10 + (c - '0');
    }
    *out = std::min(n, kColourRows - 1);
    return true;
  };
  int t = 0, b = 0;
  if (!number(top, &t)) return false;
  if (bottom.empty()) {
    b = t;
  } else if (!number(bottom, &b)) {
    return false;
  }
  *out_top = t;
  *out_bottom = b;
  return true;
}

// The post pass's key (render/wgsl/frame.wgsl's kWhiteKey): where the exposure puts a white face
// under the open day.
constexpr double kDayWhite = 0.78;

// The living light's share of the frame's white (Options::living_bright) at r_living_bright 1: its
// 1 is the painted light's 1, which the frame shows at kDayWhite.
constexpr double kLivingWhite = 1 / kDayWhite;

// r_fastsky's colour (0..255).
constexpr double kFastSky[3] = {70, 90, 120};

ba::Options world_options(Look look, ba::Options base, const Picture& picture) {
  return world_options(look, std::move(base), picture, custom_stops(picture));
}

ba::Options world_options(Look look, ba::Options base, const Picture& picture, const Stops& stops) {
  // r_fastsky, either look: the sky one plain blue-grey.
  base.fast_sky = picture.fast_sky;
  for (int k = 0; k < 3; ++k) base.sky_colour[k] = kFastSky[k] / 255.0;
  // Quake II's own flash edge (shooters_edge/classic/app/q2_fx_switches.hpp; another game's
  // default changes nothing).
  const ge::classic::Q2FxSwitches& q2 = picture.q2fx;
  // r_anisotropy (every game's) the filtered textures' taps.
  if (picture.anisotropy > 0) base.anisotropy = static_cast<int>(std::lround(picture.anisotropy));
  if (q2.dlight_falloff >= 0) base.dlight_falloff = q2.dlight_falloff == 0 ? 2 : 1;
  base.picmip = std::clamp(picture.picmip, 0, 4);  // r_picmip
  base.fullbright = picture.fullbright;            // r_fullbright
  if (picture.lightmap_only) {                     // r_lightmap: grey faces, the light alone
    base.flat_walls = base.flat_floors = true;
    for (int k = 0; k < 3; ++k) base.wall_colour[k] = base.floor_colour[k] = kLightmapGrey;
  }
  if (look == Look::classic) {
    base.mode = ba::Mode::classic;
    base.classic_light = light_scale(picture);                      // intensity, r_modulate
    base.classic_lift = std::clamp(picture.light_lift, -1.0, 1.0);  // gl_brightness
    if (!picture.dynamic) base.dynamic_strength = 0;  // r_dynamic 0: no moment's light
    base.lighting = ba::Lighting::lightmaps;
    base.crisp = crisp_textures(picture, look);  // r_texturemode, else crisp
    base.classic_filtered = !base.crisp;
    base.software = picture.software() && base.crisp;  // vid_ref soft: the colourmap's light
    if (!picture
             .software()) {  // vid_ref gl: the 3D-card renderer's (the game's numbers: the caller)
      base.gl_mip_nearest = mip_nearest(picture);
      base.gl_glow = false;
    }
  } else {
    base.mode = ba::Mode::v2;
    // THE MODERN LOOK KEEPS THE CLASSIC'S LIGHT: a classic map is lit by its own lightmaps (the
    // cache's rebake of them under r_rebake: the caller attaches it), multiplied with the
    // painted colours as its game multiplied them, so the rooms are as dark and as bright as the
    // map was made; the look adds to that light (the figures' shadows on it, relief, glow,
    // effects) and never restates it with real-time lights, which no map was balanced for.
    base.lighting = ba::Lighting::lightmaps;
    base.lightmap_shadows = true;  // r_shadows_live: the figures' shadows on the lightmaps
    base.painted_light = true;
    // A fully lit face shows its painted colour: the frame's exposure puts the open day's white
    // at kDayWhite, so the lightmaps' 1 is its inverse. No floor of light: the maps' dark
    // corners are as dark as the classic's (a floor lifted dm2's big room 15 % over it; the
    // se-client lab's --light-match holds the two within 5 %).
    base.brightness *= 1 / (kDayWhite * ba::Options{}.brightness);
    base.minlight = 0;
    // intensity, r_modulate: the map's light, scaled where the classic look scales it
    base.painted_gain = light_scale(picture);
    base.strength *= light_scale(picture);
    base.crisp = crisp_textures(picture, look);  // r_texturemode, else filtered
    base.dynamic_strength = picture.dynamic ? picture.fx_lights : 0;
    base.lava_glow = picture.lava_glow;
    base.slime_glow = picture.slime_glow;
    base.lava_bright = picture.lava_bright;
    base.slime_fumes = picture.slime_fumes;
    base.fire_glow = picture.fire_glow;
    base.fire_pace = picture.fire_pace;
    base.water_pace = picture.water_pace;
    base.water_specks = picture.water_specks;
    base.water_warp = picture.water_warp;
    base.fill_shadows = picture.fill_shadows > 0.5;
    base.light_sources = int(std::lround(std::clamp(picture.light_sources, 0.0, 2.0)));
    base.glow =
        picture.ce.glow ? picture.glow : 1;  // r_glow off: the bright texels as the classic's
    base.near_soft = kNearSoft;
    base.pack_sky = stops.skies == Stop::off;  // r_skies off: the pack's own scrolling sky
    const auto at = static_cast<size_t>(stops.shadows);
    if (stops.shadows == Stop::off) base.shadowed = 0;  // r_shadows_live off: none cast
    // The figures' shadows from the r_shadows_lights lights that light them most, found among
    // twice as many round the eye (the farthest left out first); r_shadows_moving moving lights
    // the walls' shadows too.
    const int casters = std::clamp(int(picture.shadows_lights), 1, ba::kCasterLights);
    base.caster_lights = kCastsAt[at] ? casters : 0;
    // Under the lamps' own light (r_living) a figure stands in the light of a few of them alone: a
    // quarter of that many shade it.
    base.living_shades = stops.shadows == Stop::off ? 1 : (casters + 3) / 4;  // the level's own
    base.overlay_lights = 2 * casters;
    base.soft_casters = kSoftAt[at];
    base.capsules = kCapsulesAt[at];
    base.moving_casters =
        kCastsAt[at] ? std::clamp(int(picture.shadows_moving), 0, kMostMovingShadows) : 0;
    // r_relief and r_parallax: the enhanced textures' normal, roughness and height maps.
    base.relief = picture.ce.relief;
    if (!picture.ce.parallax) base.parallax = 0;
    // r_rebake: the light bounced round the rooms from the cache's rebake, under the live lights.
    base.rebake_bounce = picture.ce.rebake;
    base.flicker = picture.ce.flicker;  // r_flicker: the flames' light and the styles waver
    // r_reflections: the room mirrored in the faces by their gloss (none with r_mirrors 0).
    base.reflections =
        picture.ce.reflections && picture.mirrors != 0 ? std::max(picture.reflect, 0.0) : 0;
    base.mirror_level = mirrors_level(picture);  // r_mirrors 2: no moment's light in a mirror
    // r_ao: the corners, creases and the floor under the figures darkened by how little they see.
    base.ao = picture.ce.ao ? std::clamp(picture.ao_strength, 0.0, 1.0) : 0;
    base.ao_radius_m = std::max(picture.ao_radius, 1.0) * ge::bsp::kUnitM;
    // r_raytrace: the lights' shadows and the corners' shade by rays (bsp.wgsl's traced_shadow).
    base.raytrace = picture.raytrace > 2.5   ? 3
                    : picture.raytrace > 1.5 ? 2
                    : picture.raytrace > 0.5 ? 1
                                             : 0;
    base.raytrace_rays = std::clamp(int(picture.raytrace_rays), 1, 8);
    base.raytrace_half = picture.raytrace_half > 0.5;
    // The lamps' own light (r_living), shown against the frame's white as brightly as the painted
    // light is. Whether it lights a map, and how brightly, is the map's to say where the player did
    // not (client/world/world_living.hpp).
    base.living_bright = kLivingWhite * light_scale(picture);
  }
  return base;
}

bool lights_coloured(const Picture& picture, ge::bsp::Family family) {
  if (picture.colored_lights <= 0) return false;
  if (picture.colored_lights == 1) return true;
  switch (map_look(family, 0).first_colours) {  // 2: as the game's own renderer first drew it
    case FirstColours::lit_file:
      return picture.load_lit;
    case FirstColours::hardware:
      return !picture.software();
    case FirstColours::always:
      return true;
  }
  return true;
}

double effects_glow(Look look, const Picture& picture) {
  return look == Look::classic ? 1 : picture.fx_glow;
}

gr::PostSettings post_settings(Look look, const Picture& picture) {
  gr::PostSettings s;
  s.bloom = look == Look::classic || !picture.ce.bloom ? 0 : picture.bloom;  // r_bloom 0: none
  // The classic look is the painted colours times their light, worked out as the games did: shown
  // as it is, at the scale the world's passes write (a white face's luminance times the lightmaps'
  // brightness), never exposed or through the tone curve's toe, which sank the dark textures
  // toward black and took the blue out of their greys.
  if (look == Look::classic) s.display = ba::Options{}.brightness;
  // The modern look keeps the tone curve's shoulder but not its toe: the classic textures are
  // painted dark, and the toe took their blues and greys to brown.
  s.toe = false;
  return s;
}

double upscale_sharpen(const Picture& picture, Look look) {
  return resolves(picture, look) && picture.scale_smooth != 0
             ? std::clamp(picture.scale_sharpen, 0.0, 1.0)
             : 0.0;
}

bool resolves(const Picture& picture, Look look) {
  if (render_step(picture) < 1) return true;
  const int by = picture.scale_smooth;
  return look == Look::modern && (by == 1 || by >= 3);
}

double render_step(const Picture& picture) {
  // The classic look as the 3D cards drew it (vid_ref gl): at the screen's own size, its textures
  // and specks filtered, whatever r_scale (the software look's smaller picture) says.
  if (look_of(picture) == Look::classic && !picture.software()) return 1.0;
  const double s = picture.render_scale;
  return s >= 0.7071 ? 1.0 : s >= 0.3536 ? 0.5 : 0.25;
}

double model_light(const Picture& picture, Look look) {
  const ge::classic::Q2FxSwitches& q2 = picture.q2fx;
  const double mod = std::max(picture.light_modulate, 0.0);
  const double total = q2.double_light ? mod * mod : mod;
  if (look == Look::classic) return total;  // the classic models take no other modulate
  // The modern look's models are lit at the world's brightness, its modulate in it already.
  return mod > 0 ? total / mod : 0;
}

double light_scale(const Picture& picture) {
  return std::clamp(picture.light_intensity, 1.0, 5.0) * std::max(picture.light_modulate, 0.0) / 2;
}

std::vector<float> palette_grade(std::span<const uint8_t> palette) {
  std::vector<float> table = gr::identity_grade();
  const size_t colours = palette.size() / 3;
  if (colours == 0) return table;
  // The same palette makes the same table: the last one is kept for the next map's load.
  static std::mutex kept_lock;
  static std::vector<uint8_t> kept_palette;
  static std::vector<float> kept_table;
  {
    const std::lock_guard hold(kept_lock);
    if (std::ranges::equal(kept_palette, palette)) return kept_table;
  }
  std::vector<double> rgb(colours * 3);
  for (size_t i = 0; i < rgb.size(); ++i) rgb[i] = double(palette[i]) / 255.0;
  // The colours by red: a search walks out from the entry's red both ways and stops where the red
  // alone is farther than the best (the sums only grow). It starts from the entry before's pick and
  // keeps the first of equals, so the pick is the one a search of every colour makes.
  std::vector<uint32_t> by_red(colours);
  for (size_t c = 0; c < colours; ++c) by_red[c] = static_cast<uint32_t>(c);
  std::ranges::stable_sort(by_red, {}, [&](uint32_t c) { return rgb[size_t(c) * 3]; });
  std::vector<double> reds(colours);
  for (size_t i = 0; i < colours; ++i) reds[i] = rgb[size_t(by_red[i]) * 3];
  size_t pick = 0;
  for (size_t e = 0; e + 2 < table.size(); e += 3) {
    const double at[3] = {double(table[e]), double(table[e + 1]), double(table[e + 2])};
    const auto part = [&](size_t c, size_t k) {
      const double x = at[k] - rgb[c * 3 + k];
      return x * x;
    };
    double best = part(pick, 0) + part(pick, 1) + part(pick, 2);
    const auto try_colour = [&](size_t c, double d) {
      d += part(c, 1);
      if (d > best) return;
      d += part(c, 2);
      if (d < best || (d == best && c < pick)) best = d, pick = c;
    };
    const size_t from = static_cast<size_t>(std::ranges::lower_bound(reds, at[0]) - reds.begin());
    for (size_t i = from; i < colours; ++i) {
      const double d = part(by_red[i], 0);
      if (d > best) break;
      try_colour(by_red[i], d);
    }
    for (size_t i = from; i-- > 0;) {
      const double d = part(by_red[i], 0);
      if (d > best) break;
      try_colour(by_red[i], d);
    }
    for (size_t k = 0; k < 3; ++k) table[e + k] = float(palette[pick * 3 + k]) / 255.0f;
  }
  const std::lock_guard hold(kept_lock);
  kept_palette.assign(palette.begin(), palette.end());
  kept_table = table;
  return table;
}

std::vector<float> gamma_grade(std::vector<float> table, double gamma) {
  if (gamma == 1) return table;
  for (float& v : table) v = static_cast<float>(std::pow(std::fmax(0.0, double(v)), gamma));
  return table;
}

}  // namespace ge::classic::look
