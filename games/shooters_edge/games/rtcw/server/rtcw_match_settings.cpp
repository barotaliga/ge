// A multiplayer server's settings: rtcw_match_settings.hpp.
//
// ge:summary Return to Castle Wolfenstein's multiplayer settings: their names, defaults and help
// ge:keywords rtcw multiplayer settings cvars server latch server-info rtcw_match_settings_add
// ge:skill console shooter
// ge:test tests/rtcw_match_settings_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_settings.hpp"

#include <iterator>
#include <string_view>

#include "gen3/serve.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::server {

namespace con = ge::console;
namespace gc = ge::classic;

namespace {

constexpr uint32_t kNextMap = con::kServer | con::kLatch;
constexpr int32_t kUsualSkill = 3;

// What the players are told of when it moves, in the words the operator set it by.
constexpr std::string_view kTold[] = {"timelimit",          "g_friendlyFire",   "g_warmup",
                                      "g_noTeamSwitching",  "g_complaintlimit", "g_maxlives",
                                      "g_knifeonly",        "g_axismaxlives",   "g_alliedmaxlives",
                                      "g_maxGameClients",   "g_speed",          "g_gravity",
                                      "g_knockback",        "g_fastres",        "g_fastResMsec",
                                      "g_altStopwatchMode", "dmflags"};
// What a browser shows beside what every server says of itself.
constexpr std::string_view kShown[] = {"g_redlimbotime",    "g_bluelimbotime",
                                       "g_medicChargeTime", "g_engineerChargeTime",
                                       "g_LTChargeTime",    "g_soldierChargeTime",
                                       "g_minGameClients",  "timelimit",
                                       "g_friendlyFire",    "g_enableBreath",
                                       "g_voteFlags",       "g_maxlives",
                                       "g_axismaxlives",    "g_alliedmaxlives",
                                       "g_maxGameClients",  "dmflags",
                                       "g_antilag",         "URL"};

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
         .help = kRtcwBreathHelp,
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 2,
         .values = kRtcwBreathValues});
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

void add_lives(con::Cvars& v, RtcwRulesSettings& set) {
  v.bind({.name = "g_axismaxlives",
          .fallback = "0",
          .flags = kNextMap | con::kServerInfo,
          .help = "How many lives a player of the Axis has in a round, from the next map on. With "
                  "either side's set, g_maxlives counts for neither.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .values = "0: no end of them (the default); a count",
          .related = "g_maxlives g_alliedmaxlives"},
         &set.side_lives[0]);
  v.bind({.name = "g_alliedmaxlives",
          .fallback = "0",
          .flags = kNextMap | con::kServerInfo,
          .help = "How many lives a player of the Allies has in a round, from the next map on. "
                  "With either side's set, g_maxlives counts for neither.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .values = "0: no end of them (the default); a count",
          .related = "g_maxlives g_axismaxlives"},
         &set.side_lives[1]);
  v.bind({.name = "g_enforcemaxlives",
          .fallback = "1",
          .flags = con::kServer,
          .help = "Whether a player whose lives are counted and who leaves is kept out until the "
                  "next round.",
          .kind = con::CvarKind::boolean,
          .values = "1: kept out (the default); 0: let in again, with new lives",
          .related = "g_maxlives"},
         &set.lives_once);
  v.bind({.name = "g_forcerespawn",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Seconds the fallen may lie and wait for a medic before they join the "
                  "reinforcements.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 600,
          .values = "0: as long as they like (the default); a number of seconds"},
         &set.force_limbo_s);
}

