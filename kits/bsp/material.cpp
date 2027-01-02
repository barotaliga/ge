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
// tests/bsp_material_test.cpp; the rules that surprise:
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
// ge:skill bsp
#include "bsp/material.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>

#include "bsp/material_internal.hpp"

namespace ge::bsp {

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

void MaterialBook::stand_sky(std::string_view box) {
  for (Material& m : materials_) {
    if (!m.sky && (m.refused() || (m.surface_flags & kSkyFlag) == 0)) continue;
    m.sky = true;
    m.sort = sort_class::kSky;
    m.sky_outer = box;
    m.sky_inner.clear();
    m.cloud_height = 0;
    m.stages.clear();
    m.sun_material.clear();
  }
}

void MaterialBook::fill_in(MaterialBook under) {
  const auto by_name = [](const Material& a, const Material& b) { return a.name < b.name; };
  // The part-read first: a refused definition goes with the book its name is found in.
  const auto take = [&](std::vector<Material>& from, std::vector<Material>& to) {
    std::vector<Material> fresh;
    for (Material& m : from)
      if (named(materials_, m.name) == nullptr) fresh.push_back(std::move(m));
    to.insert(to.end(), std::make_move_iterator(fresh.begin()),
              std::make_move_iterator(fresh.end()));
    std::sort(to.begin(), to.end(), by_name);
    return int(fresh.size());
  };
  take(under.part_read_, part_read_);
  const int had = int(under.materials_.size());
  shadowed += under.shadowed + had - take(under.materials_, materials_);
  files += under.files;
  definitions += under.definitions;
  unreachable += under.unreachable;
  notes.insert(notes.end(), std::make_move_iterator(under.notes.begin()),
               std::make_move_iterator(under.notes.end()));
}

namespace {

// Where each name a lookup can reach is read from, and the counts of definitions.
struct Pick {
  std::string key;
  size_t name_at, body_at;
};
struct Picks {
  std::vector<Pick> winners;  // one a key, in any order
  int definitions = 0, unreachable = 0;
  int found = 0;  // winners of names that a definition carries (the rest: paths only named)
};

bool reachable(std::string_view name) {
  return name.find('.') == std::string_view::npos && name.size() <= kLongestName;
}

// The first definition of every file but the last listed, then every definition of the joined
// text in its order; the first that carries a name wins (MaterialRules::q3).
Picks walked_picks(std::string_view chars, std::span<const size_t> starts) {
  std::vector<Found> tried;
  for (size_t i = 0; i + 1 < starts.size(); ++i) {
    Cursor c(chars, starts[i]);
    const std::string_view name = c.word();
    if (!name.empty()) tried.push_back({c.word_at(), c.at(), name});
  }
  for (Cursor c(chars, 0);;) {
    const std::string_view name = c.word();
    if (name.empty()) break;
    tried.push_back({c.word_at(), c.at(), name});
    c.skip_block();
  }
  std::vector<size_t> places;
  places.reserve(tried.size());
  for (const Found& f : tried) places.push_back(f.name_at);
  std::sort(places.begin(), places.end());
  places.erase(std::unique(places.begin(), places.end()), places.end());

  Picks out;
  out.definitions = int(places.size());
  std::vector<size_t> lost;  // places no lookup names
  for (const Found& f : tried) {
    if (!reachable(f.name)) {
      lost.push_back(f.name_at);
      continue;
    }
    std::string key = material_key(f.name);
    const bool held = std::any_of(out.winners.begin(), out.winners.end(),
                                  [&](const Pick& w) { return w.key == key; });
    if (!held) out.winners.push_back({std::move(key), f.name_at, f.body_at});
  }
  std::sort(lost.begin(), lost.end());
  lost.erase(std::unique(lost.begin(), lost.end()), lost.end());
  out.unreachable = int(lost.size());
  return out;
}

constexpr size_t kBuckets = 4096;

// A word's bucket: its bytes in lower case up to the first '.', '\\' counted as '/', each byte
// (signed) times its index plus 119, summed and cut to 12 bits.
size_t bucket_of(std::string_view word) {
  int64_t sum = 0;
  for (size_t i = 0; i < word.size(); ++i) {
    char c = lower(word[i]);
    if (c == '.') break;
    if (c == '\\') c = '/';
    sum += int64_t(static_cast<signed char>(c)) * int64_t(i + 119);
  }
  return size_t(sum & int64_t(kBuckets - 1));
}

bool same_name(std::string_view word, std::string_view key) {
  if (word.size() != key.size()) return false;
  for (size_t i = 0; i < key.size(); ++i)
    if (lower(word[i]) != key[i]) return false;
  return true;
}

// Every word of the joined text in an index a name is looked up in (MaterialRules::rtcw_single
// and rtcw_multi; material.hpp says how). A definition counts where a word is followed by `{` and
// follows a closing brace, starts a file or holds a '/' or a '\\' (a path: a sky's pictures named
// before a stage are found as one). Every other path in the index is looked up too, since a lookup
// of it finds that word and is refused.
Picks indexed_picks(std::string_view chars, std::span<const size_t> starts) {
  struct Word {
    size_t at, end;
    std::string_view text;
  };
  std::vector<Word> words;
  for (Cursor c(chars, 0);;) {
    const std::string_view w = c.word();
    if (w.empty()) break;
    words.push_back({c.word_at(), c.at(), w});
  }
  const size_t n = words.size();

  // The index: a lone `{` skips the next word, or the braced run that word opens.
  std::vector<std::vector<uint32_t>> buckets(kBuckets);
  for (size_t i = 0; i < n;) {
    if (words[i].text != "{") {
      buckets[bucket_of(words[i].text)].push_back(uint32_t(i));
      ++i;
      continue;
    }
    int depth = 0;
    size_t j = i + 1;
    do {
      if (j >= n) break;
      if (words[j].text == "{")
        ++depth;
      else if (words[j].text == "}")
        --depth;
      ++j;
    } while (depth != 0);
    i = j;
  }

  Picks out;
  std::vector<std::string> keys, paths;
  size_t file = 0;  // the next file start to pass
  for (size_t i = 0; i < n; ++i) {
    bool starts_file = false;
    while (file < starts.size() && starts[file] <= words[i].at) starts_file = true, ++file;
    const std::string_view name = words[i].text;
    const bool usable = reachable(name);
    const bool path = usable && name.find_first_of("/\\") != std::string_view::npos;
    const bool opened = i + 1 < n && words[i + 1].text == "{" && name != "}";
    if (!opened || (!path && !starts_file && (i == 0 || words[i - 1].text != "}"))) {
      if (path) paths.push_back(material_key(name));
      continue;
    }
    ++out.definitions;
    if (!usable) {
      ++out.unreachable;
      continue;
    }
    keys.push_back(material_key(name));
  }
  std::sort(keys.begin(), keys.end());
  keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
  std::sort(paths.begin(), paths.end());
  paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
  std::vector<std::string> named_only;
  std::set_difference(paths.begin(), paths.end(), keys.begin(), keys.end(),
                      std::back_inserter(named_only));
  const size_t defined = keys.size();
  keys.insert(keys.end(), std::make_move_iterator(named_only.begin()),
              std::make_move_iterator(named_only.end()));

  for (size_t k = 0; k < keys.size(); ++k) {
    std::string& key = keys[k];
    const std::vector<uint32_t>& bucket = buckets[bucket_of(key)];
    // First recorded first, then the rest latest first.
    const auto equal = [&](uint32_t w) { return same_name(words[w].text, key); };
    std::optional<uint32_t> won;
    if (!bucket.empty() && equal(bucket.front())) won = bucket.front();
    for (size_t b = bucket.size(); !won && b-- > 1;)
      if (equal(bucket[b])) won = bucket[b];
    if (!won) {
      if (k < defined) ++out.unreachable;
      continue;
    }
    if (k < defined) ++out.found;
    out.winners.push_back({std::move(key), words[*won].at, words[*won].end});
  }
  return out;
}

}  // namespace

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

  Picks picks;
  if (options.rules == MaterialRules::q3) {
    picks = walked_picks(chars, starts);
    picks.found = int(picks.winners.size());
  } else {
    std::vector<size_t> in_text(starts);  // the files' starts in the joined text's order
    std::sort(in_text.begin(), in_text.end());
    picks = indexed_picks(chars, in_text);
  }
  book.definitions = picks.definitions;
  book.unreachable = picks.unreachable;
  book.shadowed = book.definitions - book.unreachable - picks.found;

  std::sort(picks.winners.begin(), picks.winners.end(),
            [](const Pick& a, const Pick& b) { return a.key < b.key; });
  book.materials_.reserve(picks.winners.size());
  for (Pick& pick : picks.winners) {
    Material m;
    m.name = std::move(pick.key);
    m.file = std::string(text.file_at(pick.name_at));
    m.line = text.line_at(pick.name_at);
    Reader reader{text, Cursor(chars, pick.body_at), files, m, &options};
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

}  // namespace ge::bsp
