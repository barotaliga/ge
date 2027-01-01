// The player's configs looked at (commands.hpp): which there are, what the game ends up with
// after its start and why, what would change if a config were loaded, and a setting found by what
// it does. Every answer about values comes from the game itself (config_ask.hpp).
//
// ge:summary The game CLI's config list, show and try, settings trace and settings search
// ge:keywords gamecli config-list config-show config-try settings-trace settings-search
// ge:keywords active-config effective-config what-if why-set search-settings
// ge:skill agent-interface console
// ge:test tests/gamecli_config_test.cpp
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "cli/game/commands.hpp"
#include "cli/game/config_ask.hpp"
#include "cli/game/player_config.hpp"
#include "cli/game/sides.hpp"
#include "console/cfg.hpp"
#include "console/cfg_tidy.hpp"
#include "core/json_write.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace con = ge::console;
using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;
using core::json_strs;

namespace {

std::string cli(const Ctx& ctx) { return ctx.spec.cli; }

std::string counted(size_t n, const std::string& one) {
  return std::to_string(n) + " " + one + (n == 1 ? "" : one.back() == 's' ? "es" : "s");
}

// The configs that were there, each oldest first; the ones only looked for left out.
std::vector<con::ReportRead> there(const con::Report& r) {
  std::vector<con::ReportRead> out;
  for (const con::ReportRead& x : r.reads)
    if (x.found && (x.name != "the command line" || x.sets != 0)) out.push_back(x);
  return out;
}

std::string read_json(const con::ReportRead& r) {
  return json_obj({{"name", json_str(r.name)},
                   {"path", json_str(r.path)},
                   {"from", json_str(r.from)},
                   {"settings", json_num(r.sets)}});
}
std::string read_text_line(const con::ReportRead& r) {
  return "  " + r.name + (r.path.empty() || r.path == r.name ? "" : "  " + r.path) + "  (" +
         counted(static_cast<size_t>(r.sets), "setting") +
         (r.from.empty() ? "" : ", run by " + r.from) + ")\n";
}

// Where a value comes from, in words.
std::string from_words(const con::ReportSetting& s) {
  if (s.why == "default") return "the default";
  if (s.why == "lock") return "held by " + s.from;
  if (s.why == "macro") return "set by the level of " + s.from;
  return s.from;
}

std::string changed_json(const con::ReportSetting& s) {
  return json_obj({{"name", json_str(s.name)},
                   {"value", json_str(s.value)},
                   {"default", json_str(s.fallback)},
                   {"why", json_str(s.why)},
                   {"from", json_str(s.from)},
                   {"no_effect", json_str(s.idle)},
                   {"help", json_str(s.help)}});
}
std::string changed_text(const con::ReportSetting& s) {
  return "  " + s.name + " \"" + s.value + "\"" +
         (s.changed ? "  (default \"" + s.fallback + "\")" : "") + "  " + from_words(s) +
         (s.idle.empty() ? "" : "  no effect: " + s.idle) + "\n";
}

std::string bind_name(const con::ReportBind& b) {
  return (b.mode == con::mode_name(con::BindMode::game) ? "" : b.mode + ": ") + b.key;
}
std::string bind_json(const con::ReportBind& b) {
  return json_obj({{"mode", json_str(b.mode)},
                   {"key", json_str(b.key)},
                   {"command", json_str(b.command)},
                   {"own", json_bool(b.own)}});
}
std::string bind_text(const con::ReportBind& b) {
  return "  " + bind_name(b) + (b.command.empty() ? "  nothing" : "  " + b.command) + "\n";
}
std::string problem_json(const con::ReportProblem& p) {
  return json_obj({{"file", json_str(p.file)},
                   {"line", json_num(p.line)},
                   {"what", json_str(p.what)},
                   {"next", json_str(p.next)}});
}
std::string problem_text(const con::ReportProblem& p) {
  return "  " + p.file + (p.line > 0 ? " line " + std::to_string(p.line) : "") + ": " + p.what +
         "\n";
}

std::string ran_json(const con::ReportRan& x) {
  return json_obj({{"name", json_str(x.name)},
                   {"text", json_str(x.text)},
                   {"file", json_str(x.file)},
                   {"line", json_num(x.line)}});
}
std::string ran_place(const con::ReportRan& x) {
  return x.file + (x.line > 0 ? " line " + std::to_string(x.line) : "");
}

// A command asked of `settings trace`: what it does, and the lines that ran it.
std::string command_json(const con::ReportCommand& c, const con::Report& r) {
  std::vector<std::string> ran;
  for (const con::ReportRan& x : r.ran)
    if (x.name == c.name) ran.push_back(ran_json(x));
  return json_obj({{"name", json_str(c.name)},
                   {"help", json_str(c.help)},
                   {"values", json_str(c.values)},
                   {"names", json_strs(c.names)},
                   {"ran", json_arr(ran)}});
}
std::string command_text(const con::ReportCommand& c, const con::Report& r) {
  std::string out = c.name + " is a command, not a setting: " + c.help + "\n", ran;
  for (const con::ReportRan& x : r.ran)
    if (x.name == c.name) ran += "  " + x.text + "  (" + ran_place(x) + ")\n";
  return out + (ran.empty() ? "  no config runs it\n" : ran);
}

// Lines under a heading, or nothing at all.
std::string under(const std::string& heading, const std::string& lines) {
  return lines.empty() ? "" : heading + "\n" + lines;
}

// `config show <name>`: what the file itself holds, and its mistakes.
int show_file(Ctx& ctx) {
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  const fs::path file = find_config(ctx, p, ctx.words[0]);
  std::string text;
  if (file.empty() || !read_text(file, text))
    return refuse(ctx, 1, "no config is called '" + ctx.words[0] + "'",
                  cli(ctx) + " config list" + side_flag(ctx) + " names them");
  std::vector<std::string> rows;
  std::string lines;
  for (const con::CfgFinding& f : con::check_cfg(*p.console, text)) {
    rows.push_back(json_obj({{"line", json_num(f.line)}, {"what", json_str(f.what)}}));
    lines += "  line " + std::to_string(f.line) + ": " + f.what + "\n";
  }
  return answer(
      ctx,
      json_obj({{"file", json_str(file.string())},
                {"read_at_start", json_bool(kept_by_the_game(ctx, file))},
                {"text", json_str(shown_text(*p.console, text))},
                {"mistakes", json_arr(rows)}}),
      shown_text(*p.console, text) + (text.empty() || text.back() == '\n' ? "" : "\n") +
          under("Mistakes in it:", lines),
      file.string(),
      cli(ctx) + " config try " + ctx.words[0] + side_flag(ctx) + " shows what it would change");
}

// What one loaded config asked for that the game does not use, and why.
struct Unused {
  std::string name, asked, value, why;
};
std::vector<Unused> unused_of(const Asked& a) {
  std::set<std::string> files;
  for (size_t k = a.now.reads.size(); k < a.then.reads.size(); ++k)
    files.insert(a.then.reads[k].name);
  std::vector<Unused> out;
  const auto same = [](const con::ReportSetting& s, const std::string& x, const std::string& y) {
    return x == y || (s.kind != "text" && !x.empty() && !y.empty() &&
                      std::strtod(x.c_str(), nullptr) == std::strtod(y.c_str(), nullptr));
  };
  for (const con::ReportSetting& s : a.then.settings) {
    const con::ReportSet* last = nullptr;
    for (const con::ReportSet& x : s.sets)
      if (files.contains(x.file) && (x.scope.empty() || x.scope == a.then.game)) last = &x;
    if (last == nullptr) continue;
    // What it asks for is so already, with or without it.
    const con::ReportSetting* had = a.now.find(s.name);
    if (had != nullptr && same(s, had->value, last->value) && same(s, s.value, last->value))
      continue;
    std::string why;
    if (!last->refused.empty())
      why = last->refused;
    else if (!s.waiting.empty())
      why = "it waits for a restart of the picture or the map";
    else if (!last->in_force)
      why = "the value in use is from: " + from_words(s);
    else if (!s.idle.empty())
      why = s.idle;
    else if (s.kind != "text" && last->left != last->value &&
             std::strtod(last->left.c_str(), nullptr) != std::strtod(last->value.c_str(), nullptr))
      why = "it takes " + s.range + ", so it is " + last->left;
    if (!why.empty()) out.push_back({s.name, last->value, s.value, why});
  }
  return out;
}

using BindKey = std::pair<std::string, std::string>;
std::map<BindKey, std::string> binds_by_key(const con::Report& r) {
  std::map<BindKey, std::string> out;
  for (const con::ReportBind& b : r.binds)
    if (!b.command.empty()) out[{b.mode, b.key}] = b.command;
  return out;
}
std::map<std::string, std::string> aliases_by_name(const con::Report& r) {
  std::map<std::string, std::string> out;
  for (const con::ReportAlias& a : r.aliases) out[a.name] = a.body;
  return out;
}

// The keys of `a` and `b` whose text differs: each with its text in both ("" where missing).
template <class K>
std::vector<std::pair<K, std::pair<std::string, std::string>>> differing(
    const std::map<K, std::string>& a, const std::map<K, std::string>& b) {
  std::vector<std::pair<K, std::pair<std::string, std::string>>> out;
  for (const auto& [k, v] : a)
    if (const auto it = b.find(k); it == b.end() || it->second != v)
      out.push_back({k, {v, it == b.end() ? "" : it->second}});
  for (const auto& [k, v] : b)
    if (!a.contains(k)) out.push_back({k, {"", v}});
  return out;
}

std::string was_now(const std::string& name, const std::string& was, const std::string& now) {
  return json_obj({{"name", json_str(name)}, {"now", json_str(was)}, {"then", json_str(now)}});
}
std::string in_words(const std::string& s) { return s.empty() ? "nothing" : s; }

// Whether every config a `cfg_load` line named was found: loading one reads at least one more.
bool loaded(const Asked& a) { return a.then.reads.size() > a.now.reads.size(); }

// A word found in a setting, the better the lower: in its name, its other names, its help, its
// values; 9 nowhere.
int where_found(const Setting& s, const std::string& w) {
  if (s.name == w) return 0;
  if (s.name.find(w) != std::string::npos) return 1;
  for (const std::string& n : s.names)
    if (n.find(w) != std::string::npos) return 2;
  if (con::lower(s.help).find(w) != std::string::npos) return 3;
  if (con::lower(s.values).find(w) != std::string::npos) return 4;
  return 9;
}

}  // namespace

