// `install-skills` (engine/cli/game/skills.cpp): one skill, an index and a file for each topic,
// lands in both folders agents read, in the folder named and in the home folder; every topic is in
// the index or named by the topic it is part of, and nothing in them is of the engine's tree; a
// second run changes nothing, older ones of ours are brought up to date or taken away, and what a
// player wrote or changed stays until --force. The movement scripts in the topic all read.
//
// ge:summary Tests the game CLI's install-skills: the index and its topics, where, whose files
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

gc::Spec my_game() {
  gc::Spec spec;
  spec.game = "my_game";
  spec.title = "My Game";
  spec.cli = "mycli";
  spec.window = "mygame";
  return spec;
}

int run(std::vector<std::string> args, std::string& out, const fs::path& root) {
  const gc::Spec spec = my_game();
  args.insert(args.begin(), "install-skills");
  return gc::run(spec, args, out, (root / "home" / "games" / "bin").string());
}

std::string read(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

bool has(const std::string& s, const std::string& part) { return s.find(part) != s.npos; }

void write(const fs::path& p, const std::string& text) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  std::ofstream(p, std::ios::binary) << text;
}

// An installed file as an older CLI left it: whole, or changed by the player since. Its last line
// is a real one's, so its hash holds for what stands above it.
std::string one_of_ours(const fs::path& root) {
  return read(root / ".agents/skills/my-game/topics/movie.md");
}

}  // namespace

TEST(one_skill_names_every_topic_and_stands_alone) {
  const fs::path root = fresh("ge_gamecli_skills");
  std::string out;
  CHECK(run({"--global"}, out, root) == 0);
  for (const char* folder : {".agents", ".claude"}) {
    const fs::path skill = root / "home" / folder / "skills" / "my-game";
    const std::string index = read(skill / "SKILL.md");
    CHECK(index.starts_with("---\nname: my-game\ndescription: \""));
    CHECK(has(index, "`~/games/bin`"));
    CHECK_MSG(index.size() < 8000, "the index is for choosing a topic: keep it short");
    int topics = 0;
    for (const auto& e : fs::directory_iterator(skill / "topics")) {
      const std::string name = e.path().filename().string();
      CHECK_MSG(has(index, "`topics/" + name + "`"), name);
      CHECK_MSG(read(e.path()).starts_with("# "), name + " starts with its title");
      topics++;
    }
    CHECK(topics >= 3);
    CHECK(fs::exists(skill / "topics/mycli.md"));
  }
  for (const std::string& f : gc::skill_faults(my_game())) CHECK_MSG(false, f);
  // The guide sends an agent to a group's help.
  gc::Spec spec;
  CHECK(gc::run(spec, {"help", "controls"}, out, "") == 0 && has(out, "controls show"));
  const std::string film = read(root / "home/.agents/skills/my-game/topics/movie.md");
  CHECK(has(film, "mycli movie check") && has(film, "mygame -hidden"));
  fs::remove_all(root);
}

TEST(a_topic_that_would_not_be_read_is_a_fault) {
  const auto faults = [](std::vector<std::string> topics) {
    gc::Spec spec = my_game();
    spec.topics = std::move(topics);
    std::string all;
    for (const std::string& f : gc::skill_faults(spec)) all.append(f).append("\n");
    return all;
  };
  const std::string front =
      "---\nname: hosting\ntopic: \"host a game\"\ndescription: \"Use when. X\"\n---\n\n";
  const std::string part = "---\nname: hosting-tv\npart-of: hosting\n---\n# TV\n";
  CHECK(faults({front + "# Hosting\nTV: `hosting-tv.md`\n", part}).empty());
  CHECK(has(faults({front + "# Hosting\n", part}), "does not name hosting-tv.md"));
  CHECK(has(faults({part}), "is no topic"));
  CHECK(has(faults({front + "# A\n", front + "# B\n"}), "two have this name"));
  CHECK(has(faults({"---\nname: hosting\n---\n# A\n"}), "what a player asks for"));
  CHECK(has(faults({front + "see docs/x.md\n"}), "says docs/"));
  CHECK(has(faults({"# No front matter\n"}), "no `name:`"));
}

TEST(a_players_own_file_stays_until_forced) {
  const fs::path root = fresh("ge_gamecli_skills_own");
  const std::string path = "--path=" + root.string();
  std::string out;
  CHECK(run({path, "--dry-run"}, out, root) == 0);
  CHECK(!fs::exists(root / ".agents"));
  CHECK(run({path}, out, root) == 0);
  CHECK(fs::exists(root / ".claude/skills/my-game/topics/movie.md"));
  CHECK(run({path}, out, root) == 0);
  CHECK_MSG(has(out, "0 files written"), out);

  // Written by an older CLI (here one in another folder): ours, so brought up to date.
  const fs::path index = root / ".agents/skills/my-game/SKILL.md";
  const std::string ours = read(index);
  CHECK(run({path}, out, root / "elsewhere") == 0);
  CHECK(read(index) != ours);
  CHECK(run({path}, out, root) == 0);
  CHECK(read(index) == ours);

  write(index, "mine\n" + ours);
  CHECK(run({path}, out, root) == 0);
  CHECK_MSG(has(out, "1 left as they are") && has(out, "--force"), out);
  CHECK(read(index).starts_with("mine\n"));
  CHECK(run({path, "--force"}, out, root) == 0);
  CHECK(read(index) == ours);

  CHECK(run({"movie", path}, out, root) == 2);
  CHECK(run({"--path=" + (root / "nowhere").string()}, out, root) == 1);
  CHECK(run({"--path", root.string()}, out, root) == 0);  // as --path=<dir>
  CHECK(run({"--global", path}, out, root) == 2);
  fs::remove_all(root);
}

TEST(older_skills_of_their_own_give_way_to_the_one) {
  const fs::path root = fresh("ge_gamecli_skills_old");
  const std::string path = "--path=" + root.string();
  std::string out;
  CHECK(run({path}, out, root) == 0);
  const fs::path skills = root / ".agents/skills";
  const std::string ours = one_of_ours(root);
  write(skills / "movie/SKILL.md", ours);
  write(skills / "move-scripts/SKILL.md", "a line of the player's\n" + ours);
  write(skills / "my-game/topics/gone.md", ours);
  write(skills / "my-game/topics/notes.md", "the player's own\n");
  write(root / ".claude/skills/movie/SKILL.md", "the player's own film skill\n");
  CHECK(run({path, "--dry-run"}, out, root) == 0);
  CHECK(fs::exists(skills / "movie/SKILL.md"));
  CHECK(run({path}, out, root) == 0);
  CHECK_MSG(has(out, "2 older removed, 1 left as they are"), out);
  CHECK(!fs::exists(skills / "movie"));
  CHECK(!fs::exists(skills / "my-game/topics/gone.md"));
  CHECK(fs::exists(skills / "move-scripts/SKILL.md"));
  CHECK(run({path, "--force"}, out, root) == 0);
  CHECK(!fs::exists(skills / "move-scripts"));
  CHECK(read(root / ".claude/skills/movie/SKILL.md") == "the player's own film skill\n");
  CHECK(read(skills / "my-game/topics/notes.md") == "the player's own\n");
  fs::remove_all(root);
}

TEST(the_guides_movement_scripts_read) {
  const fs::path root = fresh("ge_gamecli_skills_moves");
  std::string out;
  CHECK(run({"--global"}, out, root) == 0);
  const std::string text = read(root / "home/.agents/skills/my-game/topics/move-scripts.md");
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
