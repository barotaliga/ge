// Classic remix changed while a map is played: which settings apply at once, the line for those
// that wait, and the running server's lines brought up to date (see the header).
//
// ge:summary Classic remix changed during a map: the live parts, the waiting line, the lines given
// ge:keywords remix live_remix remix_waits_line changed_lines listen_remix mid-map live-settings
// ge:skill shooter enhance
// ge:test tests/shooters_edge_remix_live_test.cpp
#include "shooters_edge/client/remix/remix_live.hpp"

#include <algorithm>
#include <utility>

#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix_names.hpp"

namespace shooters_edge::client {

namespace {

// A setting that waits for the next map: its name and its value as text ("" while the remix is
// off, as each game's own).
struct Waiting {
  std::string_view name;
  std::string value;
};

std::vector<Waiting> waiting_parts(const RemixSettings& s) {
  const profiles::RemixBalance balance = s.enabled ? s.balance : profiles::RemixBalance{};
  return {{"cr_items", s.enabled ? s.items : ""},
          {"cr_monsters", s.enabled ? s.monsters : ""},
          {"cr_monsters_match", s.monsters_match || !s.enabled ? "1" : "0"},
          {"cr_player_collision", s.enabled ? s.collision : ""},
          {"cr_bots", s.enabled ? s.bots : ""},
          {"cr_grapple", s.enabled ? s.grapple : ""},
          {"cr_techs", s.enabled ? s.techs : ""},
          {"cr_expansions", s.expansions || !s.enabled ? "1" : "0"},
          {"cr_items_strong_min", std::to_string(balance.strong_min)},
          {"cr_items_strong_share", std::to_string(balance.strong_share)},
          {"cr_items_strong_same", std::to_string(balance.strong_same)},
          {"cr_items_weak_same", std::to_string(balance.weak_same)},
          {"cr_items_pool_radius", std::to_string(balance.pool_radius)}};
}

// A server line's setting: `set NAME VALUE` and `NAME VALUE` the same name, `serverinfo KEY VALUE`
// its own, and `localinfo KEY VALUE` (a thing's name, client/remix/remix_names.hpp) its own too.
struct Line {
  std::string name;
  bool info = false;
  bool local = false;
  bool operator==(const Line&) const = default;
};

Line line_of(std::string_view text) {
  const auto word = [&] {
    const size_t from = std::min(text.find_first_not_of(' '), text.size());
    const size_t to = std::min(text.find(' ', from), text.size());
    const std::string_view w = text.substr(from, to - from);
    text.remove_prefix(to);
    return std::string(w);
  };
  Line l{word()};
  l.info = l.name == "serverinfo";
  l.local = l.name == "localinfo";
  if (l.info || l.local || l.name == "set") l.name = word();
  return l;
}

const std::string* last_line(std::span<const std::string> lines, const Line& of) {
  for (size_t i = lines.size(); i-- > 0;)
    if (line_of(lines[i]) == of) return &lines[i];
  return nullptr;
}

}  // namespace

RemixSettings live_remix(const RemixSettings& taken, const RemixSettings& now) {
  if (!taken.enabled && !now.enabled) return now;  // nothing swapped, before or now
  RemixSettings s = now.enabled ? now : RemixSettings{};
  s.enabled = now.enabled || taken.enabled;  // its files stay open while the map's things are read
  const RemixSettings at_start = taken.enabled ? taken : RemixSettings{};
  s.items = at_start.items;
  s.monsters = at_start.monsters;
  s.monsters_match = at_start.monsters_match;
  s.collision = at_start.collision;
  s.bots = at_start.bots;
  s.grapple = at_start.grapple;
  s.techs = at_start.techs;
  s.balance = at_start.balance;
  if (taken.enabled) s.expansions = taken.expansions;
  return s;
}

std::string remix_waits_line(const RemixSettings& taken, const RemixSettings& was,
                             const RemixSettings& now) {
  const std::vector<Waiting> old = waiting_parts(taken), then = waiting_parts(was),
                             asked = waiting_parts(now);
  std::vector<std::string_view> names;
  for (size_t i = 0; i < asked.size(); i++)
    if (asked[i].value != then[i].value && asked[i].value != old[i].value)
      names.push_back(asked[i].name);
  if (names.empty()) return "";
  std::string line;
  for (size_t i = 0; i < names.size(); i++) {
    if (i > 0) line += i + 1 == names.size() ? " and " : ", ";
    line += names[i];
  }
  return line + (names.size() == 1 ? " takes" : " take") +
         " effect on the next map. Start this map again to play with " +
         (names.size() == 1 ? "it" : "them") + " now.";
}

std::vector<std::string> changed_lines(
    std::span<const std::string> had, std::span<const std::string> has,
    std::span<const std::string> own,
    const std::function<std::string(const std::string& name)>& value_of) {
  std::vector<std::string> out;
  std::vector<Line> done;
  const auto take = [&](std::span<const std::string> lines) {
    for (const std::string& text : lines) {
      const Line l = line_of(text);
      if (std::ranges::find(done, l) != done.end()) continue;
      done.push_back(l);
      const std::string* before = last_line(had, l);
      const std::string* after = last_line(has, l);
      if (before != nullptr && after != nullptr && *before == *after) continue;
      if (!l.info && last_line(own, l) != nullptr) continue;
      if (after != nullptr)
        out.push_back(*after);
      else if (l.info)
        out.push_back("serverinfo " + l.name + " \"\"");
      else if (l.local)
        out.push_back(own_name_line(l.name));
      else
        out.push_back("set " + l.name + " \"" + value_of(l.name) + "\"");
    }
  };
  take(had);
  take(has);
  return out;
}

std::vector<std::string> settings_first_set(std::span<const std::string> had,
                                            std::span<const std::string> has) {
  std::vector<std::string> out;
  for (const std::string& line : has)
    if (Line set = line_of(line); !set.info && !set.local && last_line(had, set) == nullptr)
      out.push_back(std::move(set.name));
  return out;
}

std::vector<std::string> listen_remix_lines(const Listen& l) {
  const bool mod =
      l.host != nullptr && (l.host->module != nullptr || !l.host->native_library.empty());
  std::vector<std::string> lines = mod ? l.opt.over_mod : l.opt.arsenal;
  lines.insert(lines.end(), l.opt.remix_info.begin(), l.opt.remix_info.end());
  return lines;
}

std::vector<std::string> own_server_changes(const RemixFiles& r,
                                            const profiles::RemixPhysics* had) {
  if (r.physics == had) return {};
  const std::string_view now = r.physics != nullptr ? r.physics->physics : std::string_view();
  return {"set sv_physics \"" + std::string(now) + "\""};
}

std::vector<std::string> listen_remix_moves(Listen& l) {
  std::vector<std::string> has = listen_remix_lines(l);
  if (has == l.remix_on || l.server == nullptr) return {};
  const auto value_of = [&](const std::string& name) {
    if (const auto kept = l.before_remix.find(name); kept != l.before_remix.end())
      return kept->second;
    const ge::console::Cvar* v = l.server->cvars.find(name);
    return v != nullptr ? v->fallback : std::string();
  };
  std::vector<std::string> lines = changed_lines(l.remix_on, has, l.opt.console, value_of);
  for (const std::string& name : settings_first_set(l.remix_on, has))  // to go back to
    if (const ge::console::Cvar* v = l.server->cvars.find(name); v != nullptr)
      l.before_remix[name] = v->value;
  l.remix_on = std::move(has);
  return lines;
}

void listen_remix(Listen& l) {
  if (l.rules == nullptr || l.server == nullptr || listen_remix_lines(l) == l.remix_on) return;
  const std::vector<std::string> lines = listen_remix_moves(l);
  for (const std::string& line : lines) l.rules->console(line);
  if (l.host == nullptr) return;
  // The match's next maps start with these too, and it goes on with everyone in it.
  for (const std::string& line : lines) {
    const Line set = line_of(line);
    std::erase_if(l.host->lines, [&](const std::string& old) { return line_of(old) == set; });
    l.host->lines.push_back(line);
  }
  l.host->worn = l.opt.arsenal;
  l.host->worn_over = l.opt.over_mod;
  l.host->worn_info = l.opt.remix_info;
  l.host->files = l.opt.files;
}

}  // namespace shooters_edge::client
