// The player CLI's servers from a template (host_templates.hpp).
//
// ge:summary secli host templates and host new, defined: templates read, filled in and written
// ge:keywords secli host new templates template server-config fill_template made-up-password
// ge:skill shooter agent-interface
// ge:test tests/shooters_edge_cli_templates_test.cpp
#include "shooters_edge/cli/host_templates.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <string>

#include "cli/game/player_config.hpp"
#include "cli/game/sides.hpp"
#include "console/cfg_tidy.hpp"
#include "console/console.hpp"
#include "core/json_write.hpp"
#include "core/replace_file.hpp"
#include "net/token.hpp"
#include "server/server.hpp"

namespace ge::gamecli {
std::vector<std::string> shooters_edge_templates();  // cmake/EmbedTopics.cmake
}

namespace shooters_edge::cli {
namespace {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
using ge::core::json_arr;
using ge::core::json_bool;
using ge::core::json_obj;
using ge::core::json_str;
using Values = std::vector<std::pair<std::string, std::string>>;

// The flags that are settings, and the setting each is.
struct Given {
  const char* flag;
  const char* setting;
  const char* value;
  const char* help;
};
constexpr Given kGiven[] = {
    {"name", "sv_hostname", "<text>", "the server's name in the browser"},
    {"map", "sv_map", "<name>", "the first map"},
    {"maps", "sv_maprotation", "<names>", "the maps after it, in turn: \"dm2 dm4 dm6\""},
    {"maxclients", "sv_maxclients", "<n>", "the most players"},
    {"spectators", "sv_maxspectators", "<n>", "the most who watch"},
    {"timelimit", "timelimit", "<minutes>", "how long a match lasts"},
    {"fraglimit", "fraglimit", "<n>", "the frags that end a match"},
};

std::string trim(std::string_view s) {
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
  return std::string(s);
}

// The next line of `text` from `at`, which moves past it; false at the end.
bool next_line(std::string_view text, size_t& at, std::string& line) {
  if (at >= text.size()) return false;
  const size_t end = std::min(text.find('\n', at), text.size());
  line.assign(text.substr(at, end - at));
  at = end + 1;
  return true;
}

// The setting a config line sets ("": none), and where its value starts and its comment.
struct CfgLine {
  std::string name;
  size_t value = 0, comment = std::string::npos;
};
CfgLine read_line(const std::string& line) {
  CfgLine out;
  bool quoted = false;
  for (size_t i = 0; i < line.size(); i++) {
    if (line[i] == '"') quoted = !quoted;
    // A `//` inside a value (a web address) is quoted in these files.
    if (!quoted && line.compare(i, 2, "//") == 0) {
      out.comment = i;
      break;
    }
  }
  const std::string body = line.substr(0, out.comment);
  size_t at = 0;
  const auto word = [&body, &at] {
    while (at < body.size() && body[at] == ' ') at++;
    const size_t from = at;
    while (at < body.size() && body[at] != ' ') at++;
    return body.substr(from, at - from);
  };
  out.name = word();
  if (out.name == "set" || out.name == "seta") out.name = word();
  while (at < body.size() && body[at] == ' ') at++;
  out.value = at;
  return out;
}

bool lists(const std::string& words, std::string_view word) {
  return (" " + words + " ").find(" " + std::string(word) + " ") != std::string::npos;
}

std::string lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

const ServerTemplate* find_template(std::string name) {
  name = lower(std::move(name));
  std::replace(name.begin(), name.end(), '_', '-');
  for (const ServerTemplate& t : server_templates())
    if (t.name == name) return &t;
  return nullptr;
}

// Whether every word of a search is somewhere in what the template says of itself.
bool matches(const ServerTemplate& t, const std::vector<std::string>& words) {
  const std::string all =
      lower(t.name + " " + t.title + " " + t.about + " " + t.mod + " " + t.game);
  return std::all_of(words.begin(), words.end(), [&all](const std::string& w) {
    return all.find(lower(w)) != std::string::npos;
  });
}

// The caller's with the template's game named and its server's settings meant.
gc::Ctx of_game(const gc::Ctx& ctx, const ServerTemplate& t) {
  gc::Ctx one = ctx;
  one.flags["fs_basegame"] = t.game;
  one.side = gc::Side::server;
  one.located = false;
  one.locate_error.clear();
  return one;
}

const ge::server::ServerGame* game_of(const gc::Ctx& ctx) {
  return ctx.spec.server_game_of != nullptr ? ctx.spec.server_game_of(ctx) : ctx.spec.server_game;
}

std::string made_up() {
  constexpr std::string_view kLetters = "abcdefghjkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  std::array<uint8_t, 64> bytes{};
  std::string out;
  while (out.size() < 20) {
    ge::net::os_random_bytes(bytes.data(), bytes.size());
    for (const uint8_t b : bytes)
      if (b < 4 * kLetters.size() && out.size() < 20) out += kLetters[b % kLetters.size()];
  }
  return out;
}

std::string json_of(const ServerTemplate& t) {
  std::vector<std::string> sources, notes;
  for (const std::string& s : t.sources) sources.push_back(json_str(s));
  for (const std::string& n : t.notes) notes.push_back(json_str(n));
  return json_obj({{"name", json_str(t.name)},
                   {"title", json_str(t.title)},
                   {"about", json_str(t.about)},
                   {"game", json_str(t.game)},
                   {"mod", json_str(t.mod)},
                   {"get", json_str(t.get)},
                   {"sources", json_arr(sources)},
                   {"notes", json_arr(notes)}});
}

int cmd_templates(gc::Ctx& ctx) {
  const ServerTemplate* one = ctx.words.size() == 1 ? find_template(ctx.words[0]) : nullptr;
  if (one != nullptr) {
    std::string text = one->about + "\n";
    if (!one->mod.empty())
      text += "Mod: " + one->mod + "/ beside the game's folder. " + one->get + "\n";
    for (const std::string& n : one->notes) text += "Note: " + n + "\n";
    for (const std::string& s : one->sources) text += "From: " + s + "\n";
    return gc::answer(ctx, json_obj({{"template", json_of(*one)}, {"cfg", json_str(one->cfg)}}),
                      text + "\n" + one->cfg, one->name + ": " + one->title,
                      "secli host new " + one->name + " --dry-run");
  }
  std::vector<std::string> rows;
  std::string text, game;
  for (const ServerTemplate& t : server_templates()) {
    if (!matches(t, ctx.words)) continue;
    const std::string title = [&ctx, &t] {
      const gc::Ctx of = of_game(ctx, t);
      const ge::server::ServerGame* g = game_of(of);
      return g != nullptr ? std::string(g->title) : t.game;
    }();
    if (title != game) text += (text.empty() ? "" : "\n") + title + "\n";
    game = title;
    text += "  " + t.name + std::string(t.name.size() < 18 ? 18 - t.name.size() : 1, ' ') +
            t.title + "\n";
    rows.push_back(json_of(t));
  }
  if (rows.empty())
    return gc::refuse(ctx, 1, "no template is about all of those words",
                      "secli host templates lists every one");
  return gc::answer(
      ctx, json_obj({{"templates", json_arr(rows)}}), text,
      std::to_string(rows.size()) + (rows.size() == 1 ? " template" : " templates"),
      "secli host templates <name> shows one, secli host new <name> makes the server");
}

// Where the config goes: `--out`, or a name beside the game's server.cfg. Empty with `error`.
fs::path target_of(const gc::Ctx& ctx, const gc::Player& p, const ServerTemplate& t,
                   std::string& stem, std::string& error) {
  if (ctx.has("out")) {
    fs::path out = ctx.flag("out");
    stem = out.stem().string();
    return out;
  }
  stem = ctx.flag("as");
  if (stem.empty()) {
    stem = t.name;
    std::replace(stem.begin(), stem.end(), '-', '_');
  }
  if (stem.ends_with(".cfg")) stem.resize(stem.size() - 4);
  const bool plain = std::all_of(stem.begin(), stem.end(), [](char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '-';
  });
  if (stem.empty() || !plain) {
    error = "--as=" + ctx.flag("as") + " is no name for a config";
    return {};
  }
  return stem == "server" ? p.dir / "server.cfg" : p.dir / "servers" / (stem + ".cfg");
}

// What the flags and the words give, each by the setting's own name. False with the refusal made.
bool gather_values(gc::Ctx& ctx, const ServerTemplate& t, gc::Player& p, Values& out, int& exit) {
  Values asked;
  for (const Given& g : kGiven)
    if (ctx.has(g.flag)) asked.emplace_back(g.setting, ctx.flag(g.flag));
  for (size_t i = 1; i < ctx.words.size(); i++) {
    const size_t eq = ctx.words[i].find('=');
    if (eq == 0 || eq == std::string::npos) {
      exit = gc::refuse(ctx, 2, "'" + ctx.words[i] + "' gives no setting a value",
                        "write each as <setting>=<value>, such as timelimit=15");
      return false;
    }
    asked.emplace_back(ctx.words[i].substr(0, eq), ctx.words[i].substr(eq + 1));
  }
  for (auto& [name, value] : asked) {
    if (gc::secret_name(name)) {
      exit = gc::refuse(ctx, 2, name + " is a password, and a command line is seen by others",
                        "--rcon and --private make one up in the file; to use your own, change it "
                        "there");
      return false;
    }
    if (lists(t.mod_sets, name)) {
      exit = gc::refuse(ctx, 1, t.mod + " sets " + name + " itself when its mode starts",
                        "leave it out, or see secli host templates " + t.name);
      return false;
    }
    ge::console::Cvar* v = gc::named(p, name);
    if (v == nullptr && !lists(t.mod_settings, name) && t.mod.empty()) {
      exit = gc::refuse(ctx, 1, "a server of this game has no setting called " + name,
                        "secli settings search " + name + " --side=server --fs_basegame=" + t.game);
      return false;
    }
    out.emplace_back(v != nullptr ? v->name : name, value);
  }
  // The maps in turn start with the first of them.
  const auto has = [&out](const char* name) {
    return std::any_of(out.begin(), out.end(), [name](const auto& o) { return o.first == name; });
  };
  if (ctx.has("maps") && !has("sv_map")) {
    const std::string maps = trim(ctx.flag("maps"));
    out.emplace_back("sv_map", maps.substr(0, maps.find(' ')));
  }
  if (ctx.has("rcon")) out.emplace_back("rcon_password", made_up());
  if (ctx.has("private")) out.emplace_back("sv_password", made_up());
  return true;
}

// The first thing wrong in `cfg` that the mod's own settings do not explain ("": none).
std::string fault_in(const gc::Player& p, const ServerTemplate& t, const std::string& cfg,
                     std::vector<std::string>& mods_own) {
  for (const ge::console::CfgFinding& f : ge::console::check_cfg(*p.console, cfg)) {
    size_t at = 0;
    std::string line;
    for (int i = 0; i < f.line && next_line(cfg, at, line); i++) {
    }
    const std::string name = read_line(line).name;
    if (lists(t.mod_settings, name)) continue;
    if (!t.mod.empty() && p.console->cvars().find(name) == nullptr) {
      mods_own.push_back(name);
      continue;
    }
    return f.what;
  }
  return {};
}

std::string head_of(const ServerTemplate& t, const std::string& start) {
  std::string out = "// " + t.title + ": made by secli host new " + t.name + ".\n// " + t.about +
                    "\n// Start: " + start + "\n";
  if (!t.mod.empty()) out += "// It needs the mod " + t.mod + "/. " + t.get + "\n";
  return out + "\n";
}

std::string quoted(const std::string& s) { return "\"" + s + "\""; }

int cmd_new(gc::Ctx& ctx) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "no template is named", "secli host templates lists them");
  const ServerTemplate* t = find_template(ctx.words[0]);
  if (t == nullptr)
    return gc::refuse(ctx, 1, "no template is called '" + ctx.words[0] + "'",
                      "secli host templates lists them");
  gc::Ctx of = of_game(ctx, *t);
  gc::Player p;
  if (!gc::try_places(of)) return gc::refuse(ctx, 1, of.locate_error, "secli games find <folder>");
  if (!gc::load_side(of, p, false)) {
    ctx.out = of.out;
    return 1;
  }
  Values values;
  int exit = 0;
  if (!gather_values(ctx, *t, p, values, exit)) return exit;
  std::string cfg = t->cfg, error;
  if (!fill_template(cfg, values, error))
    return gc::refuse(ctx, 2, error, "give it a value a config line can hold");
  std::vector<std::string> mods_own;
  if (error = fault_in(p, *t, cfg, mods_own); !error.empty())
    return gc::refuse(ctx, 1, error, "correct that value; nothing was written");