int cmd_config_list(Ctx& ctx) {
  Asked a;
  if (const int rc = ask_game(ctx, {}, false, a); rc != 0) return rc;
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  std::vector<std::string> start, others, absent;
  std::string start_text, other_text, absent_text;
  std::set<std::string> read;
  for (const con::ReportRead& r : there(a.now)) {
    start.push_back(read_json(r));
    start_text += read_text_line(r);
    if (!r.path.empty()) read.insert(fs::path(r.path).lexically_normal().string());
  }
  std::error_code ec;
  const auto is_read = [&](const fs::path& f) {
    return read.contains(fs::absolute(f, ec).lexically_normal().string());
  };
  std::vector<fs::path> may;
  for (size_t k = p.written; k < p.files.size(); ++k) may.push_back(p.files[k].path);
  if (ctx.side == Side::client) may.push_back(p.dir / con::kAutoexecFile);
  for (const fs::path& f : may) {
    if (fs::exists(f, ec) || is_read(f)) continue;
    absent.push_back(f.string());
    absent_text += "  " + f.string() + "\n";
  }
  // What the game itself looked for in vain: a path, or a name where it knows none.
  for (const con::ReportRead& r : a.now.reads) {
    if (r.found) continue;
    const std::string what = r.path.empty() ? r.name : fs::path(r.path).string();
    const bool known =
        std::any_of(a.now.reads.begin(), a.now.reads.end(),
                    [&](const con::ReportRead& x) { return x.found && x.name == r.name; }) ||
        std::any_of(absent.begin(), absent.end(), [&](const std::string& x) {
          return x == what || fs::path(x).filename() == fs::path(r.name).filename();
        });
    if (known) continue;
    absent.push_back(what);
    absent_text += "  " + what + (r.from.empty() ? "" : "  (asked for by " + r.from + ")") + "\n";
  }
  for (const fs::path& dir : config_folders(ctx)) {
    std::vector<fs::path> here;
    for (const auto& e : fs::directory_iterator(dir, ec))
      if (e.path().extension() == ".cfg" && !is_read(e.path())) here.push_back(e.path());
    std::sort(here.begin(), here.end());
    for (const fs::path& f : here) {
      others.push_back(
          json_obj({{"name", json_str(f.stem().string())}, {"path", json_str(f.string())}}));
      other_text += "  " + f.stem().string() + "  " + f.string() + "\n";
    }
  }
  return answer(
      ctx,
      json_obj({{"read_at_start", json_arr(start)},
                {"others", json_arr(others)},
                {"not_there", json_strs(absent)},
                {"running", json_bool(game_runs(ctx))},
                {"from_game", json_bool(a.from_game)},
                {"note", json_str(a.note)}}),
      under("Read when " + std::string(side_reader(ctx)) +
                " starts, in this order (a later one wins):",
            start_text) +
          under(ctx.side == Side::client
                    ? "Not read at the start (`cfg_load <name>` in the console loads one):"
                    : "Not read at the start:",
                other_text) +
          under("Also read at the start, but not there:", absent_text) +
          (a.note.empty() ? "" : "(" + a.note + ")\n"),
      std::to_string(start.size()) + " read at the start, " + counted(others.size(), "other"),
      others.empty()
          ? ""
          : cli(ctx) + " config try <name>" + side_flag(ctx) + " shows what one would change");
}

