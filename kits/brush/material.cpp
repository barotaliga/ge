// The material reader (material.hpp): which definition a name finds, a definition's words read
// off the joined text, a material finished, the plain materials.
//
// HOW IT IS LAID OUT. A word of a definition is a row of `kGeneralWords` or `kStageWords`: its
// spelling, whether it matches as a prefix, and the function that reads its values. The rows
// are tried in order, so a prefix row sits after the exact words it would shadow. A value that
// is one of a few words is a `Named` table (`pick`). Everything a word can do wrong is decided
// in its own function and nowhere else: REFUSE the material (`refuse`), or NOTE it and carry on.
//
// WHAT A BAD WORD DOES, word by word, is part of how existing scripts look and is held by
// tests/brush_material_test.cpp; the rules that surprise:
// - a value missing at a line's end is a note, but the read spends the line end, so a word
//   reading SEVERAL values takes the later ones from the next line;
// - `blendfunc` with a source and no destination keeps the source, leaves the destination as it
//   stood, and does not turn depth writing off;
// - a colour of `vertex` also takes the alpha from the vertex while the alpha is still `identity`;
// - an alpha of `entity` under a colour of `identity` or `lightingDiffuse` becomes `as_colour`;
// - `alphaFunc` with an unknown test turns the test off; `depthfunc` with one keeps it;
// - a fifth `tcMod` on a stage, and a ninth stage, refuse the material.
//
// ge:summary The material reader: a definition's general and stage words by table, the finish
// ge:keywords material shader script read_materials material_book plain_material finish stage
// ge:keywords general-words stage-words merge-layers collapse fog-fade sort surfaceparm
// ge:skill brush
// ge:test tests/brush_material_test.cpp
#include "brush/material.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>

#include "brush/material_lex.hpp"

namespace ge::brush {

namespace {

using material_lex::Cursor;
using material_lex::ScriptText;

constexpr size_t kMostScripts = 4096;
constexpr size_t kMostStages = 8;
constexpr size_t kMostMoves = 4;
constexpr size_t kMostDeforms = 3;
constexpr int kMostFrames = 8;
constexpr size_t kLongestName = 63;      // a longer name is never looked up
constexpr uint32_t kFogContents = 0x40;  // a brush of fog

char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; }

// `word` against a lower-case `spelling`, ASCII case set aside; as a prefix when asked.
bool is_word(std::string_view word, std::string_view spelling, bool prefix = false) {
  if (word.size() < spelling.size() || (!prefix && word.size() != spelling.size())) return false;
  for (size_t i = 0; i < spelling.size(); ++i)
    if (lower(word[i]) != spelling[i]) return false;
  return true;
}

// A number as C reads one: the longest leading number, 0 when there is none.
double real(std::string_view word) {
  const std::string z(word);
  return std::strtod(z.c_str(), nullptr);
}
float number(std::string_view word) { return float(real(word)); }

// A colour channel from a real: cut toward zero and wrapped at 256; 0 when it is no 32-bit integer.
uint8_t channel(double v) {
  if (!(v > -2147483648.0 && v < 2147483648.0)) return 0;
  return uint8_t(uint32_t(int32_t(v)));
}

template <class T>
struct Named {
  std::string_view word;  // lower case
  T value;
};

template <class T, size_t N>
bool pick(std::string_view word, const Named<T> (&table)[N], T* out) {
  for (const Named<T>& row : table) {
    if (!is_word(word, row.word)) continue;
    *out = row.value;
    return true;
  }
  return false;
}

enum class Went : uint8_t { on, refused };

// One definition being read.
struct Reader {
  const ScriptText& text;
  Cursor cur;
  const MaterialFiles& files;
  Material& out;

  std::string place() const { return text.where(cur.word_at()); }

  void note(std::string_view what) const {
    std::string said = place();
    said.append(": ").append(out.name).append(": ").append(what);
    out.notes.push_back(std::move(said));
  }

  Went refuse(std::string_view what) const {
    std::string said = place();
    said.append(": ").append(out.name).append(": ").append(what);
    said.append("; next: fix the script, or the name is drawn as the default material");
    out.fault = std::move(said);
    return Went::refused;
  }

