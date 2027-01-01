// games/shooters_edge/client/demos/demo_content.hpp: the files a demo draws from: its map, the
// models and sounds its lists name (the map's inline models left out), the basics every picture
// needs, lower case and sorted; the same names from the recording and from its replay file; a file
// that is not a demo refused; Quake II's: its maps, models' folders and pictures, and a map's
// textures.
//
// ge:summary Test: a demo's content names: map, precached models and sounds, basics, refusals
// ge:keywords test demo content files precache models sounds content-pack demo_files
// ge:skill shooter net testing
#include "shooters_edge/client/demos/demo_content.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q2/client/q2_demo.hpp"
#include "vfs/pak.hpp"

namespace se = shooters_edge::client;

namespace {

bool holds(const std::vector<std::string>& names, const std::string& n) {
  return std::find(names.begin(), names.end(), n) != names.end();
}

}  // namespace

TEST(a_demo_names_its_map_models_sounds_and_the_basics) {
  const std::vector<uint8_t> rec = se::write_multiview_match(se::highlight_match("Tower"));
  std::vector<std::string> names;
  std::string error;
  CHECK_MSG(se::demo_files(rec, names, error), error);
  CHECK(std::is_sorted(names.begin(), names.end()));
  CHECK(std::adjacent_find(names.begin(), names.end()) == names.end());
  CHECK(holds(names, "maps/tower.bsp") && holds(names, "maps/tower.lit"));  // lower case
  CHECK(holds(names, "gfx/palette.lmp") && holds(names, "progs/player.mdl"));
  CHECK(holds(names, "particles/"));
  CHECK(holds(names, "gfx.wad") && holds(names, "progs/v_light.mdl"));  // his bar, his weapons
  CHECK(holds(names, "gfx/ranking.lmp"));                               // and his scoreboard
  // The sounds no server lists; the folders a live match brings stay out of a recording's.
  CHECK(holds(names, "sound/weapons/ric1.wav") && holds(names, "sound/ambience/water1.wav"));
  CHECK(!holds(names, "sound/player/"));
  for (const std::string& n : names) {
    CHECK_MSG(n.find('*') == std::string::npos, n);  // no inline model
    CHECK_MSG(std::none_of(n.begin(), n.end(), [](char c) { return c >= 'A' && c <= 'Z'; }), n);
  }
  std::string list;
  for (const std::string& n : names) list += n + "\n";
  CHECK_MSG(names.size() > 12, list);
}

TEST(the_replay_file_names_the_same_files) {
  const std::vector<uint8_t> rec = se::write_multiview_match(se::highlight_match());
  std::vector<uint8_t> file;
  std::string error;
  CHECK(se::pack_demo(rec, file, error));
  std::vector<std::string> plain, packed;
  CHECK(se::demo_files(rec, plain, error));
  CHECK_MSG(se::demo_files(file, packed, error), error);
  CHECK(plain == packed);
}

TEST(a_file_that_is_no_demo_is_refused) {
  const std::vector<uint8_t> junk = {'n', 'o', 't', ' ', 'a', ' ', 'd', 'e', 'm', 'o'};
  std::vector<std::string> names;
  std::string error;
  CHECK(!se::demo_files(junk, names, error));
  CHECK(!error.empty());
}

TEST(a_q2_demo_names_its_map_model_folders_and_pictures) {
  const std::vector<uint8_t> rec = se::q2_fixture(2, 4);
  std::vector<std::string> names;
  std::string error;
  CHECK_MSG(se::demo_files(rec, names, error), error);
  CHECK(holds(names, "maps/yard.bsp") && !holds(names, "maps/yard.lit"));
  CHECK(!holds(names, "maps/"));  // the level leads the models' list: never every map's folder
  CHECK(holds(names, "models/things/thing1/"));  // the model's folder: it and its skins
  CHECK(holds(names, "pics/colormap.pcx") && !holds(names, "gfx/palette.lmp"));
  CHECK(holds(names, "pics/num_0.pcx") && holds(names, "models/weapons/v_rail/"));
  CHECK(holds(names, "sound/world/ric1.wav") && holds(names, "sound/player/male/"));
  for (const std::string& n : names) CHECK(n.find("tris.md2") == std::string::npos);
}

TEST(a_q2_map_names_its_texture_files) {
  // A version 38 map (the bsp plugin's fixture).
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v38, &bsp, &error),
            error);
  std::vector<std::string> more;
  se::content_needs("maps/yard.bsp", bsp, {}, more);
  CHECK(!more.empty());
  for (const std::string& m : more) CHECK(m.rfind("textures/", 0) == 0 && m.ends_with(".wal"));
  more.clear();
  se::content_needs("sound/a.wav", bsp, {}, more);  // only a map names more
  CHECK(more.empty());
}

TEST(a_map_of_materials_names_the_pictures_its_scripts_draw_with) {
  ge::bsp::Fixture f = ge::bsp::sample_fixture();
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(f, ge::bsp::Family::v46, &bsp, &error), error);
  ge::bsp::Map map;
  CHECK_MSG(ge::bsp::read_bsp(bsp, &map, &error), error);
  CHECK(map.textures.size() > 1);
  if (map.textures.size() < 2) return;
  // The first name has a script (a glow over a wall, both elsewhere), the second none.
  const std::string scripted = map.textures[0].name, plain = map.textures[1].name;
  const std::string script = scripted +
                             "\n{\n{\nmap textures/far/wall.tga\n}\n"
                             "{\nmap textures/far/glow.tga\nblendfunc add\n}\n}\n";
  const std::vector<uint8_t> some = {1, 2, 3, 4};
  std::vector<uint8_t> pak;
  CHECK_MSG(ge::vfs::write_pak({{"scripts/a.shader", {script.begin(), script.end()}},
                                {"textures/far/wall.jpg", some},
                                {"textures/far/glow.tga", some},
                                {plain + ".jpg", some},
                                {"textures/far/other.tga", some}},
                               &pak, &error),
            error);
  se::SearchPath files;
  CHECK_MSG(se::add_archive(files, "a.pak", std::move(pak), error), error);
  std::vector<std::string> more;
  se::content_needs("maps/yard.bsp", bsp, files.vfs, more);
  CHECK(holds(more, "textures/far/wall.jpg"));  // named a .tga, kept as a .jpg
  CHECK(holds(more, "textures/far/glow.tga"));
  CHECK(holds(more, plain + ".jpg"));
  CHECK(!holds(more, "textures/far/other.tga"));
}

TEST(a_map_is_read_by_its_own_games_rules_whichever_game_is_first) {
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v46, &bsp, &error),
            error);
  bsp[4] = 47;  // the header's version: the later game's, whose scripts have words of their own
  ge::bsp::Map map;
  CHECK_MSG(ge::bsp::read_bsp(bsp, &map, &error), error);
  CHECK(!map.textures.empty());
  if (map.textures.empty()) return;
  const std::string script = map.textures[0].name + "\n{\n{\nmapcomp textures/far/deep.tga\n}\n" +
                             "{\nmapnocomp textures/far/deep.tga\n}\n}\n";
  std::vector<uint8_t> pak;
  CHECK_MSG(ge::vfs::write_pak({{"scripts/a.shader", {script.begin(), script.end()}},
                                {"textures/far/deep.jpg", {1, 2, 3, 4}}},
                               &pak, &error),
            error);
  se::SearchPath files;
  CHECK_MSG(se::add_archive(files, "a.pak", std::move(pak), error), error);
  std::vector<std::string> more;
  se::content_needs("maps/yard.bsp", bsp, files.vfs, more);
  CHECK(holds(more, "textures/far/deep.jpg"));
}
