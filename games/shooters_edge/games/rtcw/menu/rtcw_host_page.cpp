// The page a match is started from (rtcw_host_page.hpp).
//
// ge:summary The start-a-match page's rows and the console line they come to
// ge:keywords rtcw host-page start-server hostdedicated sv_maxclients bot_minplayers g_gametype
// ge:skill ui
// ge:test tests/rtcw_look_test.cpp
#include "shooters_edge/games/rtcw/menu/rtcw_host_page.hpp"

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

#include "console/lex.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"

namespace shooters_edge::menu {

namespace {

using ge::ui::ItemKind;

// A value of "" is not sent: the map's own, or the game's, stands.
constexpr Choice kMinutes[] = {{"THE MAP'S", ""}, {"5", "5"},   {"10", "10"}, {"15", "15"},
                               {"20", "20"},      {"25", "25"}, {"30", "30"}};
constexpr Choice kWaits[] = {{"THE MAP'S", ""},    {"5 SECONDS", "5"},   {"10 SECONDS", "10"},
                             {"15 SECONDS", "15"}, {"20 SECONDS", "20"}, {"30 SECONDS", "30"},
                             {"40 SECONDS", "40"}, {"60 SECONDS", "60"}};
constexpr Choice kLives[] = {{"NO LIMIT", "0"}, {"1", "1"}, {"2", "2"},  {"3", "3"},
                             {"5", "5"},        {"8", "8"}, {"10", "10"}};
constexpr Choice kYes[] = {{"YES", "1"}, {"NO", "0"}};
constexpr Choice kNo[] = {{"NO", "0"}, {"YES", "1"}};
constexpr Choice kVotes[] = {{"YES", "255"}, {"NO", "0"}};
constexpr Choice kPlaces[] = {{"20", "20"}, {"8", "8"},   {"12", "12"},
                              {"16", "16"}, {"24", "24"}, {"32", "32"}};
constexpr Choice kBots[] = {{"NONE", "0"},
                            {"UP TO 4 PLAYERS", "4"},
                            {"UP TO 6 PLAYERS", "6"},
                            {"UP TO 8 PLAYERS", "8"},
                            {"UP TO 12 PLAYERS", "12"},
                            {"UP TO 16 PLAYERS", "16"}};
constexpr Choice kBotSkills[] = {{"EASY", "1"}, {"MEDIUM", "2"}, {"HARD", "3"}, {"VERY HARD", "4"}};

// Each row's name on the page is the setting it gives, but for the map and the button.
constexpr Entry kHostRows[] = {
    {.page = kRtcwHostPage,
     .id = "map",
     .text = "MAP",
     .kind = ItemKind::choice,
     .hint = "Where the match is played."},
    {.page = kRtcwHostPage,
     .id = "g_gametype",
     .text = "GAME TYPE",
     .kind = ItemKind::choice,
     .hint = "How the match is won. A map without checkpoints is played for its objectives.",
     .choices = kRtcwMatchTypes},
    {.page = kRtcwHostPage,
     .id = "g_userTimeLimit",
     .text = "TIME LIMIT",
     .kind = ItemKind::choice,
     .hint = "Minutes a round lasts.",
     .choices = kMinutes},
    {.page = kRtcwHostPage,
     .id = "g_userAxisRespawnTime",
     .text = "AXIS REINFORCEMENTS",
     .kind = ItemKind::choice,
     .hint = "How often the fallen of the Axis come back.",
     .choices = kWaits},
    {.page = kRtcwHostPage,
     .id = "g_userAlliedRespawnTime",
     .text = "ALLIED REINFORCEMENTS",
     .kind = ItemKind::choice,
     .hint = "How often the fallen of the Allies come back.",
     .choices = kWaits},
    {.page = kRtcwHostPage,
     .id = "g_maxlives",
     .text = "LIVES",
     .kind = ItemKind::choice,
     .hint = "How many times a player comes into a round.",
     .choices = kLives},
    {.page = kRtcwHostPage,
     .id = "g_friendlyFire",
     .text = "FRIENDLY FIRE",
     .kind = ItemKind::choice,
     .hint = "Shots hurt your own side too.",
     .choices = kYes},
    {.page = kRtcwHostPage,
     .id = "g_teamForceBalance",
     .text = "EVEN TEAMS",
     .kind = ItemKind::choice,
     .hint = "The side with more players cannot be joined.",
     .choices = kNo},
    {.page = kRtcwHostPage,
     .id = "g_voteFlags",
     .text = "VOTING",
     .kind = ItemKind::choice,
     .hint = "Players may vote for a map, a restart or a kick.",
     .choices = kVotes},
    {.page = kRtcwHostPage,
     .id = "sv_maxclients",
     .text = "MAX PLAYERS",
     .kind = ItemKind::choice,
     .choices = kPlaces},
    {.page = kRtcwHostPage,
     .id = "bot_minplayers",
     .text = "BOTS",
     .kind = ItemKind::choice,
     .hint = "Bots fill the two sides and leave as players join.",
     .choices = kBots},
    {.page = kRtcwHostPage,
     .id = "g_spSkill",
     .text = "BOT SKILL",
     .kind = ItemKind::choice,
     .choices = kBotSkills,
     .starts = "MEDIUM"},
    {.page = kRtcwHostPage,
     .id = "sv_hostname",
     .text = "SERVER NAME",
     .kind = ItemKind::text,
     .hint = "What the server is called in the lists."},
    {.page = kRtcwHostPage,
     .id = "sv_password",
     .text = "PASSWORD",
     .kind = ItemKind::text,
     .hint = "Players from other computers must give it. Leave it empty for none."},
    {.page = kRtcwHostPage, .id = "start", .text = "START"},
    {.page = kRtcwHostPage, .id = "back", .text = "BACK", .kind = ItemKind::back},
};

}  // namespace

std::span<const Entry> rtcw_host_rows() { return kHostRows; }

void rtcw_fill_host_page(const Host& host, ge::ui::Page& page) {
  std::vector<std::string> maps;  // the mounted packs', else those of a match's own packs
  std::ranges::copy_if(host.maps, std::back_inserter(maps),
                       [](const std::string& map) { return map.starts_with("mp_"); });
  if (maps.empty()) maps = rtcw_menu_now().match_maps;
  ge::ui::Item* map = page.find("map");
  ge::ui::Item* start = page.find("start");
  if (map == nullptr || start == nullptr) return;
  map->disabled = start->disabled = maps.empty() || !host_knows(host, "hostdedicated");
  map->choice = std::clamp(map->choice, 0, std::max(int(maps.size()) - 1, 0));
  map->choices = std::move(maps);
}

std::string rtcw_host_line(const ge::ui::Page& page) {
  std::string line;
  for (const Entry& e : kHostRows) {
    const ge::ui::Item* it = page.find(e.id);
    if (it == nullptr) return {};
    if (e.id == "map") {
      if (it->disabled || size_t(it->choice) >= it->choices.size()) return {};
      line = "hostdedicated " + it->choices[size_t(it->choice)];
      continue;
    }
    std::string value;
    if (e.kind == ItemKind::text)
      value = it->entry;
    else if (!e.choices.empty())
      value = e.choices[std::min(size_t(std::max(it->choice, 0)), e.choices.size() - 1)].value;
    if (!value.empty()) line.append(" ").append(e.id).append(" ").append(ge::console::quote(value));
  }
  return line;
}

}  // namespace shooters_edge::menu