void add_gate(con::Cvars& v, RtcwRulesSettings& set) {
  v.bind({.name = "g_password",
          .fallback = "",
          .flags = con::kServer,
          .help = "The password a player from another machine must have to join.",
          .kind = con::CvarKind::text,
          .values = "\"\" or none: no password (the default); a word"},
         &set.password);
  v.bind({.name = "g_banIPs",
          .fallback = "",
          .flags = con::kServer,
          .help = "The addresses that may not join, as addip and removeip keep them.",
          .kind = con::CvarKind::text,
          .values = "\"\": nobody (the default); addresses with spaces between, * for any number, "
                    "as \"10.0.0.* 192.168.1.7\"",
          .related = "g_filterBan"},
         &set.bans);
  v.bind({.name = "g_filterBan",
          .fallback = "1",
          .flags = con::kServer,
          .help = "Whether the addresses in g_banIPs are kept out, or are the only ones let in.",
          .kind = con::CvarKind::boolean,
          .values = "1: kept out (the default); 0: the only ones let in",
          .related = "g_banIPs"},
         &set.bans_shut_out);
  v.bind({.name = "g_inactivity",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Seconds a player may do nothing before being removed.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 86400,
          .values = "0: as long as they like (the default); a number of seconds"},
         &set.idle_s);
  v.bind({.name = "g_maxGameClients",
          .fallback = "0",
          .flags = kNextMap | con::kServerInfo,
          .help = "How many may play on the two sides together, from the next map on; the others "
                  "watch.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 64,
          .values = "0: everyone (the default); a count of players",
          .related = "g_minGameClients"},
         &set.most_fighting);
  v.bind({.name = "g_motd",
          .fallback = "",
          .flags = con::kServer,
          .help = "A line for joining players to read, from the next map on.",
          .kind = con::CvarKind::text,
          .values = "\"\": none (the default); a line"},
         &set.motd);
  v.bind({.name = "g_hostPlays",
          .fallback = "",
          .flags = con::kServer,
          .help = "The side, class and weapon a played recording of someone's controls joins with.",
          .kind = con::CvarKind::text,
          .values = "\"\": what you last picked (the default); three numbers, as mp_team, "
                    "mp_playerType and mp_weapon count",
          .related = "mp_team mp_playerType mp_weapon"},
         &set.host_plays);
}

void add_bodies(con::Cvars& v, RtcwRulesSettings& set) {
  v.bind({.name = "sv_wear",
          .fallback = "",
          .flags = kNextMap,
          .help = kRtcwWearHelp,
          .kind = con::CvarKind::text,
          .values = kRtcwWearValues},
         &set.wear);
  v.bind({.name = "cr_items_look",
          .fallback = "",
          .flags = con::kServer,
          .help = kRtcwLookHelp,
          .kind = con::CvarKind::text,
          .values = kRtcwLookValues},
         &set.items_look);
  v.bind({.name = "sv_physics",
          .fallback = "",
          .flags = con::kServer,
          .help = kRtcwPhysicsHelp,
          .kind = con::CvarKind::text,
          .values = kRtcwWearValues},
         &set.physics);
  v.bind({.name = "sv_body",
          .fallback = "",
          .flags = kNextMap,
          .help = kRtcwBodyHelp,
          .kind = con::CvarKind::text,
          .values = kRtcwWearValues},
         &set.body);
  v.bind({.name = "sv_grapple",
          .fallback = "",
          .flags = kNextMap,
          .help = kRtcwGrappleHelp,
          .kind = con::CvarKind::text,
          .values = kRtcwGrappleValues},
         &set.grapple);
  v.bind({.name = "sv_techs",
          .fallback = "",
          .flags = kNextMap,
          .help = kRtcwTechsHelp,
          .kind = con::CvarKind::text,
          .values = kRtcwTechsValues},
         &set.techs);
  v.bind({.name = "g_speed",
          .fallback = "320",
          .flags = con::kServer,
          .help = "How fast a player runs, in units a second.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 10000,
          .values = "320: the default; units a second"},
         &set.run_speed);
  v.bind({.name = "g_gravity",
          .fallback = "0",
          .flags = con::kServer,
          .help = "How fast players fall faster, in place of what the map says.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 30000,
          .values = "0: the map's own, 800 on most (the default); units a second, each second"},
         &set.own_gravity);
  v.bind({.name = "g_knockback",
          .fallback = "1000",
          .flags = con::kServer,
          .help = "How hard blows and blasts drive a player.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 100000,
          .values = "1000: the default; 0: not at all; 2000: twice as hard"},
         &set.knockback);
  v.bind({.name = "dmflags",
          .fallback = "0",
          .flags = con::kServer | con::kServerInfo,
          .help = "What a match leaves out.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .values = "0: nothing (the default); the sum of 8: falls hurt nobody; 32: steps are "
                    "silent; 64: guns are never reloaded"},
         &set.play_flags);
  v.bind({.name = "g_fastres",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether the revived are on their feet at once.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: they take two seconds (the default); 1: at once, guarded for as long as "
                    "g_fastResMsec says; 2: at once, guarded as after any start",
          .related = "g_fastResMsec"},
         &set.quick_revival);
  v.bind({.name = "g_fastResMsec",
          .fallback = "1000",
          .flags = con::kServer,
          .help = "Milliseconds nothing hurts a player who was revived at once.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 60000,
          .values = "1000: the default; a number of milliseconds",
          .related = "g_fastres"},
         &set.quick_guard_ms);
}

