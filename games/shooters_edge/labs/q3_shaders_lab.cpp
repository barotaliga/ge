// LAB `q3-shaders`: every material script of a Quake III Arena game folder read into one book
// (content/materials.hpp), and the book walked: the scripts in the order the game lists them with
// what each one defines, how many definitions another hides, which materials were refused and
// why, how many stages the materials have, how they sort, what their stages do (blends, colour
// and alpha sources, moving coordinates, deforms), and, for every map of the folder, how each
// material name its surfaces carry is answered: by a script, by a plain picture of that name, or
// by nothing (drawn as the default material).
//
// `--basedir` is an install (the folder that holds `baseq3`); with none, a small set built in
// memory: two zips whose scripts name one material twice, a lightmapped wall, a sky, a fog, a
// material with a missing picture, and a version 46 map. `--name=<material>` adds that material
// as text, the lines `brush material` prints. Read a set nobody may publish locally: the report
// stays in previews/, never in the tree.
//
// ge:summary Lab: a Quake III Arena folder's material scripts read into a book and counted
// ge:keywords lab q3 q3-shaders materials shader-scripts material-book refused stages sort blend
// ge:keywords shadowed listing-order map-surfaces plain-picture default-material open_materials
// ge:skill classic brush labs
// ge:test tests/classic_content_materials_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "brush/material.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace br = ge::brush;
namespace lab = ge::lab;
using lab::Picture;
using lab::Rgba;

std::vector<uint8_t> bytes_of(std::string_view s) { return {s.begin(), s.end()}; }

const char* const kBase = R"(// the set's first script
textures/fixture/wall
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/fixture/wall.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
textures/fixture/glow
{
	surfaceparm nomarks
	{
		map textures/fixture/wall.tga
		rgbGen identity
	}
	{
		map textures/fixture/glow.tga
		blendfunc add
		rgbGen wave sin 0.5 0.5 0 1
		tcMod scroll 0 1
	}
}
textures/fixture/sky
{
	surfaceparm sky
	surfaceparm noimpact
	skyparms env/lab 512 -
}
textures/fixture/mist
{
	surfaceparm fog
	surfaceparm nonsolid
	fogparms ( 0.4 0.4 0.5 ) 600
}
textures/fixture/torn
{
	{
		map textures/fixture/nowhere.tga
	}
}
textures/fixture/flag
{
	cull none
	deformVertexes wave 64 sin 0 4 0 1
	{
		map textures/fixture/glow.tga
		alphaFunc GE128
		rgbGen vertex
	}
}
)";

const char* const kOver = R"(textures/fixture/glow
{
	{
		map textures/fixture/glow.tga
		blendfunc add
	}
}
)";

// The set built in memory: `pak1` over `pak0`, both naming textures/fixture/glow, and a map.
bool mount_own_set(cc::SearchPath& files, std::string& error) {
  br::Fixture fixture = br::sample_fixture();
  for (size_t i = 0; i < fixture.rooms.size(); ++i) {
    // The writer puts every name under textures/fixture/.
    fixture.rooms[i].floor = i % 2 == 0 ? "plain" : "nothing";
    fixture.rooms[i].wall = i % 2 == 0 ? "wall" : "torn";
    fixture.rooms[i].ceiling = "glow";
  }
  std::vector<uint8_t> map;
  if (!br::write_bsp(fixture, br::Family::v46, &map, &error)) return false;
  return cc::add_archive(files, "pak0.pk3",
                         ge::vfs::write_stored_zip({{"scripts/base.shader", bytes_of(kBase)},
                                                    {"maps/room.bsp", map},
                                                    {"textures/fixture/wall.jpg", bytes_of("w")},
                                                    {"textures/fixture/glow.tga", bytes_of("g")},
                                                    {"textures/fixture/plain.tga", bytes_of("p")}}),
                         error) &&
         cc::add_archive(files, "pak1.pk3",
                         ge::vfs::write_stored_zip({{"scripts/over.shader", bytes_of(kOver)}}),
                         error);
}

