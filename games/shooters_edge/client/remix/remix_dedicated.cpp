// Classic remix on a dedicated server: the cr_ rules, the installs, the remix opened (see the
// header).
//
// ge:summary Classic remix on a dedicated server: the cr_ rules, the games' installs, the remix
// ge:keywords remix dedicated-server sesv fs_basedir fs_basegame open_server_remix
// ge:skill shooter enhance
// ge:test tests/shooters_edge_remix_dedicated_test.cpp
#include "shooters_edge/client/remix/remix_dedicated.hpp"

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "console/cvar.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/remix/remix_borrowed.hpp"
#include "shooters_edge/client/remix/remix_live.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {

namespace {

namespace gs = ge::server;

// The window's cr_ settings, bound once: their words and defaults are the rules'.
struct Bound {
  ge::console::Cvars cvars{true};
  RemixSettings s;
  Bound() { bind_remix(cvars, &s); }
};

const Bound& bound() {
  static const Bound b;
  return b;
}

std::string whose(const ge::classic::content::Profile* p, std::string_view id) {
  return p != nullptr ? std::string(p->what) : std::string(id);
}

}  // namespace

std::span<const gs::GameRule> remix_rules() {
  static const std::vector<gs::GameRule> rules = [] {
    std::vector<gs::GameRule> out;
    for (const ge::console::Cvar* v : bound().cvars.sorted()) {
      // The player's own: the menu is drawn before a server, the crosshair as the player likes.
      if (v->name == "cr_menu" || v->name == "cr_crosshair") continue;
      out.push_back({v->name.c_str(), v->help.c_str(),
                     v->fallback.empty() ? nullptr : v->fallback.c_str(), v->values.c_str(),
                     false});  // told by `remix_info_lines`, only while the remix is on
    }
    // The game served and each game's install (client/content/installs.hpp), the other's read by
    // remix.
    static const BaseGame base;
    static std::vector<std::string> names, helps;
    names.emplace_back(kBaseGame);
    helps.emplace_back("The game the server serves, given on its command line.");
    for (const auto& [id, dir] : base.dirs) {
      const ge::classic::content::Profile* p = ge::classic::content::find_profile(id);
      // A game no server serves or remixes yet, but the one whose bots join others (cr_bots).
      RemixState on;
      on.on = true;
      const bool lends_bots = p != nullptr && voice_game(id, on, "") == id;
      // A game whose module lends its things to another's rules (cr_items) is read for them.
      const bool lends_things = server::lent_things(id) != nullptr;
      if (p != nullptr && !remixes(*p) && !lends_bots && !lends_things) continue;
      names.push_back(basedir_setting(id));
      helps.push_back(lends_bots ? "The folder " + whose(p, id) +
                                       " is installed in, read for its bots while cr_bots names "
                                       "it."
                                 : "The folder " + whose(p, id) +
                                       " is installed in: served from there when the command "
                                       "line names no root, and read by classic remix while the "
                                       "other game is served.");
    }
    out.push_back({names[0].c_str(), helps[0].c_str(), nullptr,
                   "\"\" or q1: Quake (the default); q2: Quake II", false});
    for (size_t i = 1; i < names.size(); i++)
      out.push_back({names[i].c_str(), helps[i].c_str(), nullptr,
                     "\"\": none (the default); FOLDER: that install", false});
    return out;
  }();
  return rules;
}

std::vector<std::pair<std::string, std::string>> hosted_remix(const ge::console::Cvars& window,
                                                              std::string_view played,
                                                              std::span<const KnownGame> games) {
  std::vector<std::pair<std::string, std::string>> out;
  for (const gs::GameRule& rule : remix_rules())
    if (const ge::console::Cvar* v = window.find(rule.name);
        v != nullptr && std::string_view(rule.name).starts_with("cr_"))
      out.emplace_back(rule.name, v->value);
  for (const KnownGame& g : games)
    if (g.id != played && !g.basedir.empty() && is_remix_rule(basedir_setting(g.id)))
      out.emplace_back(basedir_setting(g.id), g.basedir);
  return out;
}

bool is_remix_rule(std::string_view rule) {
  for (const gs::GameRule& r : remix_rules())
    if (rule == r.name) return true;
  return false;
}

RemixSettings remix_of_rules(const std::map<std::string, std::string>& rules) {
  ge::console::Cvars cvars{true};
  RemixSettings s;
  bind_remix(cvars, &s);
  for (const auto& [rule, value] : rules)
    if (!value.empty() && cvars.find(rule) != nullptr)
      cvars.set(rule, value, ge::console::Source::local);
  s.menu.clear();
  s.crosshair.clear();
  return s;
}