  std::string stem;
  const fs::path file = target_of(ctx, p, *t, stem, error);
  if (file.empty())
    return gc::refuse(ctx, 2, error, "letters, digits, _ and - only, such as --as=friday");
  const bool port =
      !ctx.has("out") && !stem.empty() &&
      std::all_of(stem.begin(), stem.end(), [](char c) { return c >= '0' && c <= '9'; });
  const bool main_file = !ctx.has("out") && stem == "server";
  std::string start = "secli host --dedicated --fs_basegame=" + t->game;
  if (!t->mod.empty()) start += " --game=" + t->mod;
  if (port) start += " --port=" + stem;
  if (!port && !main_file) start += " --cfg=" + quoted(file.string());
  cfg = head_of(*t, start) + cfg;

  std::error_code ec;
  const bool there = fs::exists(file, ec);
  const bool secret = ctx.has("rcon") || ctx.has("private");
  std::string kept;
  if (!ctx.has("dry-run")) {
    if (there && !ctx.has("force"))
      return gc::refuse(ctx, 1, file.string() + " is there already",
                        "--as=<another name>, or --force to replace it (a backup is kept)");
    if (!gc::keep_backup(of, file, kept, error))
      return gc::refuse(ctx, 1, error, "name a file in a folder that can be written");
    if (file.has_parent_path()) fs::create_directories(file.parent_path(), ec);
    if (!ge::core::replace_file(
            file, cfg, &error,
            secret ? ge::core::FileGuard::kOwnerOnly : ge::core::FileGuard::kKeep))
      return gc::refuse(ctx, 1, error, "name a file in a folder that can be written");
  }