// Labelled bars, the longest filling the width: one row a (label, count).
Picture bars(const std::string& title, const std::vector<std::pair<std::string, int>>& rows) {
  constexpr int kLabelW = 300, kBarW = 520, kRowH = 24, kTop = 44;
  Picture p = lab::create_picture(kLabelW + kBarW + 130, kTop + int(rows.size()) * kRowH + 14,
                                  Rgba{24, 26, 30});
  lab::draw_text(p, 14, 12, title, Rgba{236, 236, 236}, 2);
  int most = 1;
  for (const auto& [label, n] : rows) most = std::max(most, n);
  for (size_t i = 0; i < rows.size(); ++i) {
    const int y = kTop + int(i) * kRowH;
    lab::draw_text(p, 14, y + 4, rows[i].first, Rgba{206, 210, 216}, 2);
    lab::fill_rect(p, kLabelW, y, kBarW, kRowH - 6, Rgba{44, 48, 56});
    lab::fill_rect(p, kLabelW, y, double(kBarW) * rows[i].second / most, kRowH - 6,
                   Rgba{96, 170, 230});
    lab::draw_text(p, kLabelW + kBarW + 12, y + 4, std::to_string(rows[i].second),
                   Rgba{236, 236, 236}, 2);
  }
  return p;
}

std::string upper(std::string s) {
  for (char& c : s) c = c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
  return s;
}

const char* sort_name(float sort) {
  namespace sc = br::sort_class;
  const std::pair<float, const char*> names[] = {{sc::kPortal, "portal"},
                                                 {sc::kSky, "sky"},
                                                 {sc::kOpaque, "opaque"},
                                                 {sc::kDecal, "decal"},
                                                 {sc::kSeeThrough, "see-through"},
                                                 {sc::kBanner, "banner"},
                                                 {sc::kFog, "fog"},
                                                 {sc::kUnderwater, "underwater"},
                                                 {sc::kBlend, "blend"},
                                                 {sc::kAdditive, "additive"},
                                                 {sc::kNearest, "nearest"}};
  for (const auto& [value, name] : names)
    if (sort == value) return name;
  return "a number of its own";
}

// What a count table and its bars are filled from, in first-seen order of a fixed list.
struct Tally {
  std::vector<std::pair<std::string, int>> rows;
  void add(const std::string& what, int n = 1) {
    for (auto& [name, count] : rows)
      if (name == what) {
        count += n;
        return;
      }
    rows.emplace_back(what, n);
  }
  lab::LabTable table(const std::string& title, const std::string& column) const {
    lab::LabTable t{title, {column, "materials"}, {}};
    for (const auto& [name, count] : rows) t.rows.push_back({name, std::to_string(count)});
    return t;
  }
  std::vector<std::pair<std::string, int>> upper_rows() const {
    std::vector<std::pair<std::string, int>> out;
    out.reserve(rows.size());
    for (const auto& [name, count] : rows) out.emplace_back(upper(name), count);
    return out;
  }
};

