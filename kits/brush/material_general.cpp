// The material reader (material.hpp): a definition's general words by table (`kGeneralWords`:
// the sun, the surface's flags, deforms, fog, the sky, cull and sort), and a whole definition read.
//
// ge:summary The material reader: a definition's general words by table, a definition read
// ge:keywords material shader script general-words surfaceparm deform fog sky cull sort
// ge:skill brush
// ge:test tests/brush_material_test.cpp
#include "brush/material.hpp"

#include "brush/material_internal.hpp"

namespace ge::brush {

using namespace detail::material;

namespace detail::material {

Went rest_of_line(Reader& r) {
  r.cur.skip_line();
  return Went::on;
}

Went sun(Reader& r) {
  Sun& s = r.out.sun;
  s.set = true;
  for (float* v :
       {&s.colour[0], &s.colour[1], &s.colour[2], &s.intensity, &s.degrees, &s.elevation})
    *v = number(r.cur.word(true));
  return Went::on;
}

// The compile's light from the material's faces: their strength, the largest piece a face is
// cut into, and the picture whose colour is the light's.
Went surface_light(Reader& r) {
  const std::string_view word = r.cur.word(true);
  if (word.empty())
    r.note("q3map_surfacelight gives no strength");
  else
    r.out.surface_light = number(word);
  return Went::on;
}

Went light_subdivide(Reader& r) {
  const std::string_view word = r.cur.word(true);
  if (!word.empty()) r.out.light_subdivide = number(word);
  return Went::on;
}

// A picture's name, lower case, into `out`; nothing given leaves it as it was.
Went picture_name(Reader& r, std::string& out) {
  const std::string_view word = r.cur.word(true);
  if (word.empty()) return Went::on;
  out.clear();
  for (const char c : word) out += lower(c);
  return Went::on;
}

Went light_image(Reader& r) { return picture_name(r, r.out.light_image); }

Went editor_image(Reader& r) {
  picture_name(r, r.out.editor_image);
  return rest_of_line(r);
}

// A kind of deform: its word (`text` is the start of `text0` to `text7`), and how the rest of
// its line fills the deform (null: the word is all of it); false when a value is missing.
struct DeformWord {
  std::string_view word;  // lower case
  bool prefix;
  DeformKind kind;
  bool (*fill)(Reader& r, std::string_view word, Deform& d);
};
constexpr DeformWord kDeformWords[] = {
    {"autosprite", false, DeformKind::autosprite, nullptr},
    {"autosprite2", false, DeformKind::autosprite2, nullptr},
    {"projectionshadow", false, DeformKind::projection_shadow, nullptr},
    {"wave", false, DeformKind::wave,
     [](Reader& r, std::string_view, Deform& d) {
       const std::string_view div = r.cur.word(true);
       if (div.empty()) return false;
       const double by = real(div);
       if (by == 0) r.note("deformVertexes wave divides by 0: the spread is 100");
       d.spread = by == 0 ? 100.0f : float(1.0 / by);
       wave_of(r, &d.wave);
       // The second generation's sign on the frequency is not the clock's: it says which way the
       // vertex goes (`along_rise`), and from -999 down the number under it is the pace of a drip.
       if (r.rules() != MaterialRules::q3 && d.wave.frequency < 0) {
         constexpr float kDrip = 999;
         const float pace = -d.wave.frequency;
         d.along_rise = pace >= kDrip ? -1 : 1;
         d.wave.frequency = pace >= kDrip ? pace - kDrip : pace;
       }
       return true;
     }},
    {"move", false, DeformKind::move,
     [](Reader& r, std::string_view, Deform& d) {
       if (!values(r, {&d.move[0], &d.move[1], &d.move[2]})) return false;
       wave_of(r, &d.wave);
       return true;
     }},
    {"bulge", false, DeformKind::bulge,
     [](Reader& r, std::string_view, Deform& d) {
       return values(r, {&d.bulge_width, &d.bulge_height, &d.bulge_speed});
     }},
    {"normal", false, DeformKind::normals,
     [](Reader& r, std::string_view, Deform& d) {
       return values(r, {&d.wave.amplitude, &d.wave.frequency});
     }},
    {"text", true, DeformKind::text,
     [](Reader&, std::string_view word, Deform& d) {
       const int slot = word.size() > 4 ? word[4] - '0' : -1;
       d.text_slot = slot >= 0 && slot <= 7 ? slot : 0;
       return true;
     }},
};

// A deform always takes one of the material's three places, even when its kind is unknown or
// its line is short of a value: it then does nothing.
Went deform(Reader& r) {
  const std::string_view kind = r.cur.word(true);
  if (kind.empty()) {
    r.note("deformVertexes names no kind");
    return Went::on;
  }
  if (r.out.deforms.size() == kMostDeforms) {
    r.note("a fourth deformVertexes is not kept");
    return Went::on;
  }
  Deform& d = r.out.deforms.emplace_back();
  for (const DeformWord& w : kDeformWords) {
    if (!is_word(kind, w.word, w.prefix)) continue;
    d.kind = w.kind;
    if (w.fill != nullptr && !w.fill(r, kind, d)) {
      r.note("deformVertexes " + std::string(kind) + " is short of a value: it does nothing");
      d = Deform{};
    }
    return Went::on;
  }
  r.note("unknown deformVertexes kind " + quoted(kind) + ": it does nothing");
  return Went::on;
}

Went clamp_time(Reader& r) {
  const std::string_view word = r.cur.word(true);
  if (!word.empty()) r.out.clamp_time = number(word);
  return Went::on;
}

constexpr SurfaceWord kSurfaceWords[] = {
    {"water", 0, 0x20},
    {"slime", 0, 0x10},
    {"lava", 0, 0x8},
    {"playerclip", 0, 0x10000},
    {"monsterclip", 0, 0x20000},
    {"nodrop", 0, 0x80000000u},
    {"nonsolid", 0x4000, 0},
    {"origin", 0, 0x1000000},
    {"trans", 0, 0x20000000},
    {"detail", 0, 0x8000000},
    {"structural", 0, 0x10000000},
    {"areaportal", 0, 0x8000},
    {"clusterportal", 0, 0x100000},
    {"donotenter", 0, 0x200000},
    {"fog", 0, kFogContents},
    {"sky", 0x4, 0},
    {"lightfilter", 0x8000, 0},
    {"alphashadow", 0x10000, 0},
    {"hint", 0x100, 0},
    {"slick", 0x2, 0},
    {"noimpact", 0x10, 0},
    {"nomarks", 0x20, 0},
    {"ladder", 0x8, 0},
    {"nodamage", 0x1, 0},
    {"metalsteps", 0x1000, 0},
    {"flesh", 0x40, 0},
    {"nosteps", 0x2000, 0},
    {"nodraw", 0x80, 0},
    {"pointlight", 0x800, 0},
    {"nolightmap", 0x400, 0},
    {"nodlight", 0x20000, 0},
    {"dust", 0x40000, 0},
};

}  // namespace detail::material

std::span<const SurfaceWord> q3_surface_words() { return kSurfaceWords; }

namespace detail::material {

// A name the table does not hold is a map compiler's own word: nothing is set, nothing said.
Went surface_word(Reader& r) {
  const std::string_view word = r.cur.word(true);
  std::span<const SurfaceWord> table = kSurfaceWords;
  if (r.options != nullptr && !r.options->surface_words.empty()) table = r.options->surface_words;
  for (const SurfaceWord& row : table) {
    if (!is_word(word, row.word)) continue;
    r.out.surface_flags |= row.surface;
    r.out.contents |= row.contents;
    break;
  }
  return Went::on;
}

Went no_mipmaps(Reader& r) {
  r.out.no_mipmaps = r.out.no_picmip = true;
  return Went::on;
}
Went no_picmip(Reader& r) {
  r.out.no_picmip = true;
  return Went::on;
}
Went polygon_offset(Reader& r) {
  r.out.polygon_offset = true;
  return Went::on;
}
Went entity_mergable(Reader& r) {
  r.out.entity_mergable = true;
  return Went::on;
}
Went portal(Reader& r) {
  r.out.sort = sort_class::kPortal;
  return Went::on;
}

Went fog(Reader& r) {
  if (!vector_of(r, r.out.fog_colour, 3)) return r.refuse("fogParms' colour is not ( r g b )");
  const std::string_view depth = r.cur.word(true);
  if (depth.empty()) {
    r.note("fogParms gives no depth");
    return Went::on;
  }
  r.out.fog_depth = number(depth);
  r.cur.skip_line();
  return Went::on;
}

// `<far pictures> <cloud height> <near pictures>`, "-" for no pictures: a sky only with all three.
Went sky(Reader& r) {
  std::string_view words[3];
  for (std::string_view& word : words) {
    word = r.cur.word(true);
    if (!word.empty()) continue;
    r.note("skyParms is short of a value: the material is not a sky");
    return Went::on;
  }
  if (words[0] != "-") r.out.sky_outer = words[0];
  if (words[2] != "-") r.out.sky_inner = words[2];
  const float height = number(words[1]);
  r.out.cloud_height = height != 0 ? height : 512;
  r.out.sky = true;
  return Went::on;
}

Went light(Reader& r) {
  r.cur.word(true);
  return Went::on;
}

constexpr Named<Cull> kCulls[] = {
    {"none", Cull::none}, {"twosided", Cull::none}, {"disable", Cull::none},
    {"back", Cull::back}, {"backside", Cull::back}, {"backsided", Cull::back},
};

Went cull(Reader& r) {
  const std::string_view side = r.cur.word(true);
  if (side.empty())
    r.note("cull names no side");
  else if (!pick(side, kCulls, &r.out.cull))
    r.note("unknown cull side " + quoted(side) + ": the side is kept");
  return Went::on;
}

constexpr Named<float> kSorts[] = {
    {"portal", sort_class::kPortal},         {"sky", sort_class::kSky},
    {"opaque", sort_class::kOpaque},         {"decal", sort_class::kDecal},
    {"seethrough", sort_class::kSeeThrough}, {"banner", sort_class::kBanner},
    {"additive", sort_class::kAdditive},     {"nearest", sort_class::kNearest},
    {"underwater", sort_class::kUnderwater},
};

Went sort(Reader& r) {
  const std::string_view word = r.cur.word(true);
  if (word.empty())
    r.note("sort gives no class");
  else if (!pick(word, kSorts, &r.out.sort))
    r.out.sort = number(word);
  return Went::on;
}

// `( r g b ) value` into `into`; a vector that does not read, or no value, is noted and the
// word set aside. `linear` decides when the value is a far distance (`into.linear`); null: the
// sky's, a density of at most 1.
Went fog_vars(Reader& r, std::string_view said, FogVars& into, bool (*linear)(float, bool)) {
  float colour[3] = {};
  if (!vector_of(r, colour, 3)) {
    r.cur.skip_line();
    return Went::on;
  }
  const std::string_view word = r.cur.word(true);
  if (word.empty()) {
    r.note(std::string(said) + " gives no value");
    return Went::on;
  }
  const float value = number(word);
  const bool multi = r.rules() == MaterialRules::rtcw_multi;
  if (linear == nullptr && value > 1) {  // the sky's: a density, at most 1
    r.note(std::string(said) + "' density is above 1: the word is set aside");
    return Went::on;
  }
  if (said == "waterfogvars" && value == 0) return Went::on;  // no fog under water
  into.set = true;
  for (int i = 0; i < 3; ++i) into.colour[i] = colour[i];
  into.value = value;
  into.linear = linear != nullptr && linear(value, multi);
  return Went::on;
}

Went sky_fog_vars(Reader& r) { return fog_vars(r, "skyfogvars", r.out.sky_fog, nullptr); }
// The map's fog: a far distance from 1 (multiplayer: above 1), else a density.
Went map_fog_vars(Reader& r) {
  return fog_vars(r, "fogvars", r.out.map_fog,
                  [](float v, bool multi) { return multi ? v > 1 : v >= 1; });
}
// The fog under water: a far distance above 1, else a density.
Went water_fog_vars(Reader& r) {
  return fog_vars(r, "waterfogvars", r.out.water_fog, [](float v, bool) { return v > 1; });
}

Went sun_material(Reader& r) {
  const std::string_view word = r.cur.word(true);
  if (word.empty())
    r.note("sunshader names no material");
  else
    r.out.sun_material = std::string(word);
  return Went::on;
}

// A light grid multiplier: only a value above 0 is taken.
Went grid_scale(Reader& r, float& into) {
  const std::string_view word = r.cur.word(true);
  if (!word.empty() && number(word) > 0) into = number(word);
  return Went::on;
}
Went grid_ambient(Reader& r) { return grid_scale(r, r.out.light_grid_ambient); }
Went grid_directed(Reader& r) { return grid_scale(r, r.out.light_grid_directed); }

Went no_fog(Reader& r) {
  r.out.no_fog = true;
  return Went::on;
}
Went picmip2(Reader& r) {
  r.out.picmip2 = true;
  return Went::on;
}
Went allow_compress(Reader& r) {
  r.out.compress = Compress::allow;
  return Went::on;
}
Went no_compress(Reader& r) {
  r.out.compress = Compress::never;
  return Went::on;
}

struct GeneralWord {      // NOLINT(clang-analyzer-optin.performance.Padding): fields in row order
  std::string_view word;  // lower case
  bool prefix;
  Went (*read)(Reader&);
  uint8_t rules = takes::kAll;  // the rules that take the word (`takes`)
};
constexpr GeneralWord kGeneralWords[] = {
    {"qer_editorimage", false, editor_image},
    {"qer", true, rest_of_line},  // an editor's words
    {"q3map_sun", false, sun},
    {"q3map_surfacelight", false, surface_light},
    {"q3map_lightsubdivide", false, light_subdivide},
    {"q3map_lightimage", false, light_image},
    {"deformvertexes", false, deform},
    {"tesssize", false, rest_of_line},
    {"clamptime", false, clamp_time},
    {"q3map", true, rest_of_line},  // a map compiler's words
    {"surfaceparm", false, surface_word},
    {"nomipmaps", false, no_mipmaps},
    {"nomipmap", false, no_mipmaps, takes::kWolfMulti},
    {"nopicmip", false, no_picmip},
    {"picmip2", false, picmip2, takes::kWolfSingle},
    {"polygonoffset", false, polygon_offset},
    {"entitymergable", false, entity_mergable},
    {"fogparms", false, fog},
    {"portal", false, portal},
    {"skyparms", false, sky},
    {"light", false, light},
    {"cull", false, cull},
    {"sort", false, sort},
    {"nofog", false, no_fog, takes::kWolf},
    {"skyfogvars", false, sky_fog_vars, takes::kWolf},
    {"fogvars", false, map_fog_vars, takes::kWolf},
    {"waterfogvars", false, water_fog_vars, takes::kWolf},
    {"sunshader", false, sun_material, takes::kWolf},
    {"lightgridmulamb", false, grid_ambient, takes::kWolf},
    {"lightgridmuldir", false, grid_directed, takes::kWolf},
    {"allowcompress", false, allow_compress, takes::kWolf},
    {"nocompress", false, no_compress, takes::kWolf},
};

}  // namespace detail::material

namespace detail::material {

// A whole definition, the cursor just past its name.
void definition(Reader& r) {
  const std::string_view open = r.cur.word();
  if (open.empty() || open.front() != '{') {
    r.refuse("expected '{' after the name, found " + quoted(open));
    return;
  }
  for (;;) {
    const std::string_view word = r.cur.word();
    if (word.empty()) {
      r.refuse("the definition has no closing '}'");
      return;
    }
    if (word.front() == '}') break;
    if (word.front() == '{') {
      if (stage(r) == Went::refused) return;
      continue;
    }
    const GeneralWord* known = nullptr;
    const uint8_t bit = rules_bit(r.rules());
    for (const GeneralWord& row : kGeneralWords)
      if (known == nullptr && (row.rules & bit) != 0 && is_word(word, row.word, row.prefix))
        known = &row;
    if (known == nullptr) {
      r.refuse("unknown word " + quoted(word));
      return;
    }
    if (known->read(r) == Went::refused) return;
  }
  if (r.out.stages.empty() && !r.out.sky && (r.out.contents & kFogContents) == 0)
    r.refuse("no stage, and neither a sky nor fog");
}

}  // namespace detail::material

}  // namespace ge::brush
