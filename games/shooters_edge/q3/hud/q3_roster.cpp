// Quake III Arena's joined match for the menus: q3_roster.hpp.
//
// ge:summary Quake III Arena's roster: the bots' labels and the slot a label names
// ge:keywords q3 roster bot-label q3_roster_bots q3_roster_slot
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include "shooters_edge/q3/hud/q3_roster.hpp"

#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::hud {

namespace {

// An order: its words on the page, what it says (`{}` the one it is for), and the games that
// give it (the flag game, the team game).
struct Order {
  std::string_view shown, says;
  bool flag, team;
};
constexpr Order kOrders[] = {
    {"I Am the Leader", "i am the leader", true, true},
    {"Defend the Base", "{} defend the base", true, false},
    {"Follow Me", "{} follow me", true, true},
    {"Get Enemy Flag", "{} get enemy flag", true, false},
    {"Roam", "{} roam", false, true},
    {"Camp Here", "{} camp here", true, true},
    {"Report", "{} report", true, true},
    {"I Relinquish Command", "i stop being the leader", true, true},
};
constexpr int kFlagGame = 4;

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

// Whether `typed` is `shown` with its spaces left out, in any case.
bool same_order(std::string_view shown, std::string_view typed) {
  size_t at = 0;
  for (const char c : shown) {
    if (c == ' ') continue;
    if (at == typed.size() || lower(typed[at]) != lower(c)) return false;
    at++;
  }
  return at == typed.size();
}

// Every bot's label in slot order, beside its slot.
template <typename Each>
void each_bot(const Q3Roster& roster, Each&& each) {
  std::vector<std::string> seen;
  for (const Q3RosterPlayer& p : roster.players) {
    if (p.bot_skill <= 0) continue;
    std::string label;
    for (const char c : server::q3_clean_text(p.name))
      if (c != ' ' && c != ';' && c != '"') label += c;
    if (label.empty()) label = "Bot";
    int same = 1;
    for (const std::string& s : seen) same += s == label ? 1 : 0;
    seen.push_back(label);
    if (same > 1) label += "#" + std::to_string(same);
    each(p, std::move(label));
  }
}

}  // namespace

Q3Roster& q3_roster() {
  static Q3Roster roster;
  return roster;
}

std::vector<std::string> q3_roster_bots(const Q3Roster& roster, int team) {
  std::vector<std::string> out;
  each_bot(roster, [&](const Q3RosterPlayer& p, std::string label) {
    if (team == 0 || p.team == team) out.push_back(std::move(label));
  });
  return out;
}

int q3_roster_slot(const Q3Roster& roster, std::string_view label) {
  int slot = -1;
  each_bot(roster, [&](const Q3RosterPlayer& p, const std::string& own) {
    if (slot < 0 && own == label) slot = p.slot;
  });
  return slot;
}

int q3_roster_own_team(const Q3Roster& roster) {
  for (const Q3RosterPlayer& p : roster.players)
    if (p.slot == roster.own_slot) return p.team;
  return 3;
}

std::vector<std::string> q3_order_names(int game_type) {
  std::vector<std::string> out;
  for (const Order& o : kOrders)
    if (game_type == kFlagGame ? o.flag : o.team) out.emplace_back(o.shown);
  return out;
}

std::string q3_order_line(const Q3Roster& roster, std::string_view who, std::string_view order) {
  std::string name;
  if (same_order("Everyone", who)) {
    name = "Everyone";
  } else {
    const int slot = q3_roster_slot(roster, who);
    for (const Q3RosterPlayer& p : roster.players)
      if (slot >= 0 && p.slot == slot) name = server::q3_clean_text(p.name);
    if (name.empty()) return {};
  }
  for (const Order& o : kOrders) {
    if (!same_order(o.shown, order)) continue;
    std::string line(o.says);
    if (const size_t at = line.find("{}"); at != std::string::npos) line.replace(at, 2, name);
    return line;
  }
  return {};
}

}  // namespace shooters_edge::hud
