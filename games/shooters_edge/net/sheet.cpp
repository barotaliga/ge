// Our servers' settings sheet rows from their rules and votes (sheet.hpp).
//
// ge:summary Our servers' sheet rows from their rules and votes, each rule on its page
// ge:keywords rules_sheet_rows rules_sheet_group settings-sheet
// ge:skill net shooter
// ge:test tests/shooters_edge_sheet_test.cpp
#include "shooters_edge/net/sheet.hpp"

#include <array>

namespace shooters_edge::net {

namespace gs = ge::server;

namespace {

// The match's own rules, on the first page in this order.
constexpr std::array<std::string_view, 8> kFirstPage = {
    "deathmatch",          "teamplay", "timelimit", "fraglimit", "sv_overtime",
    "sv_overtime_minutes", "k_midair", "samelevel"};

constexpr std::string_view kMoves = "Movement", kRules = "Rules";

// Our own rules' words on the pages; any other rule's come from its name (sheet_words_of).
std::string words_of(std::string_view name) {
  struct Known {
    std::string_view name, words;
  };
  static constexpr Known kKnown[] = {
      {"sv_rjump", "Rocket jump aid"},
      {"sv_rrjump", "Reverse jump aid"},
      {"sv_aimhelp_allow", "Aim help weapons"},
      {"sv_aimhelp_deny", "Aim help skips"},
      {"sv_aimhelp_x", "Aim help across"},
      {"sv_aimhelp_y", "Aim help up"},
      {"pm_speedjump", "Easy jump share"},
      {"pm_teleporthold", "Teleport hold"},
      {"sv_overtime", "Overtime"},
      {"sv_overtime_minutes", "Overtime minutes"},
      {"k_midair", "Midair"},
      {"k_midair_minheight", "Midair height"},
  };
  for (const Known& k : kKnown)
    if (k.name == name) return std::string(k.words);
  return gs::sheet_words_of(name);
}

}  // namespace

std::string rules_sheet_group(std::string_view name) {
  for (const std::string_view first : kFirstPage)
    if (name == first) return {};
  if (name.starts_with("sv_rjump") || name.starts_with("sv_rrjump") ||
      name.starts_with("sv_aimhelp") || name == "pm_speedjump")
    return std::string(kSheetHelp);
  if (name.starts_with("pm_") || name == "sv_gravity" || name == "sv_friction" ||
      name == "sv_stopspeed" || name == "sv_maxspeed" || name == "sv_spectatormaxspeed" ||
      name == "sv_accelerate" || name == "sv_airaccelerate" || name == "sv_wateraccelerate" ||
      name == "sv_waterfriction" || name == "sv_maxvelocity" || name == "sv_playermove")
    return std::string(kMoves);
  return std::string(kRules);
}

void rules_sheet_rows(const RulesSheetFacts& f, gs::SettingsSheet& out) {
  out.rows.clear();
  out.whole = true;
  out.revision++;
  const gs::VoteSettings votes = f.vote != nullptr ? *f.vote : gs::VoteSettings{};
  {
    gs::SheetRow map;
    map.name = "map";
    map.words = "Map";
    map.value = f.map;
    map.values = "TEXT: the map's name";
    map.help = "The map being played.";
    map.how = gs::sheet_how_by_vote(votes, "map");
    gs::sheet_put(out, std::move(map));
  }
  if (!f.ruleset.empty()) {  // a competition server's: shown, never changed by a vote
    gs::SheetRow rs;
    rs.name = "sv_ruleset";
    rs.words = "Ruleset";
    rs.value = f.ruleset;
    rs.values = "NAME: the ruleset every player keeps to";
    rs.help =
        "The competition ruleset a player must use to play here; spectators may watch on "
        "any.";
    rs.how = gs::SheetHow::fixed;
    gs::sheet_put(out, std::move(rs));
  }
  // The first page's rules first, in their order, then the rest as the game lists them.
  const auto add = [&](const gs::GameRule& r) {
    const std::string name = r.name;
    if (gs::sheet_find(out, name) != nullptr || (f.fixed && f.fixed(name))) return;
    const std::string group = rules_sheet_group(name);
    const gs::SheetHow how = gs::sheet_how_by_vote(votes, name);
    if (how == gs::SheetHow::fixed && !group.empty()) return;  // only what may change
    gs::SheetRow row;
    row.name = name;
    row.words = words_of(name);
    row.group = group;
    row.value = f.value ? f.value(name) : std::string();
    if (row.value.empty() && r.fallback != nullptr) row.value = r.fallback;
    row.values = r.values != nullptr ? r.values : "";
    row.help = r.help != nullptr ? r.help : "";
    row.how = how;
    gs::sheet_put(out, std::move(row));
  };
  for (const std::string_view first : kFirstPage)
    for (const gs::GameRule& r : f.rules)
      if (first == r.name) add(r);
  for (const gs::GameRule& r : f.rules) add(r);
}

}  // namespace shooters_edge::net
