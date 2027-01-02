// A third-family weapon joined from its parts at the eye (held_parts.hpp).
//
// ge:summary Joins a third-family weapon's weapon, hands and barrel files into one at-eye model
// ge:keywords held_parts md3 mdc weapon-runs tag_weapon tag_barrel hands atlas joined-model
// ge:skill classic morph
// ge:test tests/classic_held_parts_test.cpp
#include "shooters_edge/classic/held_parts.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "morph/skin_file.hpp"
#include "morph/tags.hpp"

namespace ge::classic {

namespace {

namespace mo = ge::morph;

// One part of the weapon: its model and where it stands against the eye on each joined frame.
struct Part {
  content::OpenedModel opened;
  std::vector<mo::TagPose> places;
};

// `stem` with `tail` and the weapon's own ending after it ("models/x/x" + "_hand" + ".md3").
std::string beside(std::string_view stem, std::string_view tail, std::string_view ending) {
  std::string s(stem);
  s.append(tail).append(ending);
  return s;
}

// The most barrels a weapon of the compressed kind has.
constexpr int kMostBarrels = 9;

// A weapon's rest and its first attack off the `weapon.cfg` beside it: one run a line that starts
// with a digit, its first frame, how many, and frames a second; the rest is the first line, the
// attack the third. One frame at rest where the file is missing or says less.
struct WeaponRuns {
  int rest = 0, first = 0, count = 0;
  double fps = 0;
};
WeaponRuns weapon_runs(const content::SearchPath& files, std::string_view stem) {
  WeaponRuns runs;
  const std::string path = std::string(stem.substr(0, stem.rfind('/') + 1)) + "weapon.cfg";
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = content::find_file(files, path, store);
  std::string text(bytes.begin(), bytes.end());
  int line = 0;
  for (size_t at = 0; at < text.size() && line < 3;) {
    const size_t end = std::min(text.find('\n', at), text.size());
    const std::string row = text.substr(at, end - at);
    at = end + 1;
    const size_t word = row.find_first_not_of(" \t\r");
    if (word == std::string::npos || row[word] < '0' || row[word] > '9') continue;
    int first = 0, count = 0;
    double fps = 0;
    std::istringstream in(row);
    if (!(in >> first >> count >> fps)) break;
    if (line == 0) runs.rest = first;
    if (line == 2 && count > 1) runs = {runs.rest, first, std::min(count, 64), fps};
    ++line;
  }
  return runs;
}

// The model `path` when the files hold it and it reads as the third family's.
bool open_part(const content::SearchPath& files, const std::string& path, content::OpenedModel& out,
               std::string& error) {
  error.clear();
  if (!content::open_model(files, path, out, error)) return false;
  if (out.form != content::ModelForm::morph || out.morph.frames.empty()) {
    error = path + " is not a model of the third family";
    return false;
  }
  return true;
}

// The most times a surface's picture repeats each way in its band.
constexpr int kMostRepeats = 8;

// The grey a surface whose picture the files lack is drawn in.
assets::Image grey() {
  assets::Image g;
  g.width = g.height = 1;
  g.rgba = {128, 128, 128, 255};
  return g;
}

// The picture of the light a material's first stage adds; empty when it adds none off a file.
std::string light_picture(const bsp::MaterialBook* book, std::string_view material) {
  const bsp::Material* m = book != nullptr ? book->find(material) : nullptr;
  if (m == nullptr || m->stages.empty() || m->stages[0].layers[0].frames.empty()) return "";
  const auto& first = m->stages[0].layers[0].frames[0];
  return first.kind == bsp::PictureKind::file ? first.name : "";
}

// A body's own picture: the stage that lays the picture of its material's own name, where a sheen
// or a fire is laid under it first; else `first`, the picture surface_picture says.
std::string body_picture(const bsp::MaterialBook* book, const std::string& material,
                         const std::string& first) {
  const bsp::Material* m = book != nullptr ? book->find(material) : nullptr;
  if (m == nullptr || !m->scripted) return first;
  const auto stem = [](std::string_view name) {
    return content::folded(name.substr(0, name.rfind('.')));
  };
  for (const bsp::Stage& st : m->stages) {
    if (!st.active) break;
    const bsp::Layer& l = st.layers[0];
    if (!l.frames.empty() && l.frames[0].kind == bsp::PictureKind::file &&
        stem(l.frames[0].name) == stem(material))
      return l.frames[0].name;
  }
  return first;
}

// Whether a material lets what is behind it show through its picture's holes: its first stage
// tests or blends them. Under any other the picture's fourth channel is a mask for a sheen.
bool has_holes(const bsp::MaterialBook* book, std::string_view material) {
  const bsp::Material* m = book != nullptr ? book->find(material) : nullptr;
  if (m == nullptr || !m->scripted || m->stages.empty()) return false;
  const bsp::Stage& st = m->stages[0];
  return st.alpha_test != bsp::AlphaTest::none || st.src == bsp::Factor::src_alpha;
}

// The brightest channel under which a light's picture shows nothing.
constexpr uint8_t kDark = 24;

// What a light's picture leaves dark, cut away: it added nothing there.
void cut_dark(assets::Image& img) {
  for (size_t i = 0; i + 3 < img.rgba.size(); i += 4)
    img.rgba[i + 3] = std::max({img.rgba[i], img.rgba[i + 1], img.rgba[i + 2]}) < kDark ? 0 : 255;
}

}  // namespace

bool joins_parts(std::string_view name) {
  const std::string f = content::folded(name);
  return f.size() > 4 && (f.ends_with(".md3") || f.ends_with(".mdc"));
}

bsp::MaterialOptions joined_material_options(std::string_view name) {
  bsp::MaterialOptions out;
  if (content::folded(name).ends_with(".mdc")) out.rules = bsp::MaterialRules::rtcw_single;
  return out;
}

std::string surface_picture(const bsp::MaterialBook* book, const std::string& material) {
  const bsp::Material* m = book != nullptr ? book->find(material) : nullptr;
  if (m == nullptr || !m->scripted) return material;
  // A material that only adds light over what is behind it (a glow, a sheen) hides nothing.
  if (!m->stages.empty() && m->stages[0].src == bsp::Factor::one &&
      m->stages[0].dst == bsp::Factor::one)
    return "";
  for (const bsp::Stage& st : m->stages) {
    if (!st.active) break;
    const bsp::Layer& l = st.layers[0];
    if (!l.frames.empty() && l.frames[0].kind == bsp::PictureKind::file) return l.frames[0].name;
  }
  return material;
}

bool held_parts(const content::SearchPath& files, std::string_view name, content::OpenedModel& out,
                std::string& error, const bsp::MaterialBook* book, double* fire_fps) {
  out = {};
  error.clear();
  if (fire_fps != nullptr) *fire_fps = 0;
  if (!joins_parts(name)) {
    error = std::string(name) + " is not a model of the third family";
    return false;
  }
  const std::string_view stem = name.substr(0, name.size() - 4);
  const std::string_view ending = name.substr(name.size() - 4);
  const bool compressed = content::folded(ending) == ".mdc";
  std::vector<Part> parts(1);
  if (!open_part(files, std::string(name), parts[0].opened, error)) return false;
  // The hands at the eye; the weapon on their tag.
  content::OpenedModel hands;
  if (!open_part(files, beside(stem, "_hand", ending), hands, error)) {
    if (error.empty()) error = "the files lack its hands, " + beside(stem, "_hand", ending);
    return false;
  }
  // The hands' frames the weapon is joined on: its rest, then its shot.
  const WeaponRuns runs = compressed ? weapon_runs(files, stem) : WeaponRuns{};
  std::vector<int> at_frames{runs.rest};
  std::vector<std::string> names{"joined"};
  for (int k = 0; k < runs.count; ++k) {
    at_frames.push_back(runs.first + k);
    names.push_back("fire" + std::to_string(k + 1));
  }
  if (fire_fps != nullptr && runs.count > 0) *fire_fps = runs.fps;
  // Where the hands' tag `tag` stands on each of those frames; none when they carry no such tag.
  const auto on_hands = [&](std::string_view tag) {
    std::vector<mo::TagPose> places;
    for (const int f : at_frames) {
      mo::TagPose at;
      if (!mo::tag_between(hands.morph, tag, f, f, 1, &at)) return std::vector<mo::TagPose>{};
      places.push_back(mo::hung_on(mo::TagPose{}, at));
    }
    return places;
  };
  parts[0].places = on_hands("tag_weapon");
  if (parts[0].places.empty()) {
    error = beside(stem, "_hand", ending) + " carries no tag_weapon";
    return false;
  }
  if (compressed) {
    // Moving pieces and the hands themselves, each a file of its own on a tag of the hands'.
    for (int k = 1; k <= kMostBarrels; ++k) {
      const std::string number = k == 1 ? "" : std::to_string(k);
      Part barrel;
      std::string why;
      barrel.places = on_hands("tag_barrel" + number);
      if (barrel.places.empty()) continue;
      if (open_part(files, beside(stem, "_barrel" + number, ending), barrel.opened, why))
        parts.push_back(std::move(barrel));
    }
  } else if (mo::TagPose at_barrel;
             mo::tag_between(parts[0].opened.morph, "tag_barrel", 0, 0, 1, &at_barrel)) {
    // A barrel of its own (the machinegun's, the gauntlet's) on the weapon's tag.
    Part barrel;
    std::string why;
    if (open_part(files, beside(stem, "_barrel", ending), barrel.opened, why)) {
      barrel.places = {mo::hung_on(parts[0].places[0], at_barrel)};
      parts.push_back(std::move(barrel));
    }
  }
  std::vector<JoinedPart> joined;
  joined.reserve(parts.size());
  for (const Part& part : parts) joined.push_back({&part.opened.morph, nullptr, {0}, part.places});
  if (!join_parts(files, joined, names, out, error, book)) {
    if (error.empty()) error = std::string(name) + " has no surfaces";
    return false;
  }
  return true;
}

bool join_parts(const content::SearchPath& files, std::span<const JoinedPart> parts,
                std::span<const std::string> names, content::OpenedModel& out, std::string& error,
                const bsp::MaterialBook* book) {
  out = {};
  error.clear();
  // Each surface's picture, and the bands they are laid in: a surface whose coordinates run past
  // its picture's edge (a pattern repeated along it) gets the picture as many times over as they
  // run, so its band holds every repeat.
  struct Band {
    assets::Image picture;
    int top = 0;
    bool drawn = true;
    float from[2] = {0, 0};  // the whole repeats its coordinates start in
    int over[2] = {1, 1};    // the repeats across and down
    int one[2] = {1, 1};     // one repeat's size, px
    std::string file;        // the picture's name: surfaces of one picture share its band
  };
  std::vector<std::vector<Band>> bands(parts.size());
  const auto laid = [&](const Band& b) -> const Band* {
    for (const std::vector<Band>& part : bands)
      for (const Band& o : part)
        if (o.drawn && !o.picture.rgba.empty() && !b.file.empty() && o.file == b.file &&
            std::equal(o.from, o.from + 2, b.from) && std::equal(o.over, o.over + 2, b.over))
          return &o;
    return nullptr;
  };
  int width = 1, height = 0;
  for (size_t p = 0; p < parts.size(); ++p) {
    const mo::Model& m = *parts[p].model;
    const auto worn = [&](const mo::Surface& s) {
      return std::string(parts[p].skin != nullptr ? mo::surface_material(s, parts[p].skin, 0)
                         : s.materials.empty()    ? std::string_view()
                                                  : std::string_view(s.materials[0]));
    };
    const bool all_light =
        parts[p].body && std::ranges::none_of(m.surfaces, [&](const mo::Surface& s) {
          const std::string material = worn(s);
          return material.empty() || !surface_picture(book, material).empty();
        });
    for (const mo::Surface& s : m.surfaces) {
      Band b;
      std::optional<assets::Image> img;
      const std::string material = worn(s);
      if (!material.empty()) {
        std::string pic =
            all_light ? light_picture(book, material) : surface_picture(book, material);
        if (parts[p].body && !all_light && !pic.empty()) pic = body_picture(book, material, pic);
        b.drawn = !pic.empty();
        b.file = pic;
      }
      if (!b.drawn) {
        bands[p].push_back(std::move(b));
        continue;
      }
      for (int k = 0; k < 2; ++k) {
        float lo = 0, hi = 1;
        for (uint32_t v = s.first_vertex; v < s.first_vertex + s.vertex_count; ++v) {
          lo = std::min(lo, m.st[size_t(v) * 2 + size_t(k)]);
          hi = std::max(hi, m.st[size_t(v) * 2 + size_t(k)]);
        }
        b.from[k] = std::floor(lo);
        b.over[k] = std::clamp(int(std::ceil(hi) - b.from[k]), 1, kMostRepeats);
      }
      if (const Band* same = laid(b); same != nullptr) {
        b.top = same->top;
        std::copy_n(same->one, 2, b.one);
        bands[p].push_back(std::move(b));  // its picture is the other's
        continue;
      }
      if (!b.file.empty()) img = content::open_picture(files, b.file);
      if (all_light && img) cut_dark(*img);
      if (parts[p].body && !all_light && img && !has_holes(book, material))
        for (size_t i = 3; i < img->rgba.size(); i += 4) img->rgba[i] = 255;
      const assets::Image one = img && img->width > 0 && img->height > 0 ? std::move(*img) : grey();
      b.one[0] = one.width;
      b.one[1] = one.height;
      b.picture.width = one.width * b.over[0];
      b.picture.height = one.height * b.over[1];
      b.picture.rgba.resize(size_t(b.picture.width) * size_t(b.picture.height) * 4);
      for (int y = 0; y < b.picture.height; ++y)
        for (int x = 0; x < b.picture.width; ++x)
          std::copy_n(
              one.rgba.begin() + (ptrdiff_t(y % one.height) * one.width + x % one.width) * 4, 4,
              b.picture.rgba.begin() + (ptrdiff_t(y) * b.picture.width + x) * 4);
      b.top = height;
      height += b.picture.height;
      width = std::max(width, b.picture.width);
      bands[p].push_back(std::move(b));
    }
  }
  if (height == 0 || names.empty()) return false;
  mo::Model& joined = out.morph;
  joined.frames.resize(names.size());
  for (size_t f = 0; f < names.size(); ++f) {
    joined.frames[f].name = names[f];
    joined.frames[f].group = int(f);  // each frame asked for by its number, not one long loop
    joined.frames[f].min = {1e30f, 1e30f, 1e30f};
    joined.frames[f].max = {-1e30f, -1e30f, -1e30f};
  }
  joined.skin_width = width;
  joined.skin_height = height;
  assets::Image atlas;
  atlas.width = width;
  atlas.height = height;
  atlas.rgba.assign(size_t(width) * size_t(height) * 4, 0);
  for (size_t p = 0; p < parts.size(); ++p) {
    const mo::Model& m = *parts[p].model;
    for (size_t si = 0; si < m.surfaces.size(); ++si) {
      const mo::Surface& s = m.surfaces[si];
      const Band& b = bands[p][si];
      if (!b.drawn) continue;
      const uint32_t base = joined.vertex_count();
      // Every joined frame: the part's own frame there, moved to where the part then stands.
      for (size_t f = 0; f < names.size(); ++f) {
        const size_t at_f = std::min(f, parts[p].frames.size() - 1);
        const int own = std::clamp(parts[p].frames[at_f], 0, int(m.frames.size()) - 1);
        const mo::Frame& from = m.frames[size_t(own)];
        const mo::TagPose& at = parts[p].places[std::min(f, parts[p].places.size() - 1)];
        mo::Frame& frame = joined.frames[f];
        for (uint32_t v = s.first_vertex; v < s.first_vertex + s.vertex_count; ++v) {
          const float* q = &from.positions[size_t(v) * 3];
          for (size_t k = 0; k < 3; ++k) {
            const float x =
                at.origin[k] + at.axis[0][k] * q[0] + at.axis[1][k] * q[1] + at.axis[2][k] * q[2];
            frame.positions.push_back(x);
            frame.min[k] = std::min(frame.min[k], x);
            frame.max[k] = std::max(frame.max[k], x);
          }
        }
      }
      for (uint32_t v = s.first_vertex; v < s.first_vertex + s.vertex_count; ++v) {
        joined.source_vertex.push_back(int(joined.source_vertex.size()));  // smoothed apart
        // Into the surface's band, past its first repeat's corner; held to the band.
        const float u = std::clamp(m.st[size_t(v) * 2] - b.from[0], 0.0f, float(b.over[0]));
        const float w = std::clamp(m.st[size_t(v) * 2 + 1] - b.from[1], 0.0f, float(b.over[1]));
        joined.st.push_back(u * float(b.one[0]) / float(width));
        joined.st.push_back((float(b.top) + w * float(b.one[1])) / float(height));
      }
      for (uint32_t i = s.first_index; i < s.first_index + s.index_count; ++i)
        joined.indices.push_back(base + (m.indices[i] - s.first_vertex));
      for (int y = 0; y < b.picture.height; ++y)
        std::copy_n(b.picture.rgba.begin() + ptrdiff_t(y) * b.picture.width * 4,
                    size_t(b.picture.width) * 4,
                    atlas.rgba.begin() + (ptrdiff_t(b.top + y) * width) * 4);
    }
  }
  out.form = content::ModelForm::morph;
  out.skins.push_back(std::move(atlas));
  return true;
}

}  // namespace ge::classic
