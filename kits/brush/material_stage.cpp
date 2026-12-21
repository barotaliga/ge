// The material reader (material.hpp): a stage's words by table (`kStageWords`: its pictures,
// blend, colour and alpha, coordinates and their moves, the tests), and a stage settled.
//
// ge:summary The material reader: a stage's words by table (maps, blend, colours, coordinates)
// ge:keywords material shader script stage-words blendfunc rgbgen alphagen tcgen tcmod animmap
// ge:skill brush
// ge:test tests/brush_material_test.cpp
#include "brush/material.hpp"

#include "brush/material_internal.hpp"

namespace ge::brush {

using namespace detail::material;

namespace detail::material {

Picture picture_of(const Reader& r, std::string_view name, bool clamp) {
  Picture p;
  p.name = std::string(name);
  p.clamp = clamp;
  p.mipmaps = !r.out.no_mipmaps;
  p.picmip = !r.out.no_picmip;
  p.picmip2 = r.out.picmip2;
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

bool wolf(const Reader& r) { return r.rules() != MaterialRules::q3; }

// `map`'s picture, `name` read: the renderer's own names, else a file that must be there.
Went map_named(Reader& r, StageDraft& d, std::string_view name) {
  Picture p = picture_of(r, name, false);
  if (is_word(name, "$whiteimage") || (wolf(r) && is_word(name, "*white"))) {
    p.kind = PictureKind::white;
  } else if (wolf(r) && is_word(name, "$dlight")) {
    p.kind = PictureKind::dynamic_light;
  } else if (is_word(name, "$lightmap")) {
    p.kind = PictureKind::lightmap;
    d.stage.layers[0].lightmap = true;
  } else if (!r.has_picture(name)) {
    return missing_picture(r, name);
  }
  set_picture(d, std::move(p));
  return Went::on;
}

Went map(Reader& r, StageDraft& d) {
  const std::string_view name = r.cur.word(true);
  if (name.empty()) return r.refuse("map names no picture");
  return map_named(r, d, name);
}

// A `map` the frame or the driver chooses: taken as `map` when `chosen`, else its picture is
// read and set aside.
Went map_if(Reader& r, StageDraft& d, bool chosen, std::string_view said) {
  const std::string_view name = r.cur.word(true);
  if (name.empty()) return r.refuse(std::string(said) + " names no picture");
  return chosen ? map_named(r, d, name) : Went::on;
}
bool compressed(const Reader& r) {
  return r.options != nullptr && r.options->compression_offered &&
         r.options->compressed_textures != 0;
}
bool uncompressed(const Reader& r) {
  return r.options == nullptr || !r.options->compression_offered;
}
int colour_bits(const Reader& r) { return r.options != nullptr ? r.options->colour_bits : 32; }
Went map16(Reader& r, StageDraft& d) { return map_if(r, d, colour_bits(r) == 16, "map16"); }
Went map32(Reader& r, StageDraft& d) { return map_if(r, d, colour_bits(r) > 16, "map32"); }
Went map_comp(Reader& r, StageDraft& d) { return map_if(r, d, compressed(r), "mapcomp"); }
Went map_no_comp(Reader& r, StageDraft& d) { return map_if(r, d, uncompressed(r), "mapnocomp"); }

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

Went anim_map_comp(Reader& r, StageDraft& d) {
  if (compressed(r)) return anim_map(r, d);
  r.cur.skip_line();
  return Went::on;
}
Went anim_map_no_comp(Reader& r, StageDraft& d) {
  if (uncompressed(r)) return anim_map(r, d);
  r.cur.skip_line();
  return Went::on;
}

// `fog on` draws the stage fogged on a material with `nofog`; any other word, `off`.
Went fog_switch(Reader& r, StageDraft& d) {
  const std::string_view word = r.cur.word(true);
  if (word.empty()) {
    r.note("fog says neither on nor off");
    return Went::on;
  }
  d.stage.fog_on = is_word(word, "on");
  return Went::on;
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

}  // namespace detail::material

namespace detail::material {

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
  } else if (wolf(r) && is_word(from, "normalzfade")) {
    // `[alpha] [low high]`: what the line gives, the rest at 1, -1 and 1.
    s.alpha = AlphaFrom::normal_z_fade;
    s.fade_alpha = 1, s.fade_low = -1, s.fade_high = 1;
    values(r, {&s.fade_alpha, &s.fade_low, &s.fade_high});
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
  } else if (wolf(r) && is_word(from, "firerisenv")) {
    layer.coords = CoordsFrom::fire_rise_environment;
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
struct MoveWord {         // NOLINT(clang-analyzer-optin.performance.Padding): fields in row order
  std::string_view word;  // lower case
  MoveKind kind;
  bool (*fill)(Reader& line, Reader& notes, CoordMove& m);
  uint8_t rules = takes::kAll;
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
    {"swap", MoveKind::swap, nullptr, takes::kWolf},
};

// One coordinate move off its own line of words (already joined by single spaces). A kind the
// table lacks, or a line short of one of its numbers, is a move that does nothing.
CoordMove move_of(Reader& r, std::string_view line) {
  Reader on_line{r.text, Cursor(line, 0), r.files, r.out, r.options};
  const std::string_view kind = on_line.cur.word(true);
  const uint8_t bit = rules_bit(r.rules());
  for (const MoveWord& w : kMoveWords) {
    if ((w.rules & bit) == 0 || !is_word(kind, w.word)) continue;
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
  uint8_t rules = takes::kAll;
};
constexpr StageWord kStageWords[] = {
    {"map", map},
    {"map16", map16, takes::kWolf},
    {"map32", map32, takes::kWolf},
    {"mapcomp", map_comp, takes::kWolf},
    {"mapnocomp", map_no_comp, takes::kWolf},
    {"animmapcomp", anim_map_comp, takes::kWolf},
    {"animmapnocomp", anim_map_no_comp, takes::kWolf},
    {"fog", fog_switch, takes::kWolf},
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
    const uint8_t bit = rules_bit(r.rules());
    for (const StageWord& row : kStageWords)
      if (known == nullptr && (row.rules & bit) != 0 && is_word(word, row.word)) known = &row;
    if (known == nullptr) return r.refuse("unknown stage word " + quoted(word));
    if (known->read(r, draft) == Went::refused) return Went::refused;
  }
  settle(draft.stage);
  r.out.stages.push_back(std::move(draft.stage));
  return Went::on;
}

}  // namespace detail::material

}  // namespace ge::brush
