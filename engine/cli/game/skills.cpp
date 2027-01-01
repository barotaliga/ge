// `install-skills`: the skills a player's agent reads, carried in the CLI and written where agents
// look for them, so a player with only the built programs runs one command and their agent can
// make a film in the game.
//
// WHAT IS INSTALLED. The CLI's own skill (skill_text, generated from the command table) and the
// guides in `kGuides`: consumer skills (consumer-skills/<name>/SKILL.md) that need nothing but the
// built programs. Another one is a file there, an embed line in module.cmake and a row here. A
// guide names the programs as `<game's CLI>` and `<game's program>`; each is written with the
// names of this game, and ends with the folder they lie in.
//
// WHERE. `<base>/.agents/skills/<name>/SKILL.md`, which most agents read, and the same under
// `.claude/skills`, the one Claude Code reads. The base is the current folder, `--path`'s, or the
// home folder with `--global`.
//
// WHOSE. The last line of an installed file carries the hash of what stands above it. A file
// whose hash holds is ours and is brought up to date; one the player changed, or a skill of their
// own by the same name, is left and named until `--force`.
//
// ge:summary install-skills: the player's agent skills written into a folder or the home folder
// ge:keywords gamecli install-skills agent-skills player-skills global path skill movie
// ge:keywords move-scripts player-config cmd_install_skills agents-folder claude-folder
// ge:skill agent-interface
// ge:test tests/gamecli_skills_test.cpp
#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "cli/game/commands.hpp"
#include "core/json_write.hpp"
#include "mod/sha256.hpp"
#include "movie/script.hpp"

extern const unsigned char kMoveScriptsSkill[];
extern const std::size_t kMoveScriptsSkill_size;
extern const unsigned char kPlayerConfigSkill[];
extern const std::size_t kPlayerConfigSkill_size;