int cmd_config_show(Ctx& ctx) {
  if (!ctx.words.empty()) return show_file(ctx);
  Asked a;
  if (const int rc = ask_game(ctx, {}, false, a); rc != 0) return rc;
  std::vector<std::string> settings, binds, aliases, reads, problems;
  std::string s_text, b_text, a_text, r_text, p_text;
  for (const con::ReportSetting& s : a.now.settings) {
    if (!s.changed && !ctx.has("all")) continue;
    settings.push_back(changed_json(s));
    s_text += changed_text(s);
  }
  for (const con::ReportBind& b : a.now.binds) {
    if (!b.own && !ctx.has("all")) continue;
    binds.push_back(bind_json(b));
    b_text += bind_text(b);
  }
  for (const con::ReportAlias& x : a.now.aliases) {
    aliases.push_back(json_obj({{"name", json_str(x.name)}, {"body", json_str(x.body)}}));
    a_text += "  " + x.name + "  " + x.body + "\n";
  }
  for (const con::ReportRead& r : there(a.now)) {
    reads.push_back(read_json(r));
    r_text += read_text_line(r);
  }
  for (const con::ReportProblem& x : a.now.problems) {
    problems.push_back(problem_json(x));
    p_text += problem_text(x);
  }
  const std::string what = ctx.has("all") ? "" : " off their defaults";
  return answer(
      ctx,
      json_obj({{"settings", json_arr(settings)},
                {"binds", json_arr(binds)},
                {"aliases", json_arr(aliases)},
                {"read", json_arr(reads)},
                {"problems", json_arr(problems)},
                {"from_game", json_bool(a.from_game)},
                {"note", json_str(a.note)}}),
      under("Settings" + what + ":", s_text) +
          under(ctx.has("all") ? "Keys:" : "Keys that differ from the game's own:", b_text) +
          under("Aliases:", a_text) + under("Read at the start, in order:", r_text) +
          under("Lines " + std::string(side_reader(ctx)) + " could not use:", p_text) +
          (a.note.empty() ? "" : "(" + a.note + ")\n"),
      std::to_string(settings.size()) + " settings" + what + ", " + std::to_string(binds.size()) +
          " keys",
      cli(ctx) + " settings trace <name>" + side_flag(ctx) + " shows everything that set one");
}

