// What a game loads, kind by kind (games/shooters_edge/classic/content/asset_kinds.hpp): a name
// told to be of one kind, the longer place before the shorter, each game by its own table; the
// names of a kind read from a small game; a sound that is none refused, and one that lost its loop
// told.
//
// ge:summary Tests the kinds of files a game loads, their names, and a file read before it goes in
// ge:keywords test asset_kinds kind_of files_of places_named unfit replace-sound
// ge:skill classic testing
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "audio/wav.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/asset_kinds.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace ct = ge::classic::content;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;

std::string word_of(const ct::Profile& game, const char* name) {
  const ct::FileKind* k = ct::kind_of(game, name);
  return k == nullptr ? "" : std::string(k->word);
}

}  // namespace

TEST(a_name_is_of_the_kind_of_its_longest_place) {
  const ct::Profile& q1 = ct::q1_profile();
  CHECK(word_of(q1, "progs/v_rock.mdl") == "held" && word_of(q1, "progs/ogre.mdl") == "models");
  CHECK(word_of(q1, "progs/player.mdl_0") == "skins" &&
        word_of(q1, "progs/s_light.spr") == "sprites");
  CHECK(word_of(q1, "maps/b_rock0.bsp") == "boxes" && word_of(q1, "maps/e1m1.bsp") == "maps");
  CHECK(word_of(q1, "textures/charsets/conchars") == "letters");
  CHECK(word_of(q1, "progs.dat").empty());
  const ct::Profile& q2 = *ct::find_profile("q2");
  CHECK(word_of(q2, "pics/conchars") == "letters" && word_of(q2, "pics/m_main_game") == "menus");
  CHECK(word_of(q2, "pics/i_health.pcx") == "hud");
  CHECK(word_of(q2, "players/male/grunt.pcx") == "player skins");
  CHECK(word_of(q2, "players/male/tris.md2") == "players");
  CHECK(word_of(q2, "players/male/death1.wav") == "player sounds");
  CHECK(word_of(q2, "models/weapons/v_rocket/tris.md2") == "held");
  const ct::Profile& q3 = *ct::find_profile("q3");
  CHECK(word_of(q3, "models/weapons2/rocketl/rocketl.md3") == "held");
  CHECK(word_of(q3, "models/players/sarge/head_blue.skin") == "players");
  CHECK(word_of(q3, "scripts/base.shader") == "shaders" &&
        word_of(q3, "maps/q3dm1.aas") == "bot maps");
  // Every game answers for the same everyday words.
  for (const ct::Profile* g : {&q1, &q2, &q3})
    for (const char* said : {"textures", "charset", "hud", "menus", "skins", "weapons", "models",
                             "sound", "music", "skies", "crosshairs", "maps"})
      CHECK_MSG(ct::find_kind(*g, said) != nullptr, said);
}

TEST(a_kinds_names_are_listed_and_a_file_is_read_before_it_goes_in) {
  const fs::path root = fs::temp_directory_path() / "ge_asset_kinds";
  ge::test::clear_dir(root);
  fs::create_directories(root / "id1");
  const Bytes once = ge::audio::wav_bytes(std::vector<float>(64, 0.5f), 1, 11025);
  Bytes round = once, pak;
  // The mark a sound that goes round carries: a cue at its first sample.
  for (const uint32_t v : {0x20657563u, 28u, 1u, 1u, 0u, 0x61746164u, 0u, 0u, 0u})
    for (int i = 0; i < 4; ++i) round.push_back(uint8_t(v >> (8 * i)));
  round[4] = uint8_t(round.size() - 8);
  std::string error;
  CHECK(ge::vfs::write_pak({{"sound/hum.wav", round},
                            {"sound/a/hit.wav", once},
                            {"sound/b/hit.wav", once},
                            {"progs/v_axe.mdl", Bytes(8)},
                            {"progs/dog.mdl", Bytes(8)}},
                           &pak, &error));
  std::ofstream(root / "id1/pak0.pak", std::ios::binary)
      .write(reinterpret_cast<const char*>(pak.data()), std::streamsize(pak.size()));
  ct::SearchPath files;
  const ct::Profile& q1 = ct::q1_profile();
  CHECK_MSG(ct::open_game_dir(root.string(), "id1", files, error, q1), error);
  CHECK(ct::files_of(files, q1, *ct::find_kind(q1, "sounds")).size() == 3);
  const auto held = ct::files_of(files, q1, *ct::find_kind(q1, "held"));
  CHECK(held.size() == 1 && held[0] == "progs/v_axe.mdl");
  CHECK(ct::places_named(files, "hit.wav").size() == 2);
  CHECK(ct::places_named(files, "it.wav").empty());

  std::vector<std::string> mind;
  CHECK(!ct::unfit(files, "sound/a/hit.wav", Bytes(20), &mind).empty());
  CHECK(!ct::unfit(files, "progs/dog.mdl", Bytes(200), &mind).empty());
  CHECK(ct::unfit(files, "sound/a/hit.wav", once, &mind).empty() && mind.empty());
  CHECK(ct::unfit(files, "sound/hum.wav", round, &mind).empty() && mind.empty());
  CHECK(ct::unfit(files, "sound/hum.wav", once, &mind).empty() && mind.size() == 1);
  ge::test::clear_dir(root);
}