  bool has_picture(std::string_view name) const {
    return !files.has_picture || files.has_picture(name);
  }
};

std::string quoted(std::string_view word) {
  std::string out("'");
  out.append(word).append("'");
  return out;
}

// Values on the word's line, in order, into `into`; false at the first one missing (those
// before it are stored).
bool values(Reader& r, std::initializer_list<float*> into) {
  for (float* v : into) {
    const std::string_view word = r.cur.word(true);
    if (word.empty()) return false;
    *v = number(word);
  }
  return true;
}

// `( a b ... )` with spaces round the parentheses; false, with a note, when it is not that.
bool vector_of(Reader& r, float* v, int count) {
  std::string_view fault;
  if (r.cur.word(true) != "(") fault = "a vector does not open with ' ( '";
  for (int filled = 0; fault.empty() && filled < count; ++filled) {
    const std::string_view word = r.cur.word(true);
    if (word.empty())
      fault = "a vector is short of a number";
    else
      v[filled] = number(word);
  }
  if (fault.empty() && r.cur.word(true) != ")") fault = "a vector does not close with ' ) '";
  if (!fault.empty()) r.note(fault);
  return fault.empty();
}

constexpr Named<Cycle> kCycles[] = {
    {"sin", Cycle::sine},
    {"square", Cycle::square},
    {"triangle", Cycle::triangle},
    {"sawtooth", Cycle::saw},
    {"inversesawtooth", Cycle::inverse_saw},
    {"noise", Cycle::noise},
};

Cycle cycle_of(Reader& r, std::string_view word) {
  Cycle c = Cycle::sine;
  if (!pick(word, kCycles, &c)) r.note("unknown wave " + quoted(word) + ", read as sin");
  return c;
}

// `<cycle> <base> <amplitude> <phase> <frequency>`: what is there is kept, the rest stays 0.
void wave_of(Reader& r, Wave* w) {
  const std::string_view name = r.cur.word(true);
  if (name.empty()) return;
  w->cycle = cycle_of(r, name);
  values(r, {&w->base, &w->amplitude, &w->phase, &w->frequency});
}

// ---- general words ---------------------------------------------------------------------------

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

struct SurfaceWord {
  std::string_view word;
  uint32_t surface, contents;
};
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

// A name the table does not hold is a map compiler's own word: nothing is set, nothing said.
Went surface_word(Reader& r) {
  const std::string_view word = r.cur.word(true);
  for (const SurfaceWord& row : kSurfaceWords) {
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

struct GeneralWord {
  std::string_view word;  // lower case
  bool prefix;
  Went (*read)(Reader&);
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
    {"nopicmip", false, no_picmip},
    {"polygonoffset", false, polygon_offset},
    {"entitymergable", false, entity_mergable},
    {"fogparms", false, fog},
    {"portal", false, portal},
    {"skyparms", false, sky},
    {"light", false, light},
    {"cull", false, cull},
    {"sort", false, sort},
};

// ---- stage words -----------------------------------------------------------------------------

struct StageDraft {
  Stage stage;
  bool depth_write_said = false;
};

Picture picture_of(const Reader& r, std::string_view name, bool clamp) {
  Picture p;
  p.name = std::string(name);
  p.clamp = clamp;
  p.mipmaps = !r.out.no_mipmaps;
  p.picmip = !r.out.no_picmip;
  return p;
}

// Frame `index` of the stage's picture. A video that plays keeps frame 0 whatever is put there
// after it: the layer shows the video.
void put_frame(StageDraft& d, size_t index, Picture p) {
  std::vector<Picture>& frames = d.stage.layers[0].frames;
  if (frames.size() <= index) frames.resize(index + 1);
  if (index == 0 && frames[0].kind == PictureKind::video && p.kind != PictureKind::video) return;
  frames[index] = std::move(p);
}
void set_picture(StageDraft& d, Picture p) { put_frame(d, 0, std::move(p)); }

Went missing_picture(Reader& r, std::string_view name) {
  return r.refuse("the picture " + quoted(name) + " is not in the files");
}

Went map(Reader& r, StageDraft& d) {
  const std::string_view name = r.cur.word(true);
  if (name.empty()) return r.refuse("map names no picture");
  Picture p = picture_of(r, name, false);
  if (is_word(name, "$whiteimage")) {
    p.kind = PictureKind::white;
  } else if (is_word(name, "$lightmap")) {
    p.kind = PictureKind::lightmap;
    d.stage.layers[0].lightmap = true;
  } else if (!r.has_picture(name)) {
    return missing_picture(r, name);
  }
  set_picture(d, std::move(p));
  return Went::on;
}

Went clamp_map(Reader& r, StageDraft& d) {
  const std::string_view name = r.cur.word(true);
  if (name.empty()) return r.refuse("clampmap names no picture");
  if (!r.has_picture(name)) return missing_picture(r, name);
  set_picture(d, picture_of(r, name, true));
  return Went::on;
}

// `<frames a second> <picture>...`: up to eight are kept, the rest of the line is not looked at.
Went anim_map(Reader& r, StageDraft& d) {
  const std::string_view rate = r.cur.word(true);
  if (rate.empty()) return r.refuse("animMap gives no rate");
  Layer& layer = d.stage.layers[0];
  layer.frames_per_second = number(rate);
  for (;;) {
    const std::string_view name = r.cur.word(true);
    if (name.empty()) return Went::on;
    if (layer.animated >= kMostFrames) continue;
    if (!r.has_picture(name)) return missing_picture(r, name);
    put_frame(d, size_t(layer.animated++), picture_of(r, name, false));
  }
}

// A video that does not play leaves the stage as it was (with no picture, if it had none).
Went video_map(Reader& r, StageDraft& d) {
  const std::string_view name = r.cur.word(true);
  if (name.empty()) return r.refuse("videoMap names no video");
  if (!r.files.has_video || !r.files.has_video(name)) {
    r.note("the video " + quoted(name) + " does not play");
    return Went::on;
  }
  Picture p = picture_of(r, name, false);
  p.kind = PictureKind::video;
  set_picture(d, std::move(p));
  return Went::on;
}

constexpr Named<AlphaTest> kAlphaTests[] = {
    {"gt0", AlphaTest::above_0},
    {"lt128", AlphaTest::below_128},
    {"ge128", AlphaTest::from_128},
};

Went alpha_func(Reader& r, StageDraft& d) {
  const std::string_view test = r.cur.word(true);
  if (test.empty()) return r.refuse("alphaFunc names no test");
  d.stage.alpha_test = AlphaTest::none;
  if (!pick(test, kAlphaTests, &d.stage.alpha_test))
    r.note("unknown alphaFunc " + quoted(test) + ": no alpha test");
  return Went::on;
}

constexpr Named<DepthTest> kDepthTests[] = {
    {"lequal", DepthTest::not_behind},
    {"equal", DepthTest::equal},
};

Went depth_func(Reader& r, StageDraft& d) {
  const std::string_view test = r.cur.word(true);
  if (test.empty()) return r.refuse("depthfunc names no test");
  if (!pick(test, kDepthTests, &d.stage.depth))
    r.note("unknown depthfunc " + quoted(test) + ": the test is kept");
  return Went::on;
}

Went detail(Reader&, StageDraft& d) {
  d.stage.detail = true;
  return Went::on;
}

struct Blend {
  Factor src, dst;
  bool operator==(const Blend&) const = default;
};
constexpr Blend kOpaque{Factor::unset, Factor::unset};
constexpr Blend kAdd{Factor::one, Factor::one};
constexpr Blend kFilter{Factor::dst_colour, Factor::zero};
constexpr Blend kFilterBySource{Factor::zero, Factor::src_colour};
constexpr Blend kAlphaBlend{Factor::src_alpha, Factor::one_minus_src_alpha};

constexpr Named<Blend> kBlendWords[] = {
    {"add", kAdd},
    {"filter", kFilter},
    {"blend", kAlphaBlend},
};
constexpr Named<Factor> kSourceFactors[] = {
    {"gl_one", Factor::one},
    {"gl_zero", Factor::zero},
    {"gl_dst_color", Factor::dst_colour},
    {"gl_one_minus_dst_color", Factor::one_minus_dst_colour},
    {"gl_src_alpha", Factor::src_alpha},
    {"gl_one_minus_src_alpha", Factor::one_minus_src_alpha},
    {"gl_dst_alpha", Factor::dst_alpha},
    {"gl_one_minus_dst_alpha", Factor::one_minus_dst_alpha},
    {"gl_src_alpha_saturate", Factor::src_alpha_saturate},
};
constexpr Named<Factor> kDestinationFactors[] = {
    {"gl_one", Factor::one},
    {"gl_zero", Factor::zero},
    {"gl_src_alpha", Factor::src_alpha},
    {"gl_one_minus_src_alpha", Factor::one_minus_src_alpha},
    {"gl_dst_alpha", Factor::dst_alpha},
    {"gl_one_minus_dst_alpha", Factor::one_minus_dst_alpha},
    {"gl_src_color", Factor::src_colour},
    {"gl_one_minus_src_color", Factor::one_minus_src_colour},
};

template <size_t N>
Factor factor_of(Reader& r, std::string_view word, const Named<Factor> (&table)[N]) {
  Factor f = Factor::one;
  if (!pick(word, table, &f)) r.note("unknown blend factor " + quoted(word) + ", read as GL_ONE");
  return f;
}

Went blend_func(Reader& r, StageDraft& d) {
  const std::string_view first = r.cur.word(true);
  if (first.empty()) {
    r.note("blendfunc gives no blend");
    return Went::on;
  }
  Blend named{};
  if (pick(first, kBlendWords, &named)) {
    d.stage.src = named.src;
    d.stage.dst = named.dst;
  } else {
    d.stage.src = factor_of(r, first, kSourceFactors);
    const std::string_view second = r.cur.word(true);
    if (second.empty()) {
      r.note("blendfunc gives no destination: only its source is set");
      return Went::on;
    }
    d.stage.dst = factor_of(r, second, kDestinationFactors);
  }
  if (!d.depth_write_said) d.stage.depth_write = false;
  return Went::on;
}

constexpr Named<ColourFrom> kColours[] = {
    {"identity", ColourFrom::identity},
    {"identitylighting", ColourFrom::identity_lighting},
    {"entity", ColourFrom::entity},
    {"oneminusentity", ColourFrom::one_minus_entity},
    {"vertex", ColourFrom::vertex},
    {"exactvertex", ColourFrom::exact_vertex},
    {"lightingdiffuse", ColourFrom::diffuse_light},
    {"oneminusvertex", ColourFrom::one_minus_vertex},
};

Went rgb_gen(Reader& r, StageDraft& d) {
  Stage& s = d.stage;
  const std::string_view from = r.cur.word(true);
  if (from.empty()) {
    r.note("rgbGen names no source");
  } else if (is_word(from, "wave")) {
    wave_of(r, &s.colour_wave);
    s.colour = ColourFrom::wave;
  } else if (is_word(from, "const")) {
    float c[3] = {};
    vector_of(r, c, 3);
    for (int i = 0; i < 3; ++i) s.constant[i] = channel(double(255.0f * c[i]));
    s.colour = ColourFrom::constant;
  } else if (!pick(from, kColours, &s.colour)) {
    r.note("unknown rgbGen " + quoted(from) + ": the source is kept");
  } else if (s.colour == ColourFrom::vertex && s.alpha == AlphaFrom::identity) {
    s.alpha = AlphaFrom::vertex;
  }
  return Went::on;
}

constexpr Named<AlphaFrom> kAlphas[] = {
    {"identity", AlphaFrom::identity},
    {"entity", AlphaFrom::entity},
    {"oneminusentity", AlphaFrom::one_minus_entity},
    {"vertex", AlphaFrom::vertex},
    {"lightingspecular", AlphaFrom::specular_light},
    {"oneminusvertex", AlphaFrom::one_minus_vertex},
    {"portal", AlphaFrom::portal},
};

Went alpha_gen(Reader& r, StageDraft& d) {
  Stage& s = d.stage;
  const std::string_view from = r.cur.word(true);
  if (from.empty()) {
    r.note("alphaGen names no source");
  } else if (is_word(from, "wave")) {
    wave_of(r, &s.alpha_wave);
    s.alpha = AlphaFrom::wave;
  } else if (is_word(from, "const")) {
    s.constant[3] = channel(255.0 * real(r.cur.word(true)));
    s.alpha = AlphaFrom::constant;
  } else if (!pick(from, kAlphas, &s.alpha)) {
    r.note("unknown alphaGen " + quoted(from) + ": the source is kept");
  } else if (s.alpha == AlphaFrom::portal) {
    const std::string_view range = r.cur.word(true);
    if (range.empty()) r.note("alphaGen portal gives no range: 256");
    r.out.portal_range = range.empty() ? 256 : number(range);
  }
  return Went::on;
}

constexpr Named<CoordsFrom> kCoords[] = {
    {"environment", CoordsFrom::environment},
    {"lightmap", CoordsFrom::lightmap},
    {"texture", CoordsFrom::texture},
    {"base", CoordsFrom::texture},
};

Went tc_gen(Reader& r, StageDraft& d) {
  Layer& layer = d.stage.layers[0];
  const std::string_view from = r.cur.word(true);
  if (from.empty()) {
    r.note("tcGen names no source");
  } else if (is_word(from, "vector")) {
    vector_of(r, layer.vectors[0], 3);
    vector_of(r, layer.vectors[1], 3);
    layer.coords = CoordsFrom::vector;
  } else if (!pick(from, kCoords, &layer.coords)) {
    r.note("unknown tcGen " + quoted(from) + ": the source is kept");
  }
  return Went::on;
}

// The four numbers of a wave, with no cycle in front.
bool wave_numbers(Reader& line, Wave& w) {
  return values(line, {&w.base, &w.amplitude, &w.phase, &w.frequency});
}

// A kind of coordinate move: its word, and how the rest of its line fills the move (null: the
// word is all of it). `notes` is the reader the script's own place is told from.
struct MoveWord {
  std::string_view word;  // lower case
  MoveKind kind;
  bool (*fill)(Reader& line, Reader& notes, CoordMove& m);
};
constexpr MoveWord kMoveWords[] = {
    {"scroll", MoveKind::scroll,
     [](Reader& line, Reader&, CoordMove& m) {
       return values(line, {&m.scroll[0], &m.scroll[1]});
     }},
    {"scale", MoveKind::scale,
     [](Reader& line, Reader&, CoordMove& m) { return values(line, {&m.scale[0], &m.scale[1]}); }},
    {"rotate", MoveKind::rotate,
     [](Reader& line, Reader&, CoordMove& m) { return values(line, {&m.rotate_speed}); }},
    {"turb", MoveKind::turbulence,
     [](Reader& line, Reader&, CoordMove& m) { return wave_numbers(line, m.wave); }},
    {"stretch", MoveKind::stretch,
     [](Reader& line, Reader& notes, CoordMove& m) {
       const std::string_view cycle = line.cur.word(true);
       if (cycle.empty()) return false;
       m.wave.cycle = cycle_of(notes, cycle);
       return wave_numbers(line, m.wave);
     }},
    {"transform", MoveKind::transform,
     [](Reader& line, Reader&, CoordMove& m) {
       return values(line, {&m.matrix[0][0], &m.matrix[0][1], &m.matrix[1][0], &m.matrix[1][1],
                            &m.translate[0], &m.translate[1]});
     }},
    {"entitytranslate", MoveKind::entity_translate, nullptr},
};

// One coordinate move off its own line of words (already joined by single spaces). A kind the
// table lacks, or a line short of one of its numbers, is a move that does nothing.
CoordMove move_of(Reader& r, std::string_view line) {
  Reader on_line{r.text, Cursor(line, 0), r.files, r.out};
  const std::string_view kind = on_line.cur.word(true);
  for (const MoveWord& w : kMoveWords) {
    if (!is_word(kind, w.word)) continue;
    CoordMove m;
    m.kind = w.kind;
    if (w.fill == nullptr || w.fill(on_line, r, m)) return m;
    r.note("tcMod " + std::string(kind) + " is short of a value: it does nothing");
    return {};
  }
  r.note("unknown tcMod " + quoted(kind) + ": it does nothing");
  return {};
}

Went tc_mod(Reader& r, StageDraft& d) {
  std::string line;
  for (std::string_view word = r.cur.word(true); !word.empty(); word = r.cur.word(true))
    line.append(word).push_back(' ');
  std::vector<CoordMove>& moves = d.stage.layers[0].moves;
  if (moves.size() == kMostMoves) return r.refuse("a fifth tcMod on one stage");
  moves.push_back(move_of(r, line));
  return Went::on;
}

Went depth_write(Reader&, StageDraft& d) {
  d.stage.depth_write = true;
  d.depth_write_said = true;
  return Went::on;
}

struct StageWord {
  std::string_view word;  // lower case
  Went (*read)(Reader&, StageDraft&);
};
constexpr StageWord kStageWords[] = {
    {"map", map},
    {"clampmap", clamp_map},
    {"animmap", anim_map},
    {"videomap", video_map},
    {"alphafunc", alpha_func},
    {"depthfunc", depth_func},
    {"detail", detail},
    {"blendfunc", blend_func},
    {"rgbgen", rgb_gen},
    {"alphagen", alpha_gen},
    {"texgen", tc_gen},
    {"tcgen", tc_gen},
    {"tcmod", tc_mod},
    {"depthwrite", depth_write},
};

// What a stage's words leave open, settled once its closing brace is read.
void settle(Stage& s) {
  if (s.colour == ColourFrom::unset) {
    const bool lit = s.src == Factor::unset || s.src == Factor::one || s.src == Factor::src_alpha;
    s.colour = lit ? ColourFrom::identity_lighting : ColourFrom::identity;
  }
  if (s.src == Factor::one && s.dst == Factor::zero) {  // a blend that replaces is no blend
    s.src = s.dst = Factor::unset;
    s.depth_write = true;
  }
  const bool plain = s.colour == ColourFrom::identity || s.colour == ColourFrom::diffuse_light;
  if (s.alpha == AlphaFrom::entity && plain) s.alpha = AlphaFrom::as_colour;
}

Went stage(Reader& r) {
  if (r.out.stages.size() == kMostStages) return r.refuse("a ninth stage");
  StageDraft draft;
  for (;;) {
    const std::string_view word = r.cur.word();
    if (word.empty()) return r.refuse("a stage has no closing '}'");
    if (word.front() == '}') break;
    const StageWord* known = nullptr;
    for (const StageWord& row : kStageWords)
      if (known == nullptr && is_word(word, row.word)) known = &row;
    if (known == nullptr) return r.refuse("unknown stage word " + quoted(word));
    if (known->read(r, draft) == Went::refused) return Went::refused;
  }
  settle(draft.stage);
  r.out.stages.push_back(std::move(draft.stage));
  return Went::on;
}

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
    for (const GeneralWord& row : kGeneralWords)
      if (known == nullptr && is_word(word, row.word, row.prefix)) known = &row;
    if (known == nullptr) {
      r.refuse("unknown word " + quoted(word));
      return;
    }
    if (known->read(r) == Went::refused) return;
  }
  if (r.out.stages.empty() && !r.out.sky && (r.out.contents & kFogContents) == 0)
    r.refuse("no stage, and neither a sky nor fog");
}

// ---- the finish ------------------------------------------------------------------------------

bool same_bits(float a, float b) {
  return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
}
bool same_wave(const Wave& a, const Wave& b) {
  return a.cycle == b.cycle && same_bits(a.base, b.base) && same_bits(a.amplitude, b.amplitude) &&
         same_bits(a.phase, b.phase) && same_bits(a.frequency, b.frequency);
}

FogFade fade_of(Blend b) {
  if (b == kAdd || b == Blend{Factor::zero, Factor::one_minus_src_colour}) return FogFade::colour;
  if (b == kAlphaBlend) return FogFade::alpha;
  if (b == Blend{Factor::one, Factor::one_minus_src_alpha}) return FogFade::colour_and_alpha;
  return FogFade::none;
}

// Stages 0 and 1 into one stage of two layers, when the second only multiplies or adds onto the
// first and nothing else tells them apart. The constants of two `constant` stages are not
// compared, and two alpha waves only under an alpha of `portal`: existing scripts lean on both.
bool join_first_two(Material& m, const MaterialOptions& options) {
  Stage& a = m.stages[0];
  const Stage& b = m.stages[1];
  if (!a.active || !b.active) return false;
  if (a.alpha_test != b.alpha_test || a.depth != b.depth || a.depth_test != b.depth_test)
    return false;
  const Blend first{a.src, a.dst}, second{b.src, b.dst};
  const bool filters = second == kFilter || second == kFilterBySource;
  const bool filtered = first == kFilter || first == kFilterBySource;
  Combine how = Combine::none;
  if (filters && (first == kOpaque || filtered)) how = Combine::modulate;
  if (second == kAdd && (first == kOpaque || first == kAdd)) how = Combine::add;
  if (how == Combine::none || (how == Combine::add && !options.merge_add)) return false;
  if (a.colour != b.colour || a.alpha != b.alpha) return false;
  if (how == Combine::add && a.colour != ColourFrom::identity) return false;
  if (a.colour == ColourFrom::wave && !same_wave(a.colour_wave, b.colour_wave)) return false;
  if (a.alpha == AlphaFrom::portal && !same_wave(a.alpha_wave, b.alpha_wave)) return false;

  Layer under = b.layers[0];
  if (a.layers[0].lightmap) std::swap(under, a.layers[0]);  // the lightmap is the second layer
  a.layers[1] = std::move(under);
  const Blend joined = filtered ? kFilter : first;
  a.src = joined.src;
  a.dst = joined.dst;
  m.combine = how;
  m.stages.erase(m.stages.begin() + 1);
  return true;
}

void finish(Material& m, const MaterialOptions& options) {
  if (options.pace_of) m.pace = options.pace_of(m);
  if (m.sky) m.sort = sort_class::kSky;
  if (m.polygon_offset && m.sort == 0) m.sort = sort_class::kDecal;
  for (Stage& s : m.stages) {
    Layer& layer = s.layers[0];
    if (layer.frames.empty()) {
      s.active = false;
      m.notes.push_back(m.name +
                        ": a stage has no picture: it and the stages after it are not drawn");
      continue;
    }
    if (layer.coords == CoordsFrom::unset)
      layer.coords = layer.lightmap ? CoordsFrom::lightmap : CoordsFrom::texture;
    if (!s.blended() || !m.stages.front().blended()) continue;
    s.fog_fade = fade_of(Blend{s.src, s.dst});
    if (m.sort == 0) m.sort = s.depth_write ? sort_class::kSeeThrough : sort_class::kBlend;
  }
  if (m.sort == 0) m.sort = sort_class::kOpaque;
  int counted = int(m.stages.size());
  if (counted > 1 && options.merge_layers && join_first_two(m, options)) --counted;
  m.passes = counted;
  if (counted == 0) m.sort = sort_class::kFog;
  if (m.sort <= sort_class::kOpaque)
    m.fog_pass = FogPass::equal;
  else if ((m.contents & kFogContents) != 0)
    m.fog_pass = FogPass::not_behind;
}

struct Found {
  size_t name_at, body_at;
  std::string_view name;
};

}  // namespace

