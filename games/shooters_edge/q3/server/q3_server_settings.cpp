// Quake III Arena's rules as a runner, its settings and seats (q3_server.hpp): each of the
// game's own settings bound to the field the rules read, the physics worn, and a player's info,
// seat and hand.
//
// ge:summary Quake III Arena's runner: the settings bound, the physics worn, the players' seats
// ge:keywords q3 q3-server settings cvars sv_fps g_gametype weapon-hand user-info
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_server_test.cpp
#include "shooters_edge/q3/server/q3_server_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_server;

namespace detail::q3_server {

// THE SETTINGS: each one of the game's own names, bound to the field the rules read.
void bind_rules(con::Cvars& c, Q3Settings& set) {
  c.add({.name = "sv_wear",
         .fallback = "",
         .flags = con::kServer,
         .help = "Whose weapons the players fire in the game's own slots, with the rules for "
                 "hitting players those weapons bring, from the next map (classic remix).",
         .kind = con::CvarKind::text,
         .values = "\"\": the game's own (the default); q1: Quake's; q2: Quake II's; rtcw: Return "
                   "to Castle Wolfenstein's; se: Shooter's Edge's own, in the slots they have a "
                   "weapon for"});
  c.add({.name = "sv_grapple",
         .fallback = "",
         .flags = con::kServer,
         .help = "Whose grapple the players have, a hook on a cable that draws them to what it "
                 "bites, thrown by the key of +hook whatever weapon is up, from the next map "
                 "(classic remix).",
         .kind = con::CvarKind::text,
         .values = "\"\": the game's own, which lies only where a map puts it (the default); q2: "
                   "Quake II's in every match",
         .related = "sv_techs sv_wear"});
  c.add({.name = "sv_techs",
         .fallback = "",
         .flags = con::kServer,
         .help = "Whose techs lie on the map, four lasting powers of which a player carries one, "
                 "from the next map (classic remix).",
         .kind = con::CvarKind::text,
         .values = "\"\": none (the default); q2: Quake II's in every match but the ladder's",
         .related = "sv_grapple sv_wear"});
  c.add({.name = "sv_physics",
         .fallback = "",
         .flags = con::kServer,
         .help = "Whose physics the players' bodies take (running, friction, the air, swimming, "
                 "the slide along walls, the steps climbed and the ground found) (classic "
                 "remix).",
         .kind = con::CvarKind::text,
         .values = "\"\": the game's own (the default); q1: Quake's; q2: Quake II's; rtcw: Return "
                   "to Castle Wolfenstein's"});
  c.add({.name = "sv_body",
         .fallback = "",
         .flags = con::kServer,
         .help = "Whose boxes the players stand, crouch and lie dead in, so they fit through the "
                 "gaps and under the ceilings that game's players would, from the next map "
                 "(classic remix).",
         .kind = con::CvarKind::text,
         .values = "\"\": the game's own (the default); q1: Quake's, which never crouches; q2: "
                   "Quake II's; rtcw: Return to Castle Wolfenstein's"});
  c.add({.name = "bot_enable",
         .fallback = "1",
         .flags = con::kServer | con::kLatch,
         .help = "Whether bots may be added to the game, from the next map on.",
         .values = "0: no bots; 1: bots may be added (the default)",
         .related = "g_botsFile"});
  c.add({.name = "bot_minplayers",
         .fallback = "0",
         .flags = con::kServer | con::kServerInfo,
         .help = "Bots join or leave every ten seconds until the game, or each team, has this many "
                 "players.",
         .values = "0: no filling (the default); a count of players",
         .related = "g_spSkill"});
  c.add({.name = "bot_nochat",
         .fallback = "0",
         .flags = con::kServer,
         .help = "Whether the game's own bots keep from chatting.",
         .values = "0: they chat (the default); 1: they never do",
         .related = "bot_fastchat"});
  c.add({.name = "bot_thinktime",
         .fallback = "100",
         .flags = con::kServer | con::kCheat,
         .help = "Milliseconds between one of the game's own bots' thoughts.",
         .min = 1,
         .max = 200,
         .values = "100: the default; 1 to 200",
         .related = "bot_report"});
  c.add({.name = "bot_rocketjump",
         .fallback = "1",
         .flags = con::kServer,
         .help = "Whether the game's own bots blast jump, on their way and in a fight.",
         .values = "0: never; 1: when they hold what it takes (the default)",
         .related = "bot_thinktime"});
  c.add({.name = "bot_grapple",
         .fallback = "0",
         .flags = con::kServer,
         .help = "Whether the game's own bots throw the grappling hook along the ways a bot map "
                 "has for it, when they carry one.",
         .values = "0: never (the default); 1: they ride the hook's ways",
         .related = "bot_rocketjump"});
  c.add({.name = "bot_challenge",
         .fallback = "0",
         .flags = con::kServer,
         .help = "Whether the game's own bots turn smoothly instead of over-reacting, and an "
                 "accurate one locks its view on an enemy it has seen for a second.",
         .values = "0: off (the default); 1: harder bots",
         .related = "bot_thinktime"});
  c.add({.name = "bot_predictobstacles",
         .fallback = "1",
         .flags = con::kServer,
         .help = "Whether the game's own bots look ahead along their way for a door or lift to "
                 "open before they reach it.",
         .values = "1: they look ahead (the default); 0: they open it when they meet it",
         .related = "bot_thinktime"});
  c.add({.name = "bot_walls",
         .fallback = "0",
         .flags = con::kServer,
         .help = "Whether the game's own bots know which doors a button opens are shut, and go to "
                 "the button when what lies behind is the best there is for them.",
         .values = "0: they walk up to a shut door before they look for its button, as they always "
                   "did (the default); 1: they know",
         .related = "bot_predictobstacles"});
  c.add({.name = "bot_grenades",
         .fallback = "0",
         .flags = con::kServer,
         .help = "Whether the game's own bots work out where a grenade will burst before they fire "
                 "it, lob it over walls, and run from one about to go off.",
         .values = "0: they fire it straight at the enemy, as they always did (the default); 1: "
                   "they work it out",
         .related = "bot_rocketjump"});
  c.add({.name = "bot_unstick",
         .fallback = "0",
         .flags = con::kServer,
         .help = "Whether the game's own bots notice that they are stuck or going in rounds, and "
                 "try a side step, then another way, then another item.",
         .values = "0: they drop an item once something blocks them, as they always did (the "
                   "default); 1: they notice",
         .related = "bot_thinktime"});
  c.add({.name = "bot_reloadcharacters",
         .fallback = "0",
         .flags = con::kServer,
         .help = "Whether each of the game's own bots reads its character, weights and chat "
                 "files afresh instead of sharing those already read, from the next match.",
         .values = "0: shared (the default); 1: read for each bot",
         .related = "addbot"});
  c.add({.name = "bot_pause",
         .fallback = "0",
         .flags = con::kServer | con::kCheat,
         .help = "Whether the game's own bots stand still, doing nothing, where they are.",
         .values = "0: they play (the default); 1: they stand",
         .related = "bot_thinktime"});
  c.add({.name = "bot_report",
         .fallback = "0",
         .flags = con::kServer | con::kCheat,
         .help = "Whether each of the game's own bots shows what it is doing (leading, carrying, "
                 "its task) in its bot info string, for watching team play.",
         .values = "0: off (the default); 1: on",
         .related = "bot_thinktime"});
  c.add({.name = "bot_fastchat",
         .fallback = "0",
         .flags = con::kServer,
         .help = "Whether the game's own bots say every line they may, whatever their character.",
         .values = "0: by their character's chances (the default); 1: every time",
         .related = "bot_nochat"});
  c.add({.name = "g_spSkill",
         .fallback = "2",
         .flags = con::kServer | con::kLatch,
         .help = "The skill of the bots that fill the server and of the single player ladder.",
         .values = "1 to 5 (2 the default)",
         .related = "bot_minplayers"});
  c.add({.name = "g_botsFile",
         .fallback = "",
         .flags = con::kServer,
         .help = "The list of bots addbot and botlist read in place of the game's own.",
         .kind = con::CvarKind::text,
         .values = "\"\": scripts/bots.txt (the default); a file of the game's",
         .related = "bot_enable"});
  c.add({.name = "g_arenasFile",
         .fallback = "",
         .flags = con::kServer,
         .help = "The list of single player arenas read in place of the game's own.",
         .kind = con::CvarKind::text,
         .values = "\"\": scripts/arenas.txt (the default); a file of the game's",
         .related = "g_spSkill"});
  c.bind({.name = "g_podiumDist",
          .fallback = "80",
          .flags = con::kServer,
          .help = "How far in front of the view the single player winners' stand is put.",
          .values = "units (80 by default)",
          .related = "g_podiumDrop"},
         &set.podium_dist);
  c.bind({.name = "g_podiumDrop",
          .fallback = "70",
          .flags = con::kServer,
          .help = "How far below the view the single player winners' stand is put.",
          .values = "units (70 by default)",
          .related = "g_podiumDist"},
         &set.podium_drop);
  c.bind({.name = "g_gametype",
          .fallback = "0",
          .flags = con::kServer | con::kLatch,
          .help = "Which game is played, from the next map on.",
          .values = "0: free for all (the default); 1: tournament; 3: team deathmatch; 4: capture "
                    "the flag",
          .related = "fraglimit timelimit capturelimit"},
         &set.game_type);
  c.bind({.name = "fraglimit",
          .fallback = "20",
          .flags = con::kServer,
          .help = "The score that ends a match.",
          .values = "0: none; else the frags (a team's points) a match is played to (20 by "
                    "default)",
          .related = "timelimit capturelimit"},
         &set.frag_limit);
  c.bind({.name = "timelimit",
          .fallback = "0",
          .flags = con::kServer,
          .help = "The minutes a match lasts.",
          .values = "0: no limit (the default); else the minutes",
          .related = "fraglimit capturelimit"},
         &set.time_limit);
  c.bind({.name = "capturelimit",
          .fallback = "8",
          .flags = con::kServer,
          .help = "The flag captures that end a capture the flag match.",
          .values = "0: none; else the captures (8 by default)",
          .related = "fraglimit timelimit g_gametype"},
         &set.capture_limit);
  c.bind({.name = "dmflags",
          .fallback = "0",
          .flags = con::kServer,
          .help = "The match's rule switches, added together.",
          .values = "8: no falling damage; 16: everyone's field of view held at 90; 32: no "
                    "footsteps",
          .related = "g_gametype"},
         &set.dm_flags);
  c.bind({.name = "g_friendlyfire",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether a teammate's shots hurt.",
          .values = "0: they do not (the default); 1: they do",
          .related = "g_gametype"},
         &set.friendly_fire);
  c.bind({.name = "g_teamautojoin",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether a new player is put on the smaller team at once.",
          .values = "0: he watches until he picks (the default); 1: he joins",
          .related = "g_teamforcebalance"},
         &set.team_auto_join);
  c.bind({.name = "g_teamforcebalance",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether joining the larger team is refused.",
          .values = "0: any team may be joined (the default); 1: a team two up is closed",
          .related = "g_teamautojoin"},
         &set.team_force_balance);
  c.bind({.name = "g_dowarmup",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether a match starts with a warm-up.",
          .values = "0: it starts at once (the default; a tournament always warms up); 1: after "
                    "g_warmup seconds",
          .related = "g_warmup"},
         &set.do_warmup);
  c.bind({.name = "g_warmup",
          .fallback = "20",
          .flags = con::kServer,
          .help = "The seconds a warm-up counts down.",
          .values = "the seconds (20 by default)",
          .related = "g_dowarmup"},
         &set.warmup);
  c.bind({.name = "g_speed",
          .fallback = "320",
          .flags = con::kServer,
          .help = "How fast a player runs, units a second.",
          .values = "320 by default",
          .related = "g_gravity g_knockback"},
         &set.speed);
  c.bind({.name = "g_gravity",
          .fallback = "800",
          .flags = con::kServer,
          .help = "How hard everything falls, units a second each second.",
          .values = "800 by default; a map may name its own",
          .related = "g_speed"},
         &set.gravity);
  c.bind({.name = "g_knockback",
          .fallback = "1000",
          .flags = con::kServer,
          .help = "How hard a hit pushes whoever it strikes away from it.",
          .values = "1000: the default; 0: nobody is pushed; more: pushed harder",
          .related = "g_quadfactor"},
         &set.knockback);
  c.bind({.name = "g_quadfactor",
          .fallback = "3",
          .flags = con::kServer,
          .help = "What Quad Damage multiplies damage by.",
          .values = "3 by default",
          .related = "g_knockback"},
         &set.quad_factor);
  c.bind({.name = "g_weaponrespawn",
          .fallback = "5",
          .flags = con::kServer,
          .help = "The seconds before a taken weapon lies there again.",
          .values = "5: the default; N: that many seconds",
          .related = "g_weaponteamrespawn"},
         &set.weapon_respawn);
  c.bind({.name = "g_weaponteamrespawn",
          .fallback = "30",
          .flags = con::kServer,
          .help = "The seconds before a taken weapon lies there again in a team game.",
          .values = "30: the default; N: that many seconds",
          .related = "g_weaponrespawn"},
         &set.weapon_team_respawn);
  c.bind({.name = "g_forcerespawn",
          .fallback = "20",
          .flags = con::kServer,
          .help = "The seconds after which a dead player is put back without pressing.",
          .values = "0: never; 20 by default",
          .related = "g_inactivity"},
         &set.force_respawn);
  c.bind({.name = "g_inactivity",
          .fallback = "0",
          .flags = con::kServer,
          .help = "The seconds a player may stand idle before he is put out.",
          .values = "0: for ever (the default); else the seconds",
          .related = "g_forcerespawn"},
         &set.inactivity);
  c.bind({.name = "sv_talkdebt",
          .fallback = "0",
          .flags = con::kServer,
          .help = "How many seconds ahead of the clock a player may talk and call out.",
          .min = 0,
          .max = 3600,
          .values = "0: no limit (the default); N: a line costs a second, a voice line two; the "
                    "debt falls a second a second, and a line that would take it past N is refused",
          .related = "sv_floodprotect g_inactivity"},
         &set.talk.limit_s);
  c.bind({.name = "sv_antilag",
          .fallback = "0",
          .flags = con::kServer | con::kServerInfo,
          .help = "Whether a shot sees the others where the shooter saw them.",
          .min = 0,
          .max = 2,
          .values = "0: off (the default); 1: bullets, pellets, bolts, slugs and the gauntlet; 2: "
                    "the same",
          .related = "sv_antilag_max sv_antilag_cover cl_antilag"},
         &set.antilag);
  c.bind({.name = "sv_antilag_max",
          .fallback = "500",
          .flags = con::kServer,
          .help = "How far back a shot may see the others, in milliseconds.",
          .min = 0,
          .max = 1000,
          .values = "0: as far as the history goes; 1..1000: that many (500 the default)",
          .related = "sv_antilag"},
         &set.antilag_max);
  c.bind({.name = "sv_antilag_cover",
          .fallback = "1",
          .flags = con::kServer,
          .help = "Whether a player who has reached cover from the shooter since he saw him is "
                  "safe from the shot.",
          .values = "0: he is hit where he was seen; 1: he is safe (the default)",
          .related = "sv_antilag"},
         &set.antilag_cover);
  c.bind({.name = "pmove_fixed",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether every player's move runs in steps of one length.",
          .values = "0: a step a command (the default); 1: steps of pmove_msec",
          .related = "pmove_msec"},
         &set.pmove_fixed);
  c.bind({.name = "pmove_msec",
          .fallback = "8",
          .flags = con::kServer,
          .help = "The length of a fixed step of the move, ms.",
          .values = "8 by default (8 to 33)",
          .related = "pmove_fixed"},
         &set.pmove_msec);
  c.bind({.name = "g_allowvote",
          .fallback = "1",
          .flags = con::kServer,
          .help = "Whether players may call votes.",
          .values = "0: they may not; 1: they may (the default)",
          .related = "g_gametype"},
         &set.allow_vote);
  c.bind({.name = "g_maxgameclients",
          .fallback = "0",
          .flags = con::kServer | con::kLatch,
          .help = "The most players a match takes; whoever joins after may only watch. From the "
                  "next map on.",
          .min = 0,
          .max = 64,
          .values = "0: as many as there are seats (the default)",
          .related = "sv_maxclients"},
         &set.max_game_clients);
  c.bind({.name = "g_synchronousclients",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Whether every player's move is run in the server's own frame instead of as "
                  "the player's commands arrive: for recording a match on the server.",
          .values = "0: as commands arrive (the default); 1: in the server's frame",
          .related = "g_smoothclients pmove_fixed"},
         &set.synchronous_clients);
  c.bind({.name = "g_smoothclients",
          .fallback = "1",
          .flags = con::kServer,
          .help = "Whether other players are told a place carried on from a player's last "
                  "command, so a player with a slow link moves evenly for them.",
          .values = "0: where the last command left the player; 1: carried on (the default)",
          .related = "g_synchronousclients"},
         &set.smooth_clients);
  c.bind({.name = "g_blood",
          .fallback = "1",
          .flags = con::kServer,
          .help = "Whether a body hit hard enough comes apart.",
          .values = "0: never; 1: it does (the default)",
          .related = "g_knockback"},
         &set.blood);
  c.add_synonym("com_blood", "g_blood");  // the name the game's own configs set it by
  c.bind({.name = "g_debugmove",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Prints what each player's move met: a wall it was stuck in, a drop walked "
                  "off, a throw off the ground, ground too steep, a landing, a step climbed.",
          .values = "0: nothing (the default); 1: a line for each, numbered by the move",
          .related = "g_debugdamage"},
         &set.debug_move);
  c.bind({.name = "g_debugdamage",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Prints every hit on a player: the time, the player, the health before, the "
                  "damage taken and what the armour kept.",
          .values = "0: nothing (the default); 1: a line a hit",
          .related = "g_debugmove"},
         &set.debug_damage);
  c.bind({.name = "g_listentity",
          .fallback = "0",
          .flags = con::kServer,
          .help = "Prints the whole entity table once, a slot a line, then turns itself off.",
          .values = "0: nothing (the default); 1: the table at the next frame",
          .related = "g_debugmove"},
         &set.list_entities);
  c.bind({.name = "gamedate",
          .fallback = shooters_edge::net::kProgramVersion,
          .flags = con::kReadOnly,
          .help = "The build of the rules the server runs, told as each map starts.",
          .kind = con::CvarKind::text,
          .values = "set by the program"},
         &set.game_date);
  c.bind({.name = "g_password",
          .fallback = "",
          .flags = con::kServer,
          .help = "The word a player must give to be let in.",
          .kind = con::CvarKind::text,
          .values = "empty: none (the default)",
          .related = "g_banips"},
         &set.password);
  c.bind({.name = "g_motd",
          .fallback = "",
          .flags = con::kServer,
          .help = "A line every player reads on joining.",
          .kind = con::CvarKind::text,
          .values = "any text",
          .related = "g_password"},
         &set.motd);
  c.bind({.name = "nextmap",
          .fallback = "",
          .flags = con::kServer,
          .help = "What the server runs when a match ends.",
          .kind = con::CvarKind::text,
          .values = "a console line, most often map and a name; empty: the same map again",
          .related = "fraglimit timelimit"},
         &set.next_map);
  c.bind({.name = "g_banips",
          .fallback = "",
          .flags = con::kServer,
          .help = "The addresses kept out, as the rules write them.",
          .kind = con::CvarKind::text,
          .values = "addresses with a space after each; * stands for any number",
          .related = "g_filterban"},
         &set.ban_ips);
  c.bind({.name = "g_filterban",
          .fallback = "1",
          .flags = con::kServer,
          .help = "Whether the listed addresses are the ones kept out.",
          .values = "0: only they are let in; 1: they are kept out (the default)",
          .related = "g_banips"},
         &set.filter_ban);
}

// The runner's own beside them: its frame rate and its seats.
void add_settings(Q3Server& s) {
  Q3Settings& set = s.game.set;
  con::Cvars& c = s.cvars;
  bind_rules(c, set);
  c.bind({.name = "sv_fps",
          .fallback = "20",
          .flags = con::kServer,
          .help = "The rules' frames a second.",
          .min = 10,
          .max = 125,
          .values = "20 by default",
          .related = "sv_maxclients"},
         &s.fps);
  c.bind({.name = "sv_maxclients",
          .fallback = "8",
          .flags = con::kServer | con::kLatch,
          .help = "How many players the server seats, from the next map on.",
          .min = 1,
          .max = sh::kMaxClients,
          .values = "8 by default",
          .related = "sv_fps"},
         &set.max_clients);
}

// THE PLAYERS' INFO: the pairs the host keeps, as the one text the rules read.
std::string info_text(const ClientInfo& c) {
  std::string text;
  for (const auto& [key, value] : c.userinfo) {
    text += '\\';
    text += key;
    text += '\\';
    text += value;
  }
  if (c.spectator && ge::gen3::info_get(text, "team").empty()) text += "\\team\\s";
  return text;
}

void set_pair(ClientInfo& c, const std::string& key, const std::string& value) {
  for (auto& [k, v] : c.userinfo)
    if (k == key) {
      v = value;
      return;
    }
  c.userinfo.emplace_back(key, value);
}

bool seated(const Q3Server& s, int slot) {
  return slot >= 0 && slot < sh::kMaxClients && s.clients[slot].active;
}
bool playing(const Q3Server& s, int slot) {
  return s.map != nullptr && seated(s, slot) &&
         s.game.clients[slot].pers.connected != Q3Connected::no;
}

// His info's settings that are his hand's.
void read_hand_settings(Q3Server& s, int slot) {
  s.hands[slot].autoswitch = ge::gen3::info_get(s.game.user_info[slot], "cg_autoswitch") != "0";
}

// A seated player asks the rules in and, let in, begins; refused, he is dropped with the reason.
void let_in(Q3Server& s, int slot, bool first_time) {
  ClientInfo& c = s.clients[slot];
  s.game.user_info[slot] = info_text(c);
  const std::string refusal = q3_client_connect(s.game, slot, first_time, c.bot);
  if (!refusal.empty()) {
    s.console.push_back("Slot " + std::to_string(slot) + " was refused: " + refusal);
    c.drop = true;
    s.begin_at[slot] = 0;
    return;
  }
  if (!first_time) s.begin_at[slot] = 0;  // through a map change it enters with the others
  if (s.begin_at[slot] == 0) q3_client_begin(s.game, slot);  // else q3_begin_bots, at its time
  s.hands[slot] = Q3Hand{};
  s.hands[slot].command_time = s.time_ms;
  read_hand_settings(s, slot);
}

// THE WEAPON IN HAND.

// A shared command's impulse, in the series' own numbers: 1 to 9 a weapon, 10 the next, 12 the
// one before.
constexpr int kImpulseNext = 10, kImpulseBefore = 12;

void keep_hand(Q3Hand& hand, const gc::Q3PlayerState& ps, int impulse) {
  gc::q3_hand_look(hand.choice, ps, hand.autoswitch);
  if (impulse == kImpulseNext || impulse == kImpulseBefore)
    gc::q3_hand_step(hand.choice, ps, impulse == kImpulseNext ? 1 : -1);
  else if (impulse > gc::kQ3WeaponNone && impulse < kImpulseNext)
    gc::q3_hand_pick(hand.choice, ps, impulse);
}

int8_t axis(int units) {
  return static_cast<int8_t>(std::clamp(units * 127 / kFullPush, -127, 127));
}

}  // namespace detail::q3_server

}  // namespace shooters_edge::server