  const bool mod_there =
      t->mod.empty() || fs::is_directory(fs::path(of.places.install) / t->mod, ec) ||
      (!of.places.keep.empty() && fs::is_directory(fs::path(of.places.keep) / t->mod, ec));
  // A kind of play of its own for the servers that start as people come.
  std::string kind, scope;
  if (!port && !main_file && !ctx.has("out") && stem.find('-') == std::string::npos &&
      lower(stem) == stem) {
    kind = t->kind + "_" + stem;
    scope = "scope " + kind + " {\n  scale_port <port>\n" +
            (t->mod.empty() ? "" : "  scale_args \"--mod=" + t->mod + "\"\n") + "}\n";
  }
  std::string text = gc::shown_text(*p.console, cfg) + "\n";
  if (!mod_there) text += "Missing: the mod's folder " + t->mod + "/. " + t->get + "\n";
  for (const std::string& n : t->notes) text += "Note: " + n + "\n";
  for (const std::string& n : mods_own)
    text += "Note: " + n + " is no setting of the server's; only the mod can know it.\n";
  if (secret)
    text += "The passwords are made up and stand in the file, which is yours alone to read.\n";
  if (!scope.empty())
    text += "To start it only while people play: add " + kind +
            " to scale_games in scaling.cfg (secli scale init) and\n" + scope;
  std::vector<std::string> notes;
  notes.reserve(t->notes.size());
  for (const std::string& n : t->notes) notes.push_back(json_str(n));
  return gc::answer(
      ctx,
      json_obj({{"template", json_str(t->name)},
                {"cfg", json_str(file.string())},
                {"written", json_bool(!ctx.has("dry-run"))},
                {"replaced", json_bool(there && !ctx.has("dry-run"))},
                {"backup", json_str(kept)},
                {"start", json_str(start)},
                {"mod", json_str(t->mod)},
                {"mod_found", json_bool(mod_there)},
                {"get", json_str(t->get)},
                {"scale_kind", json_str(kind)},
                {"scale_scope", json_str(scope)},
                {"notes", json_arr(notes)}}),
      text, (ctx.has("dry-run") ? "nothing written; it would be " : "wrote ") + file.string(),
      ctx.has("dry-run") ? "the same line without --dry-run" : start);
}

}  // namespace