int Material::drawn() const {
  int n = 0;
  while (size_t(n) < stages.size() && stages[size_t(n)].active) ++n;
  return n;
}

std::string sky_side(std::string_view base, int side) {
  static constexpr std::string_view kSides[6] = {"rt", "bk", "lf", "ft", "up", "dn"};
  std::string out(base);
  out.append("_").append(kSides[side < 0 || side > 5 ? 0 : side]).append(".tga");
  if (out.size() > kLongestName) out.resize(kLongestName);
  return out;
}

std::string picture_file(std::string_view name,
                         const std::function<bool(std::string_view)>& exists) {
  if (name.size() < 5) return {};
  const std::string_view ending = name.substr(name.size() - 4);
  const bool tga = is_word(ending, ".tga");
  if (!tga && !is_word(ending, ".jpg") && !is_word(ending, ".pcx") && !is_word(ending, ".bmp"))
    return {};
  std::string file(name);
  if (exists(file)) return file;
  if (!tga) return {};
  file.replace(file.size() - 3, 3, "jpg");
  return exists(file) ? file : std::string();
}

std::string material_key(std::string_view name) {
  name = name.substr(0, name.find('.'));
  std::string out(name);
  for (char& c : out) c = lower(c);
  return out;
}

namespace {

// `name`'s material among `sorted` (by name), or null.
const Material* named(const std::vector<Material>& sorted, std::string_view name) {
  const std::string key = material_key(name);
  if (key.empty() || key.size() > kLongestName) return nullptr;
  const auto it =
      std::lower_bound(sorted.begin(), sorted.end(), key,
                       [](const Material& m, const std::string& k) { return m.name < k; });
  return it != sorted.end() && it->name == key ? &*it : nullptr;
}

}  // namespace