void add_fairness(con::Cvars& v, RtcwRulesSettings& set) {
  v.bind({.name = "g_antilag",
          .fallback = "0",
          .flags = con::kServer | con::kServerInfo,
          .help = "Whether rounds meet players where whoever fired saw them, however long the "
                  "way to the server.",
          .kind = con::CvarKind::boolean,
          .values = "0: where they are now (the default); 1: where they were seen"},
         &set.aims_at_seen);
  // As the remix's own settings are written.
  v.add_synonym("cr_items", "sv_wear");
  v.add_synonym("cr_physics", "sv_physics");
  v.add_synonym("cr_player_collision", "sv_body");
  v.add_synonym("cr_grapple", "sv_grapple");
  v.add_synonym("cr_techs", "sv_techs");
  v.add_synonym("sv_antilag", "g_antilag");  // as every other game's server has it
  v.bind({.name = "g_altStopwatchMode",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether a stopwatch match's sides change places at every round.",
          .kind = con::CvarKind::boolean,
          .values = "0: for the second round of two (the default); 1: at every round",
          .related = "g_gametype"},
         &set.swaps_always);
  v.bind({.name = "pmove_fixed",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether everyone's moves are cut into steps of one length, so that a jump is "
                  "as high at any frame rate.",
          .kind = con::CvarKind::boolean,
          .values = "0: as each machine makes them (the default); 1: steps of pmove_msec",
          .related = "pmove_msec"},
         &set.cuts_moves);
  v.bind({.name = "pmove_msec",
          .fallback = "8",
          .flags = con::kServer,
          .help = "Milliseconds of each step that moves are cut into.",
          .kind = con::CvarKind::integer,
          .min = 8,
          .max = 33,
          .values = "8: the default; to 33",
          .related = "pmove_fixed"},
         &set.step_ms);
  v.bind({.name = "g_smoothClients",
          .fallback = "1",
          .flags = con::kServer,
          .help = "Whether clients are told how the other players move, so that one whose next "
                  "place is late goes on for a moment instead of standing still.",
          .kind = con::CvarKind::boolean,
          .values = "0: only where they are; 1: how they move too (the default)"},
         &set.smooth_others);
  v.bind({.name = "g_scriptDebug",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether each step the map's script comes to is printed on the server's console, "
                  "for whoever builds a map.",
          .kind = con::CvarKind::boolean,
          .values = "0: no (the default); 1: a line each"},
         &set.tells_scripts);
  v.bind({.name = "URL",
          .fallback = "",
          .flags = con::kServer | con::kServerInfo,
          .help = "The server's page on the web, for browsers of servers to show.",
          .kind = con::CvarKind::text,
          .values = "\"\": none (the default); an address"},
         &set.web_page);
}

}  // namespace

void rtcw_match_settings_add(con::Cvars& v, RtcwRulesSettings& set) {
  add_waves(v, set);
  add_charges(v, set);
  add_talk(v, set);
  add_match(v, set);
  add_stages(v, set);
  add_lives(v, set);
  add_gate(v, set);
  add_bodies(v, set);
  add_fairness(v, set);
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