int cmd_config_try(Ctx& ctx) {
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "config try takes one config", cli(ctx) + " config try duel");
  const std::string& name = ctx.words[0];
  Player p;
  if (!load_player(ctx, p, false)) return 1;
  Asked a;
  const std::string load = "cfg_load " + quoted(name_to_load(ctx, p, name));
  if (const int rc = ask_game(ctx, {load}, false, a); rc != 0) return rc;
  if (!loaded(a))
    return refuse(ctx, 1, "no config is called '" + name + "'",
                  cli(ctx) + " config list" + side_flag(ctx) + " names them");
  std::vector<std::string> settings, unused, binds, aliases, problems, commands;
  std::string s_text, u_text, b_text, a_text, p_text, c_text;
  std::map<std::string, const con::ReportSetting*> before;
  for (const con::ReportSetting& s : a.now.settings) before[s.name] = &s;
  for (const con::ReportSetting& s : a.then.settings) {
    const auto it = before.find(s.name);
    const std::string was = it == before.end() ? "" : it->second->value;
    if (was == s.value) continue;
    settings.push_back(json_obj({{"name", json_str(s.name)},
                                 {"now", json_str(was)},
                                 {"then", json_str(s.value)},
                                 {"from", json_str(from_words(s))},
                                 {"no_effect", json_str(s.idle)},
                                 {"help", json_str(s.help)}}));
    s_text += "  " + s.name + " \"" + was + "\" -> \"" + s.value + "\"  " + from_words(s) + "\n";
  }
  for (const Unused& u : unused_of(a)) {
    unused.push_back(json_obj({{"name", json_str(u.name)},
                               {"asked", json_str(u.asked)},
                               {"value", json_str(u.value)},
                               {"why", json_str(u.why)}}));
    u_text += "  " + u.name + " \"" + u.asked + "\": " + u.why + "\n";
  }
  for (const auto& [key, text] : differing(binds_by_key(a.now), binds_by_key(a.then))) {
    const std::string k = bind_name({key.first, key.second, "", false});
    binds.push_back(was_now(k, text.first, text.second));
    b_text += "  " + k + "  " + in_words(text.first) + " -> " + in_words(text.second) + "\n";
  }
  for (const auto& [k, text] : differing(aliases_by_name(a.now), aliases_by_name(a.then))) {
    aliases.push_back(was_now(k, text.first, text.second));
    a_text += "  " + k + "  " + in_words(text.first) + " -> " + in_words(text.second) + "\n";
  }
  for (size_t k = a.now.problems.size(); k < a.then.problems.size(); ++k) {
    problems.push_back(problem_json(a.then.problems[k]));
    p_text += problem_text(a.then.problems[k]);
  }
  for (size_t k = a.now.ran.size(); k < a.then.ran.size(); ++k) {
    commands.push_back(ran_json(a.then.ran[k]));
    c_text += "  " + a.then.ran[k].text + "  (" + ran_place(a.then.ran[k]) + ")\n";
  }
  return answer(
      ctx,
      json_obj({{"settings", json_arr(settings)},
                {"asked_but_not_used", json_arr(unused)},
                {"binds", json_arr(binds)},
                {"aliases", json_arr(aliases)},
                {"commands", json_arr(commands)},
                {"problems", json_arr(problems)},
                {"from_game", json_bool(a.from_game)},
                {"note", json_str(a.note)}}),
      under("Settings that would change:", s_text) +
          under("Asked for, but without effect:", u_text) +
          under("Keys that would change:", b_text) + under("Aliases that would change:", a_text) +
          under("Commands it runs:", c_text) +
          under("Lines " + std::string(side_reader(ctx)) + " could not use:", p_text) +
          (a.note.empty() ? "" : "(" + a.note + ")\n"),
      settings.empty() && binds.empty() && aliases.empty() && commands.empty()
          ? "nothing would change"
          : counted(settings.size(), "setting") + ", " + counted(binds.size(), "key") + " and " +
                counted(aliases.size(), "alias") + " would change" +
                (commands.empty() ? "" : ", " + counted(commands.size(), "command") + " run") +
                "; nothing was saved",
      ctx.side == Side::client ? cli(ctx) + " config use " + name + " makes it the player's config"
                               : "");
}

