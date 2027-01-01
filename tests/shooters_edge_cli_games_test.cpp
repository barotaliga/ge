// `secli games`, `games find` and `games add` (games/shooters_edge/cli/games.hpp) through the CLI's
// own front, in a player's folder made for the test: a folder searched as JSON, the plan that
// copies nothing, the games copied and listed, a second run that adds nothing, one game alone by
// name, the rest of a shareware game added later, a mission pack refused without its game; and the
// agent's skill naming the commands. Fixtures only, never a game's data.
//
// ge:summary Tests secli games, games find and games add: the plan, copying, what is skipped,
// ge:summary the skill
// ge:keywords test secli games find add plan yes only select-game kept-games skill
// ge:skill shooter agent-interface testing
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "shooters_edge/classic/content/known_packs.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace content = ge::classic::content;
namespace gc = ge::gamecli;
namespace fs = std::filesystem;

namespace {

fs::path fresh(const std::string& name) {
  const fs::path d = fs::temp_directory_path() / "ge_cli_games_test" / name;
  ge::test::clear_dir(d);
  fs::create_directories(d);
  return fs::canonical(d);
}

// A pack holding one part of a game.
void save_part(const fs::path& to, const char* game, const char* folder, const char* name) {
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
  const content::DataPart* p = content::part_named(game, folder, name);
  for (const std::string_view m : content::maps_of(*p)) {
    std::vector<uint8_t> b(64, 1);
    const std::string head = p->game == "q1" ? std::string("\x1d\0\0\0", 4) : "IBSP";
    std::copy(head.begin(), head.end(), b.begin());
    files.emplace_back("maps/" + std::string(m) + ".bsp", b);
  }
  if (!p->sign.empty()) {
    std::vector<uint8_t> b(64, 1);
    if (p->sign.ends_with(".wad")) std::copy_n("WAD2", 4, b.begin());
    files.emplace_back(p->sign, b);
  }
  std::vector<uint8_t> out;
  std::string error;
  ge::vfs::write_pak(files, &out, &error);
  fs::create_directories(to.parent_path());
  std::ofstream(to, std::ios::binary)
      .write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
}

struct Player {
  fs::path data;
  std::string out;
  int run(std::vector<std::string> args) {
    args.push_back("--fs_data=" + data.string());
    return gc::run(shooters_edge::cli::spec(), args, out, data.string());
  }
  bool says(const std::string& words) const { return out.find(words) != std::string::npos; }
};

}  // namespace

TEST(a_folder_is_searched_and_its_games_added) {
  const fs::path disk = fresh("disk");
  Player p{fresh("data"), ""};
  save_part(disk / "odd/PAK0.PAK", "q1", "id1", "pak0.pak");
  save_part(disk / "odd/more/pak0.pak", "q1", "hipnotic", "pak0.pak");
  save_part(disk / "two/baseq2/pak0.pak", "q2", "baseq2", "pak0.pak");

  CHECK(p.run({"games", "find", disk.string(), "--json"}) == 0);
  CHECK(p.says("\"status\":\"ready\"") && p.says("\"edition\":\"shareware\""));
  CHECK(p.says("id1/pak1.pak is missing (episodes 2 to 4)"));
  CHECK(p.run({"games", "find", (disk / "none").string()}) == 1);

  // Without --yes only the plan, and nothing written.
  CHECK(p.run({"games", "add", disk.string()}) == 0);
  CHECK(p.says("Would add Quake II") && p.says("--yes"));
  CHECK(!fs::exists(p.data / "q2") && !fs::exists(p.data / "games"));

  CHECK(p.run({"games", "add", disk.string(), "--only=hipnotic", "--yes"}) == 1);
  CHECK(p.says("which is not added"));

  CHECK(p.run({"games", "add", disk.string(), "--only=q1,hipnotic", "--yes"}) == 0);
  CHECK(fs::exists(p.data / "q1/id1/pak0.pak") && fs::exists(p.data / "q1/hipnotic/pak0.pak"));
  CHECK(!fs::exists(p.data / "q2") && fs::exists(p.data / "games/q1.cfg"));
  CHECK(p.run({"games", "--json"}) == 0);
  CHECK(p.says("\"listed\":true") && p.says("Scourge of Armagon") && !p.says("Quake II"));

  // Now the rest: what is there is left alone.
  CHECK(p.run({"games", "add", disk.string(), "--yes"}) == 0);
  CHECK(p.says("Not Quake: you have it already") && fs::exists(p.data / "q2/baseq2/pak0.pak"));
  CHECK(p.run({"games", "add", disk.string(), "--yes"}) == 0);
  CHECK(p.says("nothing new to add"));

  // The episodes the shareware lacks, found later, go to the game already added.
  save_part(disk / "odd/PAK1.PAK", "q1", "id1", "pak1.pak");
  CHECK(p.run({"games", "add", disk.string(), "--yes"}) == 0);
  CHECK(fs::exists(p.data / "q1/id1/pak1.pak") && fs::exists(p.data / "q1/hipnotic/pak0.pak"));
  // The games' own folder is passed over, unless it is the one named.
  CHECK(p.run({"games", "find", p.data.parent_path().string(), "--json"}) == 0);
  CHECK(!p.says(p.data.generic_string() + "/q1"));
  CHECK(p.run({"games", "find", (p.data / "q1").string(), "--json"}) == 0);
  CHECK(p.says("\"status\":\"added\""));
}

TEST(a_folder_of_the_players_own_choosing_wins_no_more_once_added) {
  const fs::path disk = fresh("disk2");
  Player p{fresh("data2"), ""};
  save_part(disk / "baseq2/pak0.pak", "q2", "baseq2", "pak0.pak");
  fs::create_directories(p.data / "settings");
  std::ofstream(p.data / "settings/config.cfg")
      << "sensitivity 4\nfs_basedir_q2 \"/gone\"\nfs_basedir_q3 \"/kept\"\n";
  CHECK(p.run({"games", "add", disk.string(), "--yes"}) == 0);
  std::ifstream in(p.data / "settings/config.cfg");
  const std::string left((std::istreambuf_iterator<char>(in)), {});
  CHECK(left == "sensitivity 4\nfs_basedir_q3 \"/kept\"\n");
  CHECK(p.run({"games"}) == 0);
  CHECK(p.says("Quake II ("));
}

TEST(the_agents_skill_knows_the_finder) {
  const std::string skill = gc::skill_text(shooters_edge::cli::spec());
  for (const char* words : {"games find", "games add", "--yes", "`incomplete`"})
    CHECK_MSG(skill.find(words) != std::string::npos, words);
}