bool read_template(std::string_view text, ServerTemplate& out, std::string& error) {
  out = ServerTemplate{};
  size_t at = 0;
  std::string line;
  bool cut = false;
  while (!cut && next_line(text, at, line)) {
    if (trim(line).empty()) continue;
    if (cut = trim(line) == "---"; cut) break;
    const size_t colon = line.find(": ");
    const std::string key = line.substr(0, colon);
    const std::string value = colon == std::string::npos ? "" : trim(line.substr(colon + 2));
    std::string* one = key == "topic"          ? &out.name
                       : key == "title"        ? &out.title
                       : key == "about"        ? &out.about
                       : key == "game"         ? &out.game
                       : key == "kind"         ? &out.kind
                       : key == "mod"          ? &out.mod
                       : key == "get"          ? &out.get
                       : key == "mod-sets"     ? &out.mod_sets
                       : key == "mod-settings" ? &out.mod_settings
                                               : nullptr;
    if (value.empty() || (one == nullptr && key != "source" && key != "note")) {
      error = "the template's line '" + line + "' says nothing of it";
      return false;
    }
    if (one != nullptr)
      *one = value;
    else
      (key == "source" ? out.sources : out.notes).push_back(value);
  }
  for (const auto& [what, has] : {std::pair{"topic", !out.name.empty()},
                                  {"title", !out.title.empty()},
                                  {"about", !out.about.empty()},
                                  {"game", !out.game.empty()},
                                  {"kind", !out.kind.empty()},
                                  {"source", !out.sources.empty()},
                                  {"get", out.mod.empty() || !out.get.empty()},
                                  {"---", cut}})
    if (!has) {
      error = "the template " + out.name + " has no '" + what + "' line";
      return false;
    }
  out.cfg = at < text.size() ? std::string(text.substr(at)) : std::string();
  return true;
}