const Material* MaterialBook::find(std::string_view name) const { return named(materials_, name); }

const Material* MaterialBook::find_part_read(std::string_view name) const {
  return named(part_read_, name);
}

MaterialBook read_materials(std::span<const ScriptFile> scripts, const MaterialFiles& files,
                            const MaterialOptions& options) {
  MaterialBook book;
  const size_t count = std::min(scripts.size(), kMostScripts);
  if (count < scripts.size())
    book.notes.push_back("more than 4096 scripts: the rest are not read; next: join scripts");
  book.files = int(count);

  ScriptText text;
  std::vector<size_t> starts(count);
  for (size_t i = count; i-- > 0;) starts[i] = text.add(scripts[i].name, scripts[i].text);
  const std::string_view chars = text.chars();

  // Every place a lookup tries, in the order it tries them.
  std::vector<Found> tried;
  for (size_t i = 0; i + 1 < count; ++i) {
    Cursor c(chars, starts[i]);
    const std::string_view name = c.word();
    if (!name.empty()) tried.push_back({c.word_at(), c.at(), name});
  }
  std::vector<size_t> places;
  for (Cursor c(chars, 0);;) {
    const std::string_view name = c.word();
    if (name.empty()) break;
    tried.push_back({c.word_at(), c.at(), name});
    c.skip_block();
  }
  places.reserve(tried.size());
  for (const Found& f : tried) places.push_back(f.name_at);
  std::sort(places.begin(), places.end());
  places.erase(std::unique(places.begin(), places.end()), places.end());
  book.definitions = int(places.size());

  std::vector<std::pair<std::string, size_t>> winners;  // key, index into `tried`
  std::vector<size_t> lost;                             // places no lookup names
  for (size_t i = 0; i < tried.size(); ++i) {
    const std::string_view name = tried[i].name;
    if (name.find('.') != std::string_view::npos || name.size() > kLongestName) {
      lost.push_back(tried[i].name_at);
      continue;
    }
    std::string key = material_key(name);
    const bool held =
        std::any_of(winners.begin(), winners.end(), [&](const auto& w) { return w.first == key; });
    if (!held) winners.emplace_back(std::move(key), i);
  }
  std::sort(lost.begin(), lost.end());
  lost.erase(std::unique(lost.begin(), lost.end()), lost.end());
  book.unreachable = int(lost.size());
  book.shadowed = book.definitions - book.unreachable - int(winners.size());

  std::sort(winners.begin(), winners.end());
  book.materials_.reserve(winners.size());
  for (const auto& [key, at] : winners) {
    const Found& f = tried[at];
    Material m;
    m.name = key;
    m.file = std::string(text.file_at(f.name_at));
    m.line = text.line_at(f.name_at);
    Reader reader{text, Cursor(chars, f.body_at), files, m};
    definition(reader);
    if (m.refused()) {
      if (!m.stages.empty()) {
        Material part = m;
        part.fault.clear();
        part.scripted = true;
        finish(part, options);
        book.part_read_.push_back(std::move(part));
      }
      Material bare;
      bare.name = std::move(m.name);
      bare.file = std::move(m.file);
      bare.line = m.line;
      bare.fault = std::move(m.fault);
      bare.notes = std::move(m.notes);
      m = std::move(bare);
    } else {
      m.scripted = true;
      finish(m, options);
    }
    book.materials_.push_back(std::move(m));
  }
  return book;
}

