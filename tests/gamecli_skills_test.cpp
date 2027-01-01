// `install-skills` (engine/cli/game/skills.cpp): every skill lands in both folders agents read, in
// the folder named and in the home folder, names this game's programs and nothing of the engine's
// tree; a second run changes nothing, an old one of ours is brought up to date, and a player's own
// skill or change stays until --force. The movement scripts in the guide all read.
//
// ge:summary Tests the game CLI's install-skills: where, what, whose files, the guide's examples
// ge:keywords test gamecli install-skills agent-skills global path force dry-run move-scripts movie
// ge:skill agent-interface testing
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "input/move_script.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;

namespace {

fs::path fresh(const char* name) {
  const fs::path p = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(p, ec);
  fs::create_directories(p / "home", ec);
  const std::string home = (p / "home").string();
#ifdef _WIN32
  _putenv_s("USERPROFILE", home.c_str());
#else
  setenv("HOME", home.c_str(), 1);
#endif
  return p;
}

int run(std::vector<std::string> args, std::string& out, const fs::path& root) {
  gc::Spec spec;
  spec.game = "my_game";
  spec.title = "My Game";
  spec.cli = "mycli";
  spec.window = "mygame";
  args.insert(args.begin(), "install-skills");
  return gc::run(spec, args, out, (root / "home" / "games" / "bin").string());
}

std::string read(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

bool has(const std::string& s, const std::string& part) { return s.find(part) != s.npos; }

constexpr const char* kNames[] = {"my-game", "movie", "player-config", "move-scripts"};

}  // namespace

TEST(every_skill_lands_where_agents_look_and_stands_alone) {
  const fs::path root = fresh("ge_gamecli_skills");
  std::string out;
  CHECK(run({"--global"}, out, root) == 0);
  for (const char* folder : {".agents", ".claude"})
    for (const std::string name : kNames) {
      const std::string text = read(root / "home" / folder / "skills" / name / "SKILL.md");
      CHECK_MSG(text.starts_with("---\nname: " + name + "\ndescription: \""), name);
      CHECK_MSG(has(text, "`~/games/bin`"), name + " does not say where the programs are");
      for (const char* not_there : {"<game's", "docs/", "engine/", "consumer-skills", "`ge "})
        CHECK_MSG(!has(text, not_there), name + " says " + not_there);
    }
  // The guide sends an agent to a group's help.
  gc::Spec spec;
  CHECK(gc::run(spec, {"help", "controls"}, out, "") == 0 && has(out, "controls show"));
  const std::string film = read(root / "home/.agents/skills/movie/SKILL.md");
  CHECK(has(film, "mycli movie check") && has(film, "mygame -hidden"));
  fs::remove_all(root);
}

TEST(a_players_own_skill_stays_until_forced) {
  const fs::path root = fresh("ge_gamecli_skills_own");
  const std::string path = "--path=" + root.string();
  std::string out;
  CHECK(run({path, "--dry-run"}, out, root) == 0);
  CHECK(!fs::exists(root / ".agents"));
  CHECK(run({"movie", path}, out, root) == 0);
  CHECK(fs::exists(root / ".claude/skills/movie/SKILL.md"));
  CHECK(!fs::exists(root / ".agents/skills/move-scripts"));
  CHECK(run({"movie", path}, out, root) == 0);
  CHECK_MSG(has(out, "0 files written"), out);

  // Written by an older CLI (here one in another folder): ours, so brought up to date.
  const fs::path film = root / ".agents/skills/movie/SKILL.md";
  const std::string ours = read(film);
  CHECK(run({"movie", path}, out, root / "elsewhere") == 0);
  CHECK(read(film) != ours);
  CHECK(run({"movie", path}, out, root) == 0);
  CHECK(read(film) == ours);

  std::ofstream(film, std::ios::binary) << "mine\n" << ours;
  CHECK(run({path}, out, root) == 0);
  CHECK_MSG(has(out, "1 left as they are") && has(out, "--force"), out);
  CHECK(read(film).starts_with("mine\n"));
  CHECK(run({path, "--force"}, out, root) == 0);
  CHECK(read(film) == ours);

  CHECK(run({"films", path}, out, root) == 2);
  CHECK_MSG(has(out, "my-game, movie, player-config, move-scripts"), out);
  CHECK(run({"--path=" + (root / "nowhere").string()}, out, root) == 1);
  CHECK(run({"--path", root.string()}, out, root) == 2);
  CHECK(run({"--global", path}, out, root) == 2);
  fs::remove_all(root);
}

TEST(the_guides_movement_scripts_read) {
  const fs::path root = fresh("ge_gamecli_skills_moves");
  std::string out;
  CHECK(run({"--global"}, out, root) == 0);
  const std::string text = read(root / "home/.agents/skills/move-scripts/SKILL.md");
  int scripts = 0;
  for (size_t at = text.find("```moves\n"); at != text.npos; at = text.find("```moves\n", at)) {
    at += 9;
    ge::input::MoveScript script;
    std::string error;
    CHECK_MSG(ge::input::read_moves(text.substr(at, text.find("```", at) - at), script, error),
              error);
    scripts++;
  }
  CHECK(scripts == 2);
  fs::remove_all(root);
}