int cmd_settings_trace(Ctx& ctx) {
  if (ctx.words.empty())
    return refuse(ctx, 2, "settings trace takes a setting's name (or several)",
                  cli(ctx) + " settings trace fov");
  std::vector<std::string> lines;
  const std::string with = ctx.flag("with");
  if (!with.empty()) {
    Player p;
    if (!load_player(ctx, p, false)) return 1;
    lines.push_back("cfg_load " + quoted(name_to_load(ctx, p, with)));
  }
  Asked a;
  if (const int rc = ask_game(ctx, lines, false, a); rc != 0) return rc;
  if (!with.empty() && !loaded(a))
    return refuse(ctx, 1, "no config is called '" + with + "'",
                  cli(ctx) + " config list" + side_flag(ctx) + " names them");
  const con::Report& r = with.empty() ? a.now : a.then;
  std::vector<std::string> rows, commands;
  std::string text;
  for (const std::string& name : ctx.words) {
    const con::ReportSetting* s = r.find(name);
    if (const con::ReportCommand* c = s == nullptr ? r.find_command(name) : nullptr; c != nullptr) {
      commands.push_back(command_json(*c, r));
      text += command_text(*c, r);
      continue;
    }
    if (s == nullptr) {
      std::error_code ec;
      return refuse_unknown(ctx, name, "",
                            a.from_game || ctx.side != Side::client ||
                                fs::exists(fs::path(ctx.places.settings) / con::kCatalogFile, ec));
    }
    rows.push_back(con::setting_json(*s));
    text += s->name + ": " + s->help + "\n";
    for (const std::string& l : s->trace) text += l + "\n";
  }
  std::string files;
  for (const con::ReportRead& x : there(r)) files += read_text_line(x);
  std::vector<std::string> reads;
  for (const con::ReportRead& x : there(r)) reads.push_back(read_json(x));
  return answer(
      ctx,
      json_obj({{"settings", json_arr(rows)},
                {"commands", json_arr(commands)},
                {"read", json_arr(reads)},
                {"from_game", json_bool(a.from_game)},
                {"note", json_str(a.note)}}),
      text + under("Configs read, in order:", files) + (a.note.empty() ? "" : "(" + a.note + ")\n"),
      "", "");
}

