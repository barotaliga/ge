// `script help`: the console language's guide and its live lists in a game's CLI (Shooter's
// Edge's): the language's commands with their help, the game's values and functions with the
// team kind marked, and the rulesets of the game named, which say what each limits.
//
// ge:summary Tests the game CLI's script help: the guide, the live lists, the rulesets by game
// ge:keywords test gamecli script-help scripting-guide game-values rulesets
// ge:skill agent-interface testing
#include <filesystem>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "shooters_edge/cli/spec.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;

namespace {

int run(std::vector<std::string> args, std::string& out) {
  const fs::path root = fs::temp_directory_path() / "gamecli_script_test";
  fs::create_directories(root);
  args.insert(args.begin(), "--fs_basedir_q1=" + root.string());
  args.insert(args.begin(), "--fs_basedir_q2=" + root.string());
  return gc::run(shooters_edge::cli::spec(), args, out, (root / "bin").string());
}

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

}  // namespace

TEST(the_guide_teaches_the_language) {
  std::string out;
  CHECK(run({"script", "help"}, out) == 0);
  CHECK_MSG(has(out, "func name(a, b) {") && has(out, "bindif") && has(out, "cond name"), out);
  CHECK(has(out, "script help values"));
}

TEST(the_lists_are_the_games_own) {
  std::string out;
  CHECK(run({"script", "help", "commands"}, out) == 0);
  CHECK_MSG(has(out, "func  func <name>") && has(out, "bindif  bindif") && has(out, "if  if <a>"),
            out);
  out.clear();
  CHECK(run({"script", "help", "values"}, out) == 0);
  CHECK_MSG(has(out, "\nhealth  Your health.  (the player's own state") &&
                has(out, "\nmap  The map being played"),
            out);
  out.clear();
  CHECK(run({"script", "help", "functions"}, out) == 0);
  CHECK_MSG(has(out, "has_weapon(n)  1 when you carry") && has(out, "(the player's own state") &&
                out.rfind("min(a, b, ...)  The smallest", 0) == 0 && has(out, "random(a, b)  "),
            out);
}

TEST(the_rulesets_say_what_each_limits_for_the_game_named) {
  std::string out;
  CHECK(run({"--fs_basegame=q1", "script", "help", "rulesets"}, out) == 0);
  CHECK_MSG(has(out, "default: ") && has(out, "smackdown: ") &&
                has(out, "scripts: a line that read the player's own state runs only"),
            out);
  out.clear();
  CHECK(run({"--fs_basegame=q2", "script", "help", "rulesets", "--json"}, out) == 0);
  CHECK_MSG(has(out, "\"limits_scripts\"") && !has(out, "smackdown"), out);
  out.clear();  // a game with no rulesets of its own has every game's common one
  CHECK(run({"--fs_basegame=q3", "script", "help", "rulesets"}, out) == 0);
  CHECK_MSG(has(out, "competition: ") && !has(out, "duel"), out);
  out.clear();
  CHECK(run({"script", "help", "spells"}, out) == 2);
}
