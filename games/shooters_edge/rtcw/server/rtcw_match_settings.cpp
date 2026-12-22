// A multiplayer server's settings: rtcw_match_settings.hpp.
//
// ge:summary Return to Castle Wolfenstein's multiplayer settings: their names, defaults and help
// ge:keywords rtcw multiplayer settings cvars server latch server-info rtcw_match_settings_add
// ge:skill console shooter
// ge:test tests/rtcw_match_settings_test.cpp
#include "shooters_edge/rtcw/server/rtcw_match_settings.hpp"

#include <iterator>
#include <string_view>

#include "gen3/serve.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::server {

namespace con = ge::console;
namespace gc = ge::classic;

namespace {

constexpr uint32_t kNextMap = con::kServer | con::kLatch;
constexpr int32_t kUsualSkill = 3;

// What the players are told of when it moves, in the words the operator set it by.
constexpr std::string_view kTold[] = {"timelimit",         "g_friendlyFire",   "g_warmup",
                                      "g_noTeamSwitching", "g_complaintlimit", "g_maxlives",
                                      "g_knifeonly"};
// What a browser shows beside what every server says of itself.
constexpr std::string_view kShown[] = {
    "g_redlimbotime", "g_bluelimbotime",     "g_medicChargeTime", "g_engineerChargeTime",
    "g_LTChargeTime", "g_soldierChargeTime", "g_minGameClients",  "timelimit",
    "g_friendlyFire", "g_voteFlags",         "g_maxlives"};

void add_waves(con::Cvars& v, RtcwRulesSettings& set) {
  v.bind({.name = "g_redlimbotime",
          .fallback = "30000",
          .flags = kNextMap | con::kServerInfo,
          .help = "Milliseconds between the Axis' reinforcements where the map does not say, from "
                  "the next map on.",
          .kind = con::CvarKind::integer,
          .min = 1000,
          .max = 600000,
          .values = "30000: the default",
          .related = "g_bluelimbotime g_userAxisRespawnTime"},
         &set.wave_ms[0]);
  v.bind({.name = "g_bluelimbotime",
          .fallback = "30000",
          .flags = kNextMap | con::kServerInfo,
          .help = "Milliseconds between the Allies' reinforcements where the map does not say, "
                  "from the next map on.",
          .kind = con::CvarKind::integer,
          .min = 1000,
          .max = 600000,
          .values = "30000: the default",
          .related = "g_redlimbotime g_userAlliedRespawnTime"},
         &set.wave_ms[1]);
  v.bind({.name = "g_userAxisRespawnTime",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Seconds between the Axis' reinforcements, in place of what the map says.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 600,
          .values = "0: the map's own (the default); a number of seconds",
          .related = "g_redlimbotime g_userAlliedRespawnTime"},
         &set.own_wave_s[0]);
  v.bind({.name = "g_userAlliedRespawnTime",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Seconds between the Allies' reinforcements, in place of what the map says.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 600,
          .values = "0: the map's own (the default); a number of seconds",
          .related = "g_bluelimbotime g_userAxisRespawnTime"},
         &set.own_wave_s[1]);
}

void add_charges(con::Cvars& v, RtcwRulesSettings& set) {
  struct Charge {
    std::string_view name, fallback, help;
    int32_t* field;
  };
  const Charge kAll[] = {
      {"g_soldierChargeTime", "20000",
       "Milliseconds a soldier's charge bar takes to fill, from the next map on.",
       &set.soldier_charge_ms},
      {"g_medicChargeTime", "45000",
       "Milliseconds a medic's charge bar takes to fill, from the next map on.",
       &set.medic_charge_ms},
      {"g_engineerChargeTime", "30000",
       "Milliseconds an engineer's charge bar takes to fill, from the next map on.",
       &set.engineer_charge_ms},
      {"g_LTChargeTime", "40000",
       "Milliseconds a lieutenant's charge bar takes to fill, from the next map on.",
       &set.lieutenant_charge_ms},
  };
  for (const Charge& c : kAll)
    v.bind({.name = c.name,
            .fallback = c.fallback,
            .flags = kNextMap | con::kServerInfo,
            .help = c.help,
            .kind = con::CvarKind::integer,
            .min = 1,
            .max = 600000,
            .values = "a number of milliseconds"},
           c.field);
}

void add_talk(con::Cvars& v, RtcwRulesSettings& set) {
  v.bind({.name = "g_voiceChatsAllowed",
          .fallback = "4",
          .flags = con::kServer,
          .help = "How many voice lines a player may call in half a minute.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 1000,
          .values = "4: the default; 0: nobody calls any"},
         &set.voice_calls);
}

void add_match(con::Cvars& v, RtcwRulesSettings& set) {
  v.bind({.name = "g_gametype",
          .fallback = "5",
          .flags = kNextMap | con::kServerInfo,
          .help = "The kind of match played, from the next map on.",
          .kind = con::CvarKind::integer,
          .values = "5: objectives (the default); 6: stopwatch; 7: checkpoint; 8: capture and "
                    "hold",
          .related = "timelimit"},
         &set.game_type);
  v.bind({.name = "g_gameskill",
          .fallback = "3",
          .flags = kNextMap | con::kServerInfo,
          .help = "How much health and ammunition the packs lying about give, from the next map "
                  "on.",
          .kind = con::CvarKind::integer,
          .values = "1: most to 4: least (3 the default)"},
         &set.skill);
  v.bind({.name = "timelimit",
          .fallback = "0",
          .flags = con::kServer | con::kServerInfo,
          .help = "Minutes a round lasts where the map does not say.",
          .min = 0,
          .values = "0: no end (the default); a number of minutes",
          .related = "g_userTimeLimit"},
         &set.time_limit);
  v.bind({.name = "g_userTimeLimit",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Minutes a round lasts, in place of what the map says.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 1440,
          .values = "0: the map's own (the default); a number of minutes",
          .related = "timelimit"},
         &set.own_time_limit);
  v.bind({.name = "g_maxlives",
          .fallback = "0",
          .flags = kNextMap | con::kServerInfo,
          .help = "How many lives a player has in a round, from the next map on.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .values = "0: no end of them (the default); a count"},
         &set.most_lives);
  v.bind({.name = "g_friendlyFire",
          .fallback = "1",
          .flags = con::kServer | con::kServerInfo,
          .help = "Whether a teammate's shots and blasts hurt.",
          .kind = con::CvarKind::boolean,
          .values = "1: they hurt (the default); 0: they do not",
          .related = "g_complaintlimit"},
         &set.friendly_fire);
  v.add({.name = "g_enableBreath",
         .fallback = "1",
         .flags = con::kServer | con::kServerInfo,
         .help = "Whose breath is seen in the cold.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 2,
         .values = "0: no one's; 1: those whose map says it is cold (the default); 2: everyone's"});
  v.bind({.name = "g_knifeonly",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether the players fight with their knives alone.",
          .kind = con::CvarKind::boolean,
          .values = "0: every gun (the default); 1: knives alone"},
         &set.knives_only);
}

void add_stages(con::Cvars& v, RtcwRulesSettings& set) {
  v.bind({.name = "g_warmup",
          .fallback = "20",
          .flags = con::kServer,
          .help = "Seconds the warmup before a match counts down.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 600,
          .values = "20: the default; five are the fewest counted",
          .related = "g_minGameClients"},
         &set.warmup_s);
  v.bind({.name = "g_noTeamSwitching",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether the players keep to their sides through a match, which then waits for "
                  "enough of them.",
          .kind = con::CvarKind::boolean,
          .values = "0: they change as they like (the default); 1: they keep to them",
          .related = "g_minGameClients g_teamForceBalance"},
         &set.hold_sides);
  v.bind({.name = "g_minGameClients",
          .fallback = "8",
          .flags = con::kServer | con::kServerInfo,
          .help = "How many players a match whose sides are kept waits for.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 64,
          .values = "8: the default; a count of players",
          .related = "g_noTeamSwitching"},
         &set.least_players);
  v.bind({.name = "g_teamForceBalance",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether nobody may join the side that has more players.",
          .kind = con::CvarKind::boolean,
          .values = "0: anyone joins either (the default); 1: the sides are kept even",
          .related = "g_noTeamSwitching"},
         &set.even_sides);
  v.bind({.name = "g_voteFlags",
          .fallback = "255",
          .flags = con::kServer | con::kServerInfo,
          .help = "Which votes the players may call.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 255,
          .values = "the sum of 1: map_restart; 2: reset_match; 4: start_match; 8: nextmap; 16: "
                    "swap_teams; 32: g_gametype; 64: kick; 128: map (255, all of them, the "
                    "default); 0: none"},
         &set.votes_allowed);
  v.bind({.name = "g_complaintlimit",
          .fallback = "3",
          .flags = con::kServer,
          .help = "How many complaints of a player's shots at teammates have it removed.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .values = "0: never; a count (3 the default)",
          .related = "g_friendlyFire"},
         &set.most_complaints);
  v.bind({.name = "nextmap",
          .fallback = "",
          .flags = con::kServer,
          .help = "The console line that changes to the next map, run when a vote asks for it.",
          .kind = con::CvarKind::text,
          .values = "\"\": none (the default); a line, as \"map mp_beach\""},
         &set.next_map);
}

}  // namespace

void rtcw_match_settings_add(con::Cvars& v, RtcwRulesSettings& set) {
  add_waves(v, set);
  add_charges(v, set);
  add_talk(v, set);
  add_match(v, set);
  add_stages(v, set);
}

void rtcw_match_settings_start(con::Cvars& v, std::vector<std::string>& told) {
  v.apply_latched();
  const auto settle = [&v](con::Cvar* c, int32_t to) {
    if (c && c->integer() != to) v.set(*c, std::to_string(to), con::Source::code);
  };
  con::Cvar* kind = v.find("g_gametype");
  if (kind) settle(kind, gc::rtcw_multi_game_type(kind->integer()));
  con::Cvar* skill = v.find("g_gameskill");
  if (skill && (skill->integer() < 1 || skill->integer() > 4)) settle(skill, kUsualSkill);
  v.apply_latched();
  told.clear();
}

void rtcw_match_settings_tell(const con::Cvars& v, std::vector<std::string>& told,
                              std::vector<RtcwClientText>& out) {
  const bool first = told.empty();
  told.resize(std::size(kTold));
  for (size_t i = 0; i < std::size(kTold); ++i) {
    const con::Cvar* c = v.find(kTold[i]);
    if (!c || told[i] == c->value) continue;
    told[i] = c->value;
    if (first) continue;
    std::string line = "print \"Server: ";
    line.append(kTold[i]).append(" changed to ").append(c->value).append("\n\"");
    out.push_back({-1, std::move(line)});
  }
}

void rtcw_match_settings_show(const con::Cvars& v, std::string& info) {
  for (const std::string_view name : kShown)
    if (const con::Cvar* c = v.find(name)) ge::gen3::serve_pair(info, name, c->value);
}

}  // namespace shooters_edge::server