namespace ge::gamecli {

namespace fs = std::filesystem;
using core::json_arr;
using core::json_bool;
using core::json_obj;
using core::json_str;

namespace {

struct Guide {
  const char* name;
  const char* about;  // a few words for the player
  std::string (*text)();
};

std::string embedded(const unsigned char* bytes, std::size_t size) {
  std::string text(reinterpret_cast<const char*>(bytes), size);
  std::erase(text, '\r');  // a checkout on Windows
  return text;
}
std::string move_scripts() { return embedded(kMoveScriptsSkill, kMoveScriptsSkill_size); }
std::string player_config() { return embedded(kPlayerConfigSkill, kPlayerConfigSkill_size); }

constexpr Guide kGuides[] = {
    {"movie", "make a film in the game, staged or cut from recorded matches", movie::film_guide},
    {"player-config", "set up your settings, keys and configs, and find out why one is as it is",
     player_config},
    {"move-scripts", "have your player do a move from a text file", move_scripts},
};

constexpr const char* kFolders[] = {".agents/skills", ".claude/skills"};

struct Skill {
  std::string name, about, text;
};

fs::path path_of(const std::string& s) { return {std::u8string(s.begin(), s.end())}; }
std::string words_of(const fs::path& p) {
  const auto u8 = p.generic_u8string();
  return {u8.begin(), u8.end()};
}

void replace_all(std::string& s, std::string_view from, std::string_view to) {
  for (size_t at = s.find(from); at != s.npos; at = s.find(from, at + to.size()))
    s.replace(at, from.size(), to);
}

// A folder as the skill says it: below the home folder from `~`, so a skill a player shares does
// not carry their name.
std::string folder_words(const std::string& dir) {
  std::error_code ec;
  const fs::path full = fs::absolute(path_of(dir), ec).lexically_normal();
  const std::string home = home_dir();
  if (!home.empty()) {
    const fs::path rel = full.lexically_relative(path_of(home).lexically_normal());
    if (!rel.empty() && *rel.begin() != "..") return words_of(fs::path("~") / rel);
  }
  return words_of(full);
}

std::string sealed_line(const Ctx& ctx, std::string_view text) {
  return "<!-- Written by `" + std::string(ctx.spec.cli) + " install-skills` " +
         mod::sha256_hex(text.data(), text.size()).substr(0, 16) + " -->\n";
}

// A program that plays several games opens the last one played: how a command line names another.
std::string which_game(const Spec& spec) {
  if (spec.game_words.empty() || !spec.window[0]) return "";
  std::string text = "`" + std::string(spec.window) +
                     "` plays several games and opens the one played last. Always name the one you "
                     "mean, before the other words on its command line (and to `" +
                     spec.cli + "`, when it speaks of another):\n\n";
  // A game answers to several words; each game is one line.
  std::vector<std::string> told;
  for (const GameWord& g : spec.game_words) {
    if (!g.value[0] || std::ranges::find(told, g.value) != told.end()) continue;
    told.emplace_back(g.value);
    std::string names;
    for (const GameWord& w : spec.game_words)
      if (std::string_view(w.value) == g.value)
        names.append(names.empty() ? "" : ", ").append(w.word);
    text.append("- ").append(names).append(": `").append(spec.window).append(" +set ");
    text.append(g.flag).append(" ").append(g.value).append("`, `").append(spec.cli);
    text.append(" --").append(g.flag).append("=").append(g.value).append("`\n");
  }
  return text + "\n";
}

std::string finished(const Ctx& ctx, std::string text) {
  const std::string cli = ctx.spec.cli, window = ctx.spec.window;
  replace_all(text, "<game's CLI>", cli);
  replace_all(text, "<game's program>", window.empty() ? ctx.spec.title : window);
  if (text.back() != '\n') text += '\n';
  text += "\n## Where the programs are\n\n`" + cli + "`" +
          (window.empty() ? std::string() : " and `" + window + "` (the game)") + " were in `" +
          folder_words(ctx.self_dir) +
          "` when this was written. When a command is not found, run it from there.\n\n" +
          which_game(ctx.spec);
  return text + sealed_line(ctx, text);
}

// Whether `install-skills` wrote this text and nobody changed it since.
bool is_ours(const Ctx& ctx, std::string text) {
  std::erase(text, '\r');
  const size_t at = text.rfind("<!-- Written by ");
  return at != text.npos && text.substr(at) == sealed_line(ctx, text.substr(0, at));
}

std::vector<Skill> skills(const Ctx& ctx) {
  const std::string own = skill_text(ctx.spec);
  const size_t at = own.find("name: ") + 6;
  std::vector<Skill> out;
  out.push_back({own.substr(at, own.find('\n', at) - at),
                 "settings, servers, hosting and joining, recordings, logs", finished(ctx, own)});
  for (const Guide& g : kGuides) out.push_back({g.name, g.about, finished(ctx, g.text())});
  return out;
}

bool write_file(const fs::path& path, const std::string& text) {
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  f << text;
  f.close();
  return !f.fail();
}

}  // namespace

int cmd_install_skills(Ctx& ctx) {
  const std::string again = std::string(ctx.spec.cli) + " install-skills";
  const bool global = ctx.has("global");
  std::string base = ctx.flag("path");
  if (ctx.has("path") && base.empty())
    return refuse(ctx, 2, "--path names no folder", again + " --path=<dir>");
  if (global && ctx.has("path"))
    return refuse(ctx, 2, "--global and --path name two places", again + " --global");
  if (base == "~" || base.starts_with("~/")) base = home_dir() + base.substr(1);
  if (global) base = home_dir();
  if (global && base.empty())
    return refuse(ctx, 1, "the home folder is not known", again + " --path=<your home folder>");
  std::error_code ec;
  const fs::path root =
      base.empty() ? fs::current_path(ec) : fs::absolute(path_of(base), ec).lexically_normal();
  if (!fs::is_directory(root, ec))
    return refuse(ctx, 1, words_of(root) + " is no folder", "make it first, or name another");

  std::vector<Skill> all = skills(ctx);
  std::string names;
  for (const Skill& s : all) names.append(names.empty() ? "" : ", ").append(s.name);
  for (const std::string& w : ctx.words)
    if (std::ranges::none_of(all, [&](const Skill& s) { return s.name == w; }))
      return refuse(ctx, 2,
                    std::string("no skill is called '").append(w).append("'; there are: ") += names,
                    again);
  if (!ctx.words.empty())
    std::erase_if(all, [&](const Skill& s) {
      return std::ranges::find(ctx.words, s.name) == ctx.words.end();
    });

  const bool dry = ctx.has("dry-run");
  std::vector<std::string> rows, places;
  std::string text;
  int left = 0, written = 0;
  for (const char* folder : kFolders) {
    const fs::path dir = root / folder;
    // One of the two is often a link to the other: written once.
    if (!places.empty() && fs::equivalent(dir, path_of(places.front()), ec)) continue;
    places.push_back(words_of(dir));
    for (const Skill& s : all) {
      const fs::path file = dir / s.name / "SKILL.md";
      const bool there = fs::exists(file, ec);
      std::string now;
      if (there) {
        std::ifstream in(file, std::ios::binary);
        now.assign(std::istreambuf_iterator<char>(in), {});
      }
      const char* state = there ? "updated" : "written";
      if (now == s.text) {
        state = "already there";
      } else if (there && !is_ours(ctx, now) && !ctx.has("force")) {
        state = "left: it is yours, or changed by you";
        left++;
      } else {
        if (!dry && !write_file(file, s.text))
          return refuse(ctx, 1, words_of(file) + " could not be written",
                        "check that you may write there, or name another folder with --path=<dir>");
        written++;
      }
      text += words_of(file) + ": " + state + "\n";
      rows.push_back(json_obj({{"name", json_str(s.name)},
                               {"about", json_str(s.about)},
                               {"file", json_str(words_of(file))},
                               {"state", json_str(state)}}));
    }
  }
  text += "\n";
  for (const Skill& s : all) text += s.name + ": " + s.about + "\n";
  std::string summary = std::to_string(written) + (written == 1 ? " file " : " files ") +
                        (dry ? "would be written" : "written");
  if (left > 0) summary += ", " + std::to_string(left) + " left as they are";
  std::string next = "start your agent " + (global ? "anywhere" : "in " + words_of(root)) +
                     " and ask it, for example, to make a film of your last match";
  if (left > 0) {
    next = again;
    for (const std::string& w : ctx.words) next += " " + w;
    if (global) next += " --global";
    if (ctx.has("path")) next += " --path=" + words_of(root);
    next += " --force (ours in place of yours)";
  }
  return answer(ctx,
                json_obj({{"folders",
                           [&] {
                             std::vector<std::string> v;
                             v.reserve(places.size());
                             for (const std::string& p : places) v.push_back(json_str(p));
                             return json_arr(v);
                           }()},
                          {"skills", json_arr(rows)},
                          {"dry_run", json_bool(dry)}}),
                text, summary, next);
}

}  // namespace ge::gamecli