void run(lab::Lab& l) {
  const std::string basedir = l.arg("basedir");
  const cc::Profile* content = cc::find_profile("q3");
  cc::SearchPath files;
  std::string error;
  if (content == nullptr ||
      (basedir.empty()
           ? !mount_own_set(files, error)
           : !cc::open_game_dir(basedir, std::string(content->base_dir), files, error, *content))) {
    l.fail("q3-shaders: the files did not mount: " + error,
           "next: point --basedir at the folder that holds baseq3");
    return;
  }

  br::MaterialOptions options;
  options.merge_layers = l.arg("join") != "0";
  options.merge_add = l.arg("add") != "0";
  const cc::MaterialSet set = cc::open_materials(files, options);
  const br::MaterialBook& book = set.book;

  // The scripts, as listed, with what each one's definitions came to.
  std::map<std::string, std::array<int, 2>> per_file;  // kept, refused
  int refused = 0;
  for (const br::Material& m : book.materials()) {
    ++per_file[m.file][m.refused() ? 1 : 0];
    refused += m.refused();
  }
  lab::LabTable scripts{"Scripts, in the order the game lists them",
                        {"script", "materials it defines", "of them refused"},
                        {}};
  for (const std::string& s : set.scripts) {
    const std::array<int, 2> n = per_file[s];
    scripts.rows.push_back({s, std::to_string(n[0] + n[1]), std::to_string(n[1])});
  }
  l.table(scripts);

  lab::LabTable why{"Refused: drawn as the default material", {"material", "why"}, {}};
  lab::LabTable noted{"Noted while reading (the material is kept)", {"note"}, {}};
  const size_t most_rows = size_t(std::max(0.0, l.arg_num("rows")));
  for (const br::Material& m : book.materials())
    if (m.refused() && why.rows.size() < most_rows) why.rows.push_back({m.name, m.fault});
  for (const std::string& n : book.notes)
    if (noted.rows.size() < most_rows) noted.rows.push_back({n});
  l.table(why);
  l.table(noted);

  // What the kept materials are.
  Tally stages, sorts, blends, colours, uses;
  for (int i = 0; i <= 8; ++i) stages.add(std::to_string(i) + (i == 1 ? " stage" : " stages"), 0);
  for (const char* s : {"portal", "sky", "opaque", "decal", "see-through", "banner", "fog",
                        "underwater", "blend", "additive", "nearest", "a number of its own"})
    sorts.add(s, 0);
  for (const char* u :
       {"two layers in one pass (modulate)", "two layers in one pass (add)", "a lightmap layer",
        "an animated layer", "a video", "moving coordinates", "environment coordinates",
        "an alpha test", "a wave on colour or alpha", "a deform", "a sky", "fog", "no culling",
        "polygon offset", "a stage with no picture"})
    uses.add(u, 0);
  int most_stages = 0, kept = 0;
  for (const br::Material& m : book.materials()) {
    if (m.refused()) continue;
    ++kept;
    most_stages = std::max(most_stages, int(m.stages.size()));
    stages.add(std::to_string(m.stages.size()) + (m.stages.size() == 1 ? " stage" : " stages"));
    sorts.add(sort_name(m.sort));
    bool lightmap = false, animated = false, video = false, moves = false, env = false;
    bool tested = false, waved = false, hollow = false;
    for (size_t i = 0; i < m.stages.size(); ++i) {
      const br::Stage& s = m.stages[i];
      hollow |= !s.active;
      tested |= s.alpha_test != br::AlphaTest::none;
      waved |= s.colour == br::ColourFrom::wave || s.alpha == br::AlphaFrom::wave;
      for (const br::Layer& layer : s.layers) {
        lightmap |= layer.lightmap;
        animated |= layer.animated > 1;
        moves |= !layer.moves.empty();
        env |= layer.coords == br::CoordsFrom::environment;
        for (const br::Picture& p : layer.frames) video |= p.kind == br::PictureKind::video;
      }
      if (i == 0) blends.add(s.blended() ? "blended over what is there" : "opaque");
    }
    if (m.stages.empty()) blends.add("no stage");
    uses.add("two layers in one pass (modulate)", m.combine == br::Combine::modulate);
    uses.add("two layers in one pass (add)", m.combine == br::Combine::add);
    uses.add("a lightmap layer", lightmap);
    uses.add("an animated layer", animated);
    uses.add("a video", video);
    uses.add("moving coordinates", moves);
    uses.add("environment coordinates", env);
    uses.add("an alpha test", tested);
    uses.add("a wave on colour or alpha", waved);
    uses.add("a deform", !m.deforms.empty());
    uses.add("a sky", m.sky);
    uses.add("fog", m.fog_depth != 0);
    uses.add("no culling", m.cull == br::Cull::none);
    uses.add("polygon offset", m.polygon_offset);
    uses.add("a stage with no picture", hollow);
  }
  l.table(stages.table("Stages a material (after two layers are joined into one pass)", "stages"));
  l.table(sorts.table("Where the materials sort", "sort class"));
  l.table(blends.table("The first stage", "first stage"));
  l.table(uses.table("What the materials use", "feature"));

  // Every map's surface names against the book.
  const br::MaterialFiles has = cc::material_files(files);
  lab::LabTable maps{"Each map's material names",
                     {"map", "names", "scripted", "plain picture", "refused script", "nothing"},
                     {}};
  int names = 0, by_script = 0, by_picture = 0, by_refused = 0, by_nothing = 0, unread = 0;
  for (const std::string& map : cc::map_names(files, *content)) {
    std::vector<uint8_t> store;
    br::Map m;
    std::string said;
    if (!br::read_bsp(cc::find_file(files, cc::asset_path(content->maps, map), store), &m, &said)) {
      ++unread;
      continue;
    }
    std::array<int, 4> n{};
    for (const br::Texture& t : m.textures) {
      const br::Material* found = book.find(t.name);
      if (found != nullptr) {
        ++n[found->refused() ? 2 : 0];
      } else {
        ++n[br::plain_material(t.name, br::Lit::by_lightmap, true, has, options) ? 1 : 3];
      }
    }
    maps.rows.push_back({map, std::to_string(m.textures.size()), std::to_string(n[0]),
                         std::to_string(n[1]), std::to_string(n[2]), std::to_string(n[3])});
    names += int(m.textures.size());
    by_script += n[0];
    by_picture += n[1];
    by_refused += n[2];
    by_nothing += n[3];
  }
  l.table(maps);

  if (const std::string name = l.arg("name"); !name.empty()) {
    const br::Material* m = book.find(name);
    const std::string text =
        m != nullptr ? br::material_text(*m)
                     : "no script defines " + name + " (a surface of that name is drawn from " +
                           "the picture of that name, if the files hold one)\n";
    l.attach("material.txt", bytes_of(text));
    l.note("the material " + name + " as text: material.txt beside this report");
  }

  l.metric("scripts", double(set.scripts.size()), "count");
  l.metric("definitions", book.definitions, "count");
  l.metric("materials", double(book.materials().size()), "count");
  l.metric("materials-kept", kept, "count");
  l.metric("materials-refused", refused, "count");
  l.metric("definitions-hidden-by-an-earlier-one", book.shadowed, "count");
  l.metric("definitions-no-name-reaches", book.unreachable, "count");
  l.metric("notes", double(book.notes.size()), "count");
  l.metric("most-stages", most_stages, "count");
  l.metric("map-names", names, "count");
  l.metric("map-names-scripted", by_script, "count");
  l.metric("map-names-plain-picture", by_picture, "count");
  l.metric("map-names-refused-script", by_refused, "count");
  l.metric("map-names-nothing", by_nothing, "count");
  l.metric("maps-not-read", unread, "count");

  const std::string from = basedir.empty() ? "the lab's own set" : basedir;
  const std::vector<std::pair<std::string, std::string>> inputs = {
      {"basedir", from}, {"join", l.arg("join")}, {"add", l.arg("add")}};
  l.shot({"book", "THE MATERIAL BOOK",
          "Every definition the folder's scripts hold, by what became of it: kept as a material, "
          "refused (drawn as the default material), hidden by an earlier definition of the same "
          "name, or under a name no lookup can reach.",
          "kept far above the rest; every refused one a script the game itself refuses", inputs},
         bars("WHAT BECAME OF " + std::to_string(book.definitions) + " DEFINITIONS IN " +
                  std::to_string(set.scripts.size()) + " SCRIPTS",
              {{"KEPT", kept},
               {"REFUSED", refused},
               {"HIDDEN BY AN EARLIER ONE", book.shadowed},
               {"NO NAME REACHES IT", book.unreachable}}));
  l.shot({"stages", "STAGES A MATERIAL",
          "How many stages the kept materials have once a lightmapped wall's two layers are "
          "joined into one pass.",
          "most materials at one or two stages, none over eight", inputs},
         bars("STAGES A MATERIAL", stages.upper_rows()));
  l.shot({"sorts", "WHERE THE MATERIALS SORT",
          "The sort class of each kept material: opaque walls first, then what is drawn over "
          "them.",
          "opaque the largest class, additive and blend next", inputs},
         bars("SORT CLASS", sorts.upper_rows()));
  l.shot({"uses", "WHAT THE MATERIALS USE",
          "How many kept materials use each thing a renderer must draw.",
          "every row the renderer does not draw yet is a count of materials that will look wrong",
          inputs},
         bars("FEATURE", uses.upper_rows()));
  if (names > 0) {
    l.shot({"maps", "THE MAPS' MATERIAL NAMES",
            "Every material name the folder's maps put on their surfaces, by what answers it.",
            "scripted and plain picture together nearly all; nothing only for names the maps "
            "never draw",
            inputs},
           bars("WHAT ANSWERS " + std::to_string(names) + " MATERIAL NAMES OF THE MAPS",
                {{"A SCRIPT", by_script},
                 {"A PLAIN PICTURE", by_picture},
                 {"A REFUSED SCRIPT", by_refused},
                 {"NOTHING (THE DEFAULT)", by_nothing}}));
  }
}

const lab::LabSpec kSpec{
    "q3-shaders",
    lab::LabKind::scenario,
    "plugin:classic",
    "genres/brush/material (the script reader) through "
    "games/shooters_edge/classic/content/materials",
    "classic",
    "Read as the game reads them, what do a Quake III Arena folder's material scripts come to: "
    "how many materials, which refused and why, what their stages ask of a renderer, and what "
    "answers each material name the maps use?",
    {
        {"basedir", "", "the install: the folder holding baseq3 (none: a set built in memory)"},
        {"name", "", "a material to print as text"},
        {"join", "1", "0: a material's first two stages are never joined into one pass"},
        {"add", "1", "0: two stages that add are not joined"},
        {"rows", "40", "how many refused materials and notes the tables list"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