std::optional<Material> plain_material(std::string_view name, Lit lit, bool mipmaps,
                                       const MaterialFiles& files, const MaterialOptions& options) {
  std::string file(name);
  const size_t folder = file.rfind('/');
  const size_t dot = file.rfind('.');
  const bool has_ending = dot != std::string::npos && (folder == std::string::npos || dot > folder);
  if (!has_ending) file.append(".tga");
  if (files.has_picture && !files.has_picture(file)) return std::nullopt;

  Picture picture;
  picture.name = std::move(file);
  picture.clamp = !mipmaps;
  picture.mipmaps = picture.picmip = mipmaps;

  Material m;
  m.name = material_key(name);
  Stage& base = m.stages.emplace_back();
  base.layers[0].frames.emplace_back();  // a file's picture until set below
  base.layers[0].frames[0] = picture;
  switch (lit) {
    case Lit::by_light_grid:
      base.colour = ColourFrom::diffuse_light;
      break;
    case Lit::by_vertex:
      base.colour = ColourFrom::exact_vertex;
      base.alpha = AlphaFrom::as_colour;
      break;
    case Lit::flat_2d:
      base.colour = ColourFrom::vertex;
      base.alpha = AlphaFrom::vertex;
      base.src = kAlphaBlend.src;
      base.dst = kAlphaBlend.dst;
      base.depth_write = base.depth_test = false;
      break;
    case Lit::white:
    case Lit::by_lightmap: {
      const bool mapped = lit == Lit::by_lightmap;
      Picture& light = base.layers[0].frames[0];
      light = Picture{};
      light.kind = mapped ? PictureKind::lightmap : PictureKind::white;
      base.layers[0].lightmap = mapped;
      base.colour = mapped ? ColourFrom::identity : ColourFrom::identity_lighting;
      Stage over;
      over.layers[0].frames.push_back(picture);
      over.colour = ColourFrom::identity;
      over.src = kFilter.src;
      over.dst = kFilter.dst;
      over.depth_write = false;
      m.stages.push_back(std::move(over));
      break;
    }
  }
  finish(m, options);
  return m;
}

Material default_material() {
  Material m;
  m.name = "<default>";
  Picture stand_in;
  stand_in.kind = PictureKind::stand_in;
  m.stages.emplace_back().layers[0].frames.push_back(std::move(stand_in));
  finish(m, {});
  return m;
}

}  // namespace ge::brush