namespace {

// The remix opened as the settings `s` ask, the installs those `rules` name.
std::string open_as(RemixFiles& r, const RemixSettings& s,
                    const std::map<std::string, std::string>& rules, std::string_view played,
                    const std::string& root, const std::string& game, bool mod_rules) {
  r.balance = s.balance;
  std::string why;
  const auto off = [&](std::string line) {
    open_remix(r, RemixState{}, played, root, game, why);
    r.mod_rules = mod_rules;
    remix_dress(r, s, played);  // ours (`cr_items se`) needs no other game
    return line;
  };
  if (!s.enabled) return off("");
  const ge::classic::content::Profile* mine = ge::classic::content::find_profile(played);
  // The other game: the first whose install is set and is not the one served, a game whose
  // matches are its own server's only when no other is; the rest play their maps too.
  const ge::classic::content::Profile* other = nullptr;
  std::string other_at, other_base;
  std::vector<std::pair<const ge::classic::content::Profile*, std::string>> more;
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles) {
    const auto at = rules.find(basedir_setting(p.id));
    if (p.id == played || at == rules.end() || at->second.empty()) continue;
    if (other == nullptr || (!remixes(*other) && remixes(p))) {
      if (other != nullptr) more.emplace_back(other, other_at);
      other_at = at->second;
      other = &p;
    } else {
      more.emplace_back(&p, at->second);
    }
  }
  if (other == nullptr && !asks_others(s)) {
    off("");
    return worn_line(r);
  }
  if (other == nullptr)
    return off(
        "Classic remix stays off: the server needs the other classic game's install. Set its "
        "fs_basedir setting to its folder.");
  const std::string setting = basedir_setting(other->id);
  if (!check_game_folder(other_at, &other_base, &why, *other))
    return off("Classic remix stays off: " + setting + " " + other_at + " holds no " +
               whose(other, other->id) + ". " + why);
  if (mine == nullptr || edition_of(root, *mine) != Edition::full)
    return off("Classic remix stays off: it needs the full game, and " + whose(mine, played) +
               " here is not. Serve its full game's files.");
  if (edition_of(other_base, *other) != Edition::full)
    return off("Classic remix stays off: it needs the full game, and the " +
               whose(other, other->id) + " at " + setting + " is not.");
  RemixState st;
  st.on = true;
  st.other = std::string(other->id);
  st.other_basedir = other_base;
  st.expansions = s.expansions;
  for (const auto& [p, at] : more) {  // a further game that is not there or not whole plays none
    KnownGame g{std::string(p->id), "", Edition::full};
    if (check_game_folder(at, &g.basedir, &why, *p) && edition_of(g.basedir, *p) == Edition::full)
      st.more.push_back(std::move(g));
  }
  std::vector<KnownGame> there = st.more;
  there.push_back({st.other, st.other_basedir, Edition::full});
  there.push_back({std::string(played), root, Edition::full});
  st.flag_basedir = flag_install(s, there, st.why);
  if (!open_remix(r, st, played, root, game, why)) return off(why);
  r.mod_rules = mod_rules;
  remix_dress(r, s, played);
  const std::string missing = missing_games_line(s, st, played, MissingFor::server);
  return remix_on_line(st) + (st.why.empty() ? "" : " " + st.why) +
         (missing.empty() ? "" : " " + missing);
}

// The cr_ rules and the installs of `rules`, those left empty dropped.
std::map<std::string, std::string> remix_part(const std::map<std::string, std::string>& rules) {
  std::map<std::string, std::string> out;
  for (const auto& [rule, value] : rules)
    if (!value.empty() && is_remix_rule(rule)) out.emplace(rule, value);
  return out;
}

// The other games' installs `rules` name, `played`'s own left out.
std::vector<std::string> installs_of(const std::map<std::string, std::string>& rules,
                                     std::string_view played) {
  std::vector<std::string> out;
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    if (const auto at = rules.find(basedir_setting(p.id)); p.id != played && at != rules.end())
      out.push_back(at->first + " " + at->second);
  return out;
}

// The settings a running server's `rules` ask for: the bots stay those it began with.
RemixSettings settings_now(const RunningRemix& s, const std::map<std::string, std::string>& rules) {
  RemixSettings now = remix_of_rules(rules);
  if (s.began) now.bots = s.bots;
  return now;
}

}  // namespace

std::string open_server_remix(RemixFiles& r, const std::map<std::string, std::string>& rules,
                              std::string_view played, const std::string& root,
                              const std::string& game, bool mod_rules) {
  return open_as(r, remix_of_rules(rules), rules, played, root, game, mod_rules);
}