const std::vector<ServerTemplate>& server_templates() {
  static const std::vector<ServerTemplate> all = [] {
    std::vector<ServerTemplate> out;
    for (const std::string& text : gc::shooters_edge_templates()) {
      ServerTemplate t;
      std::string error;
      if (read_template(text, t, error)) out.push_back(std::move(t));
    }
    std::sort(out.begin(), out.end(), [](const ServerTemplate& a, const ServerTemplate& b) {
      return a.game != b.game ? a.game < b.game : a.name < b.name;
    });
    return out;
  }();
  return all;
}

bool fill_template(std::string& cfg, const Values& set, std::string& error) {
  std::string added;
  for (const auto& [name, value] : set) {
    if (value.find_first_of("\"\n\r$") != std::string::npos ||
        name.find_first_of("\"\n\r$; ") != std::string::npos) {
      error = "the value of " + name + " holds a quote, a dollar sign or a new line";
      return false;
    }
    std::string out, line;
    size_t at = 0;
    bool found = false;
    while (next_line(cfg, at, line)) {
      const CfgLine l = read_line(line);
      if (l.name == name) {
        found = true;
        const std::string comment =
            l.comment == std::string::npos ? "" : "  " + line.substr(l.comment);
        line.resize(l.value);
        line.append(quoted(value)).append(comment);
      }
      out.append(line).append("\n");
    }
    cfg = out;
    if (!found) added += name + " " + quoted(value) + "\n";
  }
  if (!added.empty()) cfg += "\n// Given when it was made:\n" + added;
  return true;
}

std::vector<gc::Command> template_commands() {
  return {{"host templates", "[name|words...]",
           "the ready servers by game, mod and mode (duel, 4on4, capture the flag...); a name "
           "alone: what it sets and where that comes from",
           "host templates ktx", "shooters_edge", cmd_templates},
          {"host new", "<template> [setting=value]...",
           "a server's config made from a template, what you leave out at the template's own "
           "values; nothing is started and no file is written over",
           "host new ktx-4on4 --name=\"Ann's league\" --map=dm3 --rcon", "shooters_edge", cmd_new}};
}

std::vector<gc::CommandFlags> template_command_flags() {
  gc::CommandFlags f{"host new", {}};
  for (const Given& g : kGiven) f.flags.push_back({g.flag, g.value, g.help});
  for (const gc::Flag& more : std::initializer_list<gc::Flag>{
           {"rcon", "", "make up an rcon password, in the file"},
           {"private", "", "make up a password to join, in the file"},
           {"as", "<name>",
            "the file's name beside the game's server.cfg: servers/<name>.cfg; server: server.cfg "
            "itself; a port: that port's own file (default the template's name)"},
           {"out", "<file>", "any other file"},
           {"dry-run", "", "show the config, write nothing"},
           {"force", "", "replace a file that is there (a backup is kept)"}})
    f.flags.push_back(more);
  return {f};
}

}  // namespace shooters_edge::cli