int cmd_settings_search(Ctx& ctx) {
  if (ctx.words.empty())
    return refuse(ctx, 2, "settings search takes the words to look for",
                  cli(ctx) + " settings search field of view");
  std::vector<Setting> all;
  std::string note;
  if (!gather(ctx, all, note)) return 1;
  struct Hit {
    int missing, sum;
    const Setting* s;
  };
  std::vector<Hit> hits, aside;  // on the side asked for, and on the others
  for (const Setting& s : all) {
    Hit h{0, 0, &s};
    for (const std::string& w : ctx.words) {
      const int at = where_found(s, con::lower(w));
      if (at == 9) ++h.missing;
      h.sum += at;
    }
    if (h.missing < static_cast<int>(ctx.words.size()))
      (on_side(s, ctx.side) ? hits : aside).push_back(h);
  }
  // Those with every word first; the rest only when none has.
  const auto is_command = [](const Hit& h) { return h.s->kind == kCommandKind; };
  std::stable_sort(hits.begin(), hits.end(), [&](const Hit& a, const Hit& b) {
    return std::tuple(a.missing, a.sum, is_command(a)) <
           std::tuple(b.missing, b.sum, is_command(b));
  });
  const auto lacks = [](const Hit& h) { return h.missing != 0; };
  const bool all_words = !hits.empty() && hits[0].missing == 0;
  if (all_words) std::erase_if(hits, lacks);
  std::erase_if(aside, lacks);
  const size_t found = hits.size();
  const auto commands = static_cast<size_t>(std::count_if(hits.begin(), hits.end(), is_command));
  const size_t most = static_cast<size_t>(std::max(1, std::atoi(ctx.flag("most", "25").c_str())));
  if (hits.size() > most) hits.resize(most);
  std::vector<std::string> rows;
  std::string text;
  for (const Hit& h : hits) {
    rows.push_back(found_json(ctx, *h.s));
    text += found_text(ctx, *h.s);
  }
  std::string words;
  for (const std::string& w : ctx.words) words += " " + w;
  std::string next = found == 0 ? "try one other word for it, or " + cli(ctx) + " settings list"
                     : hits[0].s->kind == "flag" ? "give it where the program is started"
                     : is_command(hits[0])
                         ? "type it in the console, bind it to a key or put it in a config"
                         : cli(ctx) + " settings trace " + hits[0].s->name + side_flag(ctx) +
                               " shows its value and what set it";
  if (ctx.side == Side::all && found != 0)
    next = "--side=<client|server|tv|proxy|hub|forward> on any command takes one side";
  if (!aside.empty() && !all_words) next = cli(ctx) + " settings search" + words + " --side=all";
  return answer(
      ctx,
      json_obj({{"settings", json_arr(rows)},
                {"found", json_num(static_cast<long long>(found))},
                {"every_word", json_bool(all_words)},
                {"on_other_sides", json_num(static_cast<long long>(aside.size()))},
                {"note", json_str(note)}}),
      text + (note.empty() ? "" : "(" + note + ")\n"),
      (commands == found && found != 0 ? "" : counted(found - commands, "setting")) +
          (commands == 0 ? "" : (commands == found ? "" : " and ") + counted(commands, "command")) +
          (found > hits.size() ? ", the nearest " + std::to_string(hits.size()) + " shown" : "") +
          (all_words || found == 0 ? "" : " with some of the words") +
          (aside.empty() ? ""
                         : "; " + std::to_string(aside.size()) +
                               " more that the player's own game has no use for (--side=all)"),
      next);
}

}  // namespace ge::gamecli
