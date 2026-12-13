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
//
//
// ge:summary The material reader: a definition's general and stage words by table, the finish
// ge:keywords material shader script read_materials material_book plain_material finish stage
// ge:keywords general-words stage-words merge-layers collapse fog-fade sort surfaceparm
// ge:skill brush
#include "brush/material.hpp"

#include "brush/material_internal.hpp"

namespace ge::brush {

using namespace detail::material;

namespace detail::material {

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

// The stage that best stands for the whole material when it is drawn as one: a lightmap least,
// then one whose coordinates are made or moved, then one coloured other than plain white.
int vertex_pick_rank(const Stage& s) {
  const Layer& layer = s.layers[0];
  int rank = 0;
  if (layer.lightmap) rank -= 100;
  if (layer.coords != CoordsFrom::texture) rank -= 5;
  if (!layer.moves.empty()) rank -= 5;
  if (s.colour != ColourFrom::identity && s.colour != ColourFrom::identity_lighting) rank -= 3;
  return rank;
}

bool saw_pair(const Stage& a, const Stage& b, Cycle first, Cycle second) {
  return a.colour == ColourFrom::wave && a.colour_wave.cycle == first &&
         b.colour == ColourFrom::wave && b.colour_wave.cycle == second;
}

void vertex_collapse(Material& m) {
  if (m.stages.size() < 2) return;
  Stage& first = m.stages[0];
  if (m.sort == sort_class::kOpaque) {
    // An opaque material: its best picture alone, written over what is there, by the vertices.
    size_t best = 0;
    int best_rank = -999999;
    for (size_t i = 0; i < m.stages.size() && m.stages[i].active; ++i) {
      const int rank = vertex_pick_rank(m.stages[i]);
      if (rank > best_rank) best_rank = rank, best = i;
    }
    first.layers[0] = m.stages[best].layers[0];
    first.src = first.dst = Factor::unset;
    first.depth_write = true;
    first.colour = ColourFrom::exact_vertex;
    first.alpha = AlphaFrom::as_colour;
  } else {
    // A see-through one keeps its first picture that is not the lightmap; a cross-fade's two
    // colours are drawn as plain light.
    const Stage second = m.stages[1];
    if (first.layers[0].lightmap) first = second;
    const Stage& next = second;  // the second as it was written
    if (first.colour == ColourFrom::one_minus_entity ||
        next.colour == ColourFrom::one_minus_entity ||
        saw_pair(first, next, Cycle::saw, Cycle::inverse_saw) ||
        saw_pair(first, next, Cycle::inverse_saw, Cycle::saw))
      first.colour = ColourFrom::identity_lighting;
  }
  m.stages.resize(1);
  m.vertex_lit = true;
}

void finish(Material& m, const MaterialOptions& options) {
  if (options.pace_of) m.pace = options.pace_of(m);
  if (!options.detail_stages) std::erase_if(m.stages, [](const Stage& s) { return s.detail; });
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
  if (options.vertex_light) vertex_collapse(m);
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

}  // namespace detail::material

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