std::string remix_map_starts(RemixFiles& r, RunningRemix& s,
                             const std::map<std::string, std::string>& rules) {
  s.seen = settings_now(s, rules);
  if (!std::exchange(s.began, true)) s.bots = s.seen.bots;
  std::map<std::string, std::string> now = remix_part(rules);
  std::string line;
  if (s.taken != s.seen || s.opened != now) {
    const bool was_on = r.state.on;
    if (was_on && s.seen.enabled && s.seen.expansions == r.state.expansions &&
        installs_of(s.opened, s.played) == installs_of(now, s.played)) {
      r.balance = s.seen.balance;  // the same files: only what is worn moved
      remix_dress(r, s.seen, s.played);
      if (s.taken != s.seen)
        line = missing_games_line(s.seen, r.state, s.played, MissingFor::server);
    } else {
      line = open_as(r, s.seen, rules, s.played, s.root, s.game, s.mod_rules);
      if (line.empty() && was_on) line = "Classic remix is off.";
    }
  }
  s.opened = std::move(now);
  s.installs_said = false;
  s.taken = s.seen;
  return line;
}

std::vector<std::string> remix_lines_now(const RemixFiles& r, RunningRemix& s,
                                         const std::map<std::string, std::string>& rules,
                                         const ge::console::Cvars& cvars) {
  std::vector<std::string> own;
  for (const auto& [rule, value] : rules)
    if (!value.empty() && !is_remix_rule(rule)) own.emplace_back(rule).append(" ").append(value);
  std::vector<std::string> has = server_remix_lines(r);
  const auto value_of = [&](const std::string& name) {
    if (const auto kept = s.before.find(name); kept != s.before.end()) return kept->second;
    const ge::console::Cvar* v = cvars.find(name);
    return v != nullptr ? v->fallback : std::string();
  };
  std::vector<std::string> lines = changed_lines(s.on, has, own, value_of);
  for (const std::string& name : settings_first_set(s.on, has))  // what they had, to go back to
    if (const ge::console::Cvar* v = cvars.find(name); v != nullptr) s.before[name] = v->value;
  s.on = std::move(has);
  return lines;
}

std::vector<std::string> remix_rules_moved(RemixFiles& r, RunningRemix& s,
                                           const std::map<std::string, std::string>& rules,
                                           const ge::console::Cvars& cvars,
                                           std::vector<std::string>& said) {
  const RemixSettings now = settings_now(s, rules);
  const std::map<std::string, std::string> part = remix_part(rules);
  const bool installs = installs_of(s.opened, s.played) != installs_of(part, s.played);
  if (now == s.seen && !installs) return {};
  const RemixSettings asked = live_remix(s.taken, now);
  // Turned on now, or off for want of an install that has come: opened. While it is on, the map
  // played holds the other game's files as they were opened.
  if (!r.state.on && now.enabled) {
    if (std::string line = open_as(r, asked, rules, s.played, s.root, s.game, s.mod_rules);
        !line.empty())
      said.push_back(std::move(line));
    s.opened = part;
  } else if (r.state.on) {
    remix_dress(r, asked, s.played);
    if (std::string missing = missing_games_line(now, r.state, s.played, MissingFor::server);
        !missing.empty() && now != s.seen)
      said.push_back(std::move(missing));
    if (installs && !std::exchange(s.installs_said, true))
      said.emplace_back("The other games' folders are read again on the next map.");
  }
  if (r.state.on)
    if (std::string waits = remix_waits_line(s.taken, s.seen, now); !waits.empty())
      said.push_back(std::move(waits));
  s.seen = now;
  return remix_lines_now(r, s, rules, cvars);
}

std::string remix_install(const std::map<std::string, std::string>& rules, std::string_view id) {
  if (id.empty()) return "";
  const auto at = rules.find(basedir_setting(id));
  return at == rules.end() ? "" : resolve_basedir(at->second, "");
}

std::vector<std::string> server_remix_lines(const RemixFiles& r) {
  std::vector<std::string> out;
  if (!r.state.on && r.ours == nullptr) return out;
  if (!r.mod_rules)
    out = worn_lines(r, {});
  else if (r.physics != nullptr)  // `cr_over_mods` (remix_dress): the physics over the mod's own
    for (const std::string_view line : r.physics->lines) out.emplace_back(line);
  for (std::string& line : remix_info_lines(r)) out.push_back(std::move(line));
  return out;
}

}  // namespace shooters_edge::client
