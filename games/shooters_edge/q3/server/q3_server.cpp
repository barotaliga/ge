// Quake III Arena's rules as a runner (q3_server.hpp states the rules): the settings a server's
// console sets, a map started and settled, the players' slots, their commands made the game's
// own, the rules frame on the level's clock, what the rules sent turned into the sink's events
// and the pending map change, and the world the host reads.
//
// ge:summary Quake III Arena's runner: settings, the map started, commands, the frame, the world
// ge:keywords q3 q3-server q3-runner runner-calls fill-world settings cvars sv_fps g_gametype
// ge:keywords weapon-hand command-convert map-restart nextmap clientkick
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_server_test.cpp
#include "shooters_edge/q3/server/q3_server.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/q3/server/q3_bot_fill.hpp"
#include "shooters_edge/q3/server/q3_brain.hpp"
#include "shooters_edge/q3/server/q3_brush_collide.hpp"
#include "shooters_edge/q3/server/q3_lines.hpp"
#include "shooters_edge/q3/server/q3_mod_host.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/server/rules_world.hpp"

namespace shooters_edge::server {

namespace con = ge::console;

namespace {

constexpr uint32_t kEveryone = 0xffffffffu;
// A full push of the shared command's axis, units a second.
constexpr int kFullPush = 400;
// How far a player's own clock may run from the level's, ms: behind it and ahead of it.
constexpr int32_t kClockBehindMs = 1000, kClockAheadMs = 200;
// A map settles for three frames of this length before anyone is let in.
constexpr int32_t kSettleFrames = 3, kSettleMs = 100;
// A view's angle is 16 bits of a turn; a client that takes a turned view sends it back within
// this much of it (a view may reach it in 256ths of a turn).
constexpr int32_t kTurnMask = 65535, kTakenWithin = 256;

Q3Server& of(void* r) { return *static_cast<Q3Server*>(r); }

// THE SETTINGS: each one of the game's own names, bound to the field the rules read.
void bind_rules(con::Cvars& c, Q3Settings& set) {
  c.add({.name = "sv_wear",
         .fallback = "",
         .flags = con::kServer,
         .help = "Whose weapons the players fire in the game's own slots, with the rules for "
                 "hitting players those weapons bring, from the next map (classic remix).",
         .kind = con::CvarKind::text,
         .values = "\"\": the game's own (the default); q1: Quake's; q2: Quake II's"});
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
          .help = "How hard a hit pushes.",
          .values = "1000 by default; 0: nobody is pushed",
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
          .values = "5 by default",
          .related = "g_weaponteamrespawn"},
         &set.weapon_respawn);
  c.bind({.name = "g_weaponteamrespawn",
          .fallback = "30",
          .flags = con::kServer,
          .help = "The same in a team game.",
          .values = "30 by default",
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
  c.add({.name = "sv_physics",
         .fallback = "",
         .flags = con::kServer,
         .help = "Whose physics the players' bodies take (running, friction, the air, swimming, "
                 "the slide along walls, the steps climbed and the ground found), from the next "
                 "map (classic remix).",
         .kind = con::CvarKind::text,
         .values = "\"\": the game's own (the default); q1: Quake's; q2: Quake II's"});
}

// The physics the players take from this map on (`sv_physics`), and the trace's rules that go
// with its collision set, whatever family the map is.
void wear_physics(Q3Server& s) {
  Q3Settings& set = s.game.set;
  const profiles::Q3Physics* worn = profiles::q3_physics_as(s.cvars.find("sv_physics")->value);
  set.feel = worn != nullptr ? worn->feel : gc::Q3Feel{};
  set.worn_speed = worn != nullptr ? static_cast<float>(worn->speed) : 0;
  set.collision = worn != nullptr ? sh::collision_by_number(worn->collision) : nullptr;
  s.tracer->set_rules((set.collision != nullptr ? *set.collision : sh::q3_collision()).trace_rules);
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
  if (c.spectator && q3_info_get(text, "team").empty()) text += "\\team\\s";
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
  s.hands[slot].autoswitch = q3_info_get(s.game.user_info[slot], "cg_autoswitch") != "0";
}

// A seated player asks the rules in and, let in, begins; refused, he is dropped with the reason.
void let_in(Q3Server& s, int slot, bool first_time) {
  ClientInfo& c = s.clients[slot];
  s.game.user_info[slot] = info_text(c);
  const std::string refusal = q3_client_connect(s.game, slot, first_time, c.bot);
  if (!refusal.empty()) {
    s.console.push_back("Slot " + std::to_string(slot) + " was refused: " + refusal);
    c.drop = true;
    return;
  }
  q3_client_begin(s.game, slot);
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

// WHAT THE RULES SENT.

std::string_view unquoted(std::string_view text) {
  while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
  if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
    return text.substr(1, text.size() - 2);
  return text;
}

void tell(Q3Server& s, int32_t client, EventKind kind, int level, std::string text) {
  NetEvent ev;
  ev.kind = kind;
  ev.to = client < 0 ? kEveryone : client < 32 ? 1u << client : 0;
  ev.reliable = true;
  ev.level = level;
  ev.text = std::move(text);
  ev.time = s.time_ms * 0.001;
  s.out.events.push_back(std::move(ev));
  s.out.events_total++;
}

void pass_on(Q3Server& s, Q3ClientText text) {
  const std::string_view line = text.text;
  const size_t cut = std::min(line.find(' '), line.size());
  const std::string_view word = line.substr(0, cut), rest = unquoted(line.substr(cut));
  if (word == "print")
    tell(s, text.client, EventKind::print, 2, std::string(rest));
  else if (word == "cp")
    tell(s, text.client, EventKind::centerprint, 0, std::string(rest));
  else if (word == "chat" || word == "tchat")
    tell(s, text.client, EventKind::print, 3, std::string(rest) + "\n");
  s.sent.push_back(std::move(text));
}

// A setting's text for `vstr` ("" when there is none by the name).
std::string setting_text(const Q3Server& s, std::string_view name) {
  const con::Cvar* held = s.cvars.find(name);
  return held != nullptr ? held->value : std::string();
}

// `set <name> <words...>`: the words are one value, and a name nobody registered becomes a
// setting of the config's own. A rotation keeps its lines in such settings, and each line names
// the next (`set nextmap vstr d2`).
void make_setting(Q3Server& s, const std::vector<std::string_view>& words) {
  std::string value(words[2]);
  for (size_t i = 3; i < words.size(); ++i) value.append(" ").append(words[i]);
  s.cvars.set(words[1], value, con::Source::local, true);
}

// A RESTART ASKED BY NAME (`map_restart [seconds]`): with seconds to wait (5 when none are
// named) the count is told on the warm-up's clock and the frame that passes it makes the
// change; with none, or when matches open with a warm-up of their own, the change is made now.
// One asked while another waits is dropped. True when the change is made.
template <typename Words>
bool ask_restart(Q3Server& s, const Words& words) {
  constexpr int32_t kUsualWaitS = 5;
  if (s.restart_at != 0) return false;
  const int32_t wait_s = words.size() > 1 ? std::max(0, q3_read_int(words[1])) : kUsualWaitS;
  if (wait_s > 0 && !s.game.set.do_warmup) {
    s.restart_at = s.time_ms + wait_s * 1000;
    s.game.config[kQ3CsWarmup] = std::to_string(s.restart_at);
    s.game.config_changed.push_back(kQ3CsWarmup);
    return false;
  }
  s.pending_map = s.map_name;
  s.pending_change = MapChange::restart;
  return true;
}

// A map asked by name: `devmap` is the map with the cheats on, `map` with them off.
void ask_map(Q3Server& s, std::string_view word, std::string_view name, MapChange change) {
  s.cvars.set("sv_cheats", word == "devmap" ? "1" : "0", con::Source::local);
  s.pending_map = std::string(name);
  s.pending_change = change;
}

// `kick <name>`: whoever plays under that name is dropped (letters' case and colours aside),
// `all` everyone. False when nobody was.
bool kick_named(Q3Server& s, std::string_view name) {
  const std::string wanted = q3_clean_text(name);
  bool any = false;
  for (int n = 0; n < sh::kMaxClients; ++n) {
    if (!seated(s, n)) continue;
    if (wanted != "all" && !q3_same_text(q3_clean_text(s.game.clients[n].pers.name), wanted))
      continue;
    any = true;
    if (s.clients[n].own_bot)  // a mod's bot leaves as the mod lets its bots go
      q3_mod_drop_bot(s.game, n, "was kicked");
    else
      s.clients[n].drop = true;
  }
  return any;
}

// One command the rules asked of the server's console. `closing`: it came of the line a match's
// end runs, so a map it names follows this one as the next level. True when it changes the map.
bool run_command(Q3Server& s, std::string_view line, bool closing) {
  const std::vector<std::string_view> words = q3_split_words(line);
  if (words.empty()) return false;
  const bool sets = words[0] == "set" || words[0] == "seta" || words[0] == "sets";
  if (words[0] == "map_restart") return ask_restart(s, words);
  if ((words[0] == "map" || words[0] == "devmap") && words.size() > 1) {
    ask_map(s, words[0], words[1], closing ? MapChange::change_level : MapChange::new_game);
    return true;
  }
  if (words[0] == "postgame") {  // the single-player report, for the menu that shows it
    s.postgame = std::string(line);
  } else if (words[0] == "clientkick" && words.size() > 1) {
    if (const int32_t n = q3_read_int(words[1]); seated(s, n) && s.clients[n].own_bot)
      q3_mod_drop_bot(s.game, n, "was kicked");
    else if (seated(s, n))
      s.clients[n].drop = true;
  } else if (words[0] == "kick" && words.size() > 1) {
    kick_named(s, words[1]);
  } else if (sets && words.size() > 2) {
    make_setting(s, words);
  } else if (words.size() > 1 && s.cvars.find(words[0]) != nullptr) {
    s.cvars.set(words[0], words[1], con::Source::local);
  } else {
    s.console.push_back("The rules asked for \"" + std::string(line) +
                        "\", which this server does not run.");
  }
  return false;
}

// One line the rules asked of the server's console (q3_lines.hpp: its commands, a setting's
// text run for `vstr`). The line a match's end runs always ends in a level: the same map again
// when nothing it came to names one.
void run_asked(Q3Server& s, std::string_view line) {
  const std::vector<std::string_view> asked = q3_split_words(line);
  const bool closing = asked.size() == 2 && asked[0] == "vstr" && asked[1] == "nextmap";
  bool changed = false;
  const bool ended = q3_run_line(
      line, [&s](std::string_view name) { return setting_text(s, name); },
      [&](std::string_view one) { changed = run_command(s, one, closing) || changed; });
  if (!ended)
    s.console.push_back("The line \"" + std::string(line) +
                        "\" runs itself without end. What was left of it was dropped.");
  if (closing && !changed) {
    s.pending_map = s.map_name;
    s.pending_change = MapChange::change_level;
  }
}

// Everything the rules left for their server since it last looked.
void drain(Q3Server& s) {
  q3_brain_hear(s);
  if (!s.own) return;  // a borrowed match's owner carries what the rules ask
  Q3Game& g = s.game;
  for (Q3ClientText& text : g.out) pass_on(s, std::move(text));
  g.out.clear();
  g.out_heard = 0;
  while (s.console_read < g.console.size()) {
    const std::string asked = g.console[s.console_read++];
    run_asked(s, asked);  // a vote's line may hold several, a semicolon between
  }
  for (const Q3ClientText& gone : g.drops) {
    if (!seated(s, gone.client)) continue;
    s.clients[gone.client].drop = true;
    tell(s, gone.client, EventKind::print, 2, gone.text + "\n");
  }
  g.drops.clear();
  for (size_t at = 0; at < g.printed.size();) {
    const size_t stop = std::min(g.printed.find('\n', at), g.printed.size());
    if (stop > at) s.console.push_back(g.printed.substr(at, stop - at));
    at = stop + 1;
  }
  g.printed.clear();
  if (!g.fault.empty() && s.stop_reason.empty()) s.stop_reason = g.fault;
}

// THE WORLD.

int model_of(Q3Server& s, std::string_view name) {
  if (name.empty()) return 0;
  const auto found = std::find(s.models.begin(), s.models.end(), name);
  if (found != s.models.end()) return static_cast<int>(found - s.models.begin());
  s.models.emplace_back(name);
  return static_cast<int>(s.models.size()) - 1;
}

// The model list: no model, the map's inline models, each item's, a player's, the shots'.
void fill_lists(Q3Server& s) {
  s.models.assign(1, "");
  for (size_t i = 1; i < s.map->models.size(); ++i) s.models.push_back("*" + std::to_string(i));
  const std::span<const gc::Q3Item> items = gc::q3_items(s.game.set.team_arena);
  s.item_models.assign(items.size(), 0);
  for (size_t i = 1; i < items.size(); ++i) s.item_models[i] = model_of(s, items[i].models[0]);
  s.player_model = model_of(s, "models/players/sarge/lower.md3");
  s.rocket_model = model_of(s, "models/ammo/rocket/rocket.md3");
  s.grenade_model = model_of(s, "models/ammo/grenade1.md3");
  s.sounds.assign(1, "");
  for (int i = 1; i < kQ3MaxSounds; ++i)
    if (!s.game.config[kQ3CsSounds + i].empty()) s.sounds.push_back(s.game.config[kQ3CsSounds + i]);
  RulesWorld& w = s.world;
  w.map_name = s.map_name;
  w.map_title = s.game.config[kQ3CsMessage];
  w.models = s.models;
  w.sounds = s.sounds;
  w.max_clients = s.game.level.max_clients;
  w.entities.assign(static_cast<size_t>(gc::kQ3MaxEntities) + 1, WorldEntity{});
}

sh::WorldShot shot_of(int32_t weapon) {
  switch (weapon) {
    case gc::kQ3RocketLauncher:
      return sh::WorldShot::rocket;
    case gc::kQ3GrenadeLauncher:
      return sh::WorldShot::grenade;
    case gc::kQ3PlasmaGun:
      return sh::WorldShot::bolt;
    case gc::kQ3Bfg:
      return sh::WorldShot::ball;
    default:
      return sh::WorldShot::none;
  }
}

void fill_entity(const Q3Server& s, const Q3Ent& e, WorldEntity& row) {
  row = {};
  if (!e.in_use) return;
  const int32_t now = s.time_ms;
  row.free = false;
  row.origin = e.r.origin;
  row.angles = e.r.angles;
  row.velocity = gc::q3_rate_at(e.s.pos, now);
  row.mins = e.r.mins;
  row.maxs = e.r.maxs;
  row.absmin = e.r.absmin;
  row.absmax = e.r.absmax;
  row.health = static_cast<float>(e.health);
  row.waterlevel = e.water_level;
  const bool unseen = (e.s.flags & gc::kQ3EfNoDraw) || (e.r.sv_flags & kQ3SvNoClient);
  if (e.s.type == gc::kQ3KindItem) {
    const int model = s.item_models[static_cast<size_t>(e.item)];
    row.turns = true;
    if (!unseen) {
      row.modelindex = model;
    } else if (e.think == Q3Think::item_respawn && e.next_think > now) {
      row.back_in = static_cast<float>(e.next_think - now) * 0.001f;
      row.back_model = model;
    }
  } else if (e.s.type == gc::kQ3KindMissile) {
    row.shot = shot_of(e.s.weapon);
    row.modelindex = row.shot == sh::WorldShot::rocket    ? s.rocket_model
                     : row.shot == sh::WorldShot::grenade ? s.grenade_model
                                                          : 0;
  } else if (e.r.brush_model && !unseen) {
    row.modelindex = e.s.model;  // inline model N is the list's Nth
  }
}

void fill_player(const Q3Server& s, int slot, WorldClient& wc, WorldEntity& row) {
  const ClientInfo& c = s.clients[slot];
  wc.active = c.active;
  wc.spectator = c.spectator;
  wc.bot = c.bot;
  wc.userid = c.userid;
  wc.userinfo = c.userinfo;
  wc.name.clear();
  for (const auto& [k, v] : c.userinfo)
    if (k == "name") wc.name = v;
  wc.ping_ms = c.ping_ms;
  wc.entered_at = c.entered_at;
  wc.numbers = {};
  if (!playing(s, slot)) return;
  const Q3Client& cl = s.game.clients[slot];
  const gc::Q3PlayerState& ps = cl.ps;
  const Q3Ent& e = s.game.ents[slot];
  wc.spectator = cl.sess.team == gc::kQ3TeamSpectator;
  PlayerNumbers& n = wc.numbers;
  n.health = static_cast<float>(ps.stats[gc::kQ3StatHealth]);
  n.armour = static_cast<float>(ps.stats[gc::kQ3StatArmor]);
  n.armour_type = 0.66f;
  const int shown[4] = {gc::kQ3Shotgun, gc::kQ3Machinegun, gc::kQ3RocketLauncher, gc::kQ3PlasmaGun};
  for (int k = 0; k < 4; ++k) n.ammo[k] = static_cast<float>(ps.ammo[shown[k]]);
  n.current_ammo = static_cast<float>(ps.ammo[ps.weapon]);
  n.held = int32_t{1} << ps.weapon;
  n.carried = ps.stats[gc::kQ3StatWeapons];
  n.weapon = static_cast<float>(n.held);
  for (int k = 1; k < gc::kQ3WeaponCount; ++k) n.stock[k - 1] = static_cast<float>(ps.ammo[k]);
  n.frags = static_cast<float>(ps.persistant[gc::kQ3PersScore]);
  n.view_z = static_cast<float>(ps.view_height);
  // His row is his own state, newer than his entity's by the commands run since the frame.
  row.origin = gc::q3_vec(ps.origin);
  row.velocity = gc::q3_vec(ps.velocity);
  row.view_angles = gc::q3_vec(ps.view_angles);
  row.angles = {0, ps.view_angles[1], 0};
  row.absmin = row.origin + row.mins;
  row.absmax = row.origin + row.maxs;
  row.flags = ps.ground_entity != gc::kQ3EntityNone ? sh::kFlagOnGround : 0;
  row.health = n.health;
  const bool seen = e.r.linked && !wc.spectator && !(e.s.flags & gc::kQ3EfNoDraw);
  row.modelindex = seen ? s.player_model : 0;
  const bool armed = seen && n.health > 0 && ps.weapon > gc::kQ3WeaponNone;
  row.carried_model =
      armed ? s.item_models[static_cast<size_t>(gc::q3_find_item(gc::kQ3ItemWeapon, ps.weapon))]
            : 0;
}

void fill_rows(Q3Server& s) {
  RulesWorld& w = s.world;
  w.time = s.time_ms * 0.001;
  w.paused = s.paused;
  w.entity_count = s.game.level.entity_count + 1;
  for (int32_t n = 0; n < s.game.level.entity_count; ++n)
    fill_entity(s, s.game.ents[n], w.entities[static_cast<size_t>(n) + 1]);
  for (int slot = 0; slot < sh::kMaxClients; ++slot)
    fill_player(s, slot, w.clients[slot], w.entities[static_cast<size_t>(slot) + 1]);
}

// THE VIEWS THE RULES TURNED since the last look: a player's delta angles moved, so the view his
// next command gets is no longer the one it names.
void note_turns(Q3Server& s) {
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {
    if (!playing(s, slot)) {
      s.alive[slot] = false;
      continue;
    }
    const Q3Client& cl = s.game.clients[slot];
    const bool living = cl.sess.team != gc::kQ3TeamSpectator && cl.ps.stats[gc::kQ3StatHealth] > 0;
    Q3Hand& hand = s.hands[slot];
    for (int k = 0; k < 3; ++k) hand.delta[k] = static_cast<int16_t>(cl.ps.delta_angles[k]);
    if (!std::equal(hand.delta_seen, hand.delta_seen + 3, cl.ps.delta_angles)) {
      sh::Vec3f view;
      float* const axes[3] = {&view.x, &view.y, &view.z};
      for (int k = 0; k < 3; ++k) {
        hand.delta_seen[k] = cl.ps.delta_angles[k];
        hand.forced_angles[k] = (cl.pers.cmd.angles[k] + cl.ps.delta_angles[k]) & kTurnMask;
        *axes[k] = gc::q3_short_to_angle(hand.forced_angles[k]);
      }
      if (s.opt.clients_take_view) {
        hand.forced = true;
        s.turns[slot] = {true, s.alive[slot] && living, view};
      }
    }
    s.alive[slot] = living;
  }
}

// THE LOOP'S POOL's trace (`sh::Server::world_trace`): the map and its movers as a shot meets them,
// the hit as its row (0 the map) or -1.
sh::HullTrace pool_trace(const void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                         sh::Vec3f end) {
  const auto& s = *static_cast<const Q3Server*>(ctx);
  const gc::Q3Trace t = q3_trace(s.game.space, s.game.ents, start, mins, maxs, end,
                                 gc::kQ3EntityNone, gc::kQ3MaskSolid);
  sh::HullTrace tr;
  tr.allsolid = t.all_solid;
  tr.startsolid = t.start_solid;
  tr.inopen = !t.all_solid;
  tr.fraction = t.fraction;
  tr.endpos = t.all_solid ? start : t.end;
  tr.plane.normal = t.normal;
  tr.plane.dist = t.normal.x * t.end.x + t.normal.y * t.end.y + t.normal.z * t.end.z;
  tr.plane.type = sh::plane_type(t.normal);
  tr.ent = t.entity == gc::kQ3EntityWorld ? 0 : t.entity == gc::kQ3EntityNone ? -1 : t.entity + 1;
  return tr;
}

// The rows copied into the loop's pool, which the shared bots read by slot (a player at his slot
// and one): his view's height, his seat, and the map traced through its brushes and movers.
void mirror_pool(Q3Server& s) {
  const RulesWorld& w = s.world;
  if (s.sv.edicts.size() < w.entities.size()) s.sv.edicts.resize(w.entities.size());
  s.sv.time = s.time_ms * 0.001;
  if (s.tracer != nullptr) {
    const ge::brush::Model& m = s.map->models[0];
    s.world_solid = sh::brushes_solid(*s.tracer, 0, {}, {m.mins[0], m.mins[1], m.mins[2]},
                                      {m.maxs[0], m.maxs[1], m.maxs[2]});
    s.sv.brushes = &s.world_solid;
    s.sv.world_ctx = &s;
    s.sv.world_trace = &pool_trace;
  }
  pool_from_rows(w, s.sv);
  if (s.sv.clients.size() < size_t(sh::kMaxClients)) s.sv.clients.resize(sh::kMaxClients);
  for (int i = 0; i < sh::kMaxClients; i++) {
    const WorldClient& c = w.clients[i];
    s.sv.edicts[size_t(i) + 1].view_ofs = {0, 0, c.numbers.view_z};
    sh::ClientSlot& slot = s.sv.clients[size_t(i)];
    slot.active = c.active;
    slot.spectator = c.spectator;
    slot.bot = c.bot;
    slot.last_sequence = s.hands[i].last_sequence;
  }
}

void after_call(Q3Server& s) {
  drain(s);
  note_turns(s);
  fill_rows(s);
  mirror_pool(s);
}

// THE CALLS.

bool q3_start(void* r, const MapSpec& map, std::string& error) {
  Q3Server& s = of(r);
  if (map.brushes == nullptr) {
    error = "Quake III Arena's rules cannot start map '" + map.name +
            "': it has no brushes (MapSpec::brushes). Read the map with brush::read_bsp and "
            "pass it whole.";
    return false;
  }
  const bool restart = s.map != nullptr && map.name == s.map_name;
  if (s.map != nullptr) q3_game_end(s.game);  // each player's session put by for this start
  s.cvars.apply_latched();
  s.game.set.cheats = s.cvars.cheats();  // the console's sv_cheats, as it stands at a map's start
  q3_read_item_settings(s.cvars, s.game.set);
  s.sv.set.maxclients = s.game.set.max_clients;
  s.map = map.brushes;
  s.tracer = std::make_unique<ge::brush::BrushTracer>(*s.map);
  wear_physics(s);
  s.map_name = map.name;
  s.game.set.map_name = map.name;
  s.pending_map.clear();
  s.restart_at = 0;
  s.stop_reason.clear();
  s.console_read = 0;
  s.game.console.clear();
  s.entities = map.entities;
  const std::string_view entities = map.entities.empty() ? s.map->entity_text : map.entities;
  q3_game_start(s.game, entities, q3_brush_collide(*s.tracer), s.time_ms, s.opt.seed + s.starts++,
                restart);
  for (int i = 0; i < kSettleFrames && s.game.fault.empty(); ++i)
    q3_game_frame(s.game, s.time_ms += kSettleMs);
  s.host_ms = s.time_ms;
  if (!s.game.fault.empty()) {
    error = "Quake III Arena's rules cannot play map '" + map.name + "': " + s.game.fault;
    return false;
  }
  fill_lists(s);
  for (int slot = 0; slot < sh::kMaxClients; ++slot)  // whoever sat through the change
    if (s.clients[slot].active && !s.clients[slot].own_bot) let_in(s, slot, false);
  q3_ladder_start(s, restart);
  after_call(s);
  return true;
}

// A player seated in `slot` under `name` with `info`'s pairs, let in when a map plays.
void seat(Q3Server& s, int slot, const std::string& name, bool spectator, bool bot,
          const Q3InfoPairs& info) {
  if (slot < 0 || slot >= sh::kMaxClients) return;
  ClientInfo& c = s.clients[slot];
  if (c.active && c.bot == bot) {  // seated again after a map change: the slot is his
    for (const auto& [key, value] : info) set_pair(c, key, value);
    set_pair(c, "name", name);
    if (playing(s, slot)) {
      s.game.user_info[slot] = info_text(c);
      read_hand_settings(s, slot);
      q3_client_userinfo_changed(s.game, slot);
      after_call(s);
    }
    return;
  }
  c = ClientInfo{};
  c.active = true;
  c.spectator = spectator;
  c.bot = bot;
  c.userid = s.next_userid++;
  c.entered_at = s.time_ms * 0.001;
  for (const auto& [key, value] : info) set_pair(c, key, value);
  set_pair(c, "name", name);
  if (s.map == nullptr) return;  // let in when the map starts
  let_in(s, slot, true);
  after_call(s);
}

void q3_connect(void* r, int slot, const std::string& name, bool spectator, bool bot,
                const float* /*parms: a session is the rules' own*/) {
  seat(of(r), slot, name, spectator, bot, {});
}

void q3_drop(void* r, int slot) {
  Q3Server& s = of(r);
  if (!seated(s, slot)) return;
  if (playing(s, slot)) q3_client_disconnect(s.game, slot);
  s.clients[slot] = ClientInfo{};
  s.hands[slot] = Q3Hand{};
  if (s.map != nullptr) after_call(s);
}

void take_packet(Q3Server& s, const sh::Packet& packet) {
  const int slot = packet.client;
  if (!playing(s, slot)) return;
  Q3Hand& hand = s.hands[slot];
  if (hand.last_sequence != 0 && packet.sequence <= hand.last_sequence) return;
  const uint32_t gap = hand.last_sequence == 0 ? 0 : packet.sequence - hand.last_sequence - 1;
  const int lost = gap > 2 ? 2 : static_cast<int>(gap);
  for (int i = 2 - lost; i <= 2; ++i) {
    s.sv.ran.push_back({slot, packet.cmds[i]});  // for a recording's commands track
    const gc::Q3Command cmd = q3_command_of(s, slot, packet.cmds[i]);
    if (s.hand_over)
      s.hand_over(slot, cmd);
    else
      q3_client_command_arrived(s.game, slot, cmd);
  }
  hand.last_sequence = packet.sequence;
}

void q3_frame(void* r, const sh::Packet* packets, int count) {
  Q3Server& s = of(r);
  if (s.map == nullptr || s.paused || !s.stop_reason.empty()) return;
  for (int i = 0; i < count; ++i) take_packet(s, packets[i]);
  s.host_ms += s.sv.set.mintic * 1000;
  const int32_t step = 1000 / std::clamp(s.fps, 10, 125);
  while (s.host_ms + 1e-6 >= s.time_ms + step && s.pending_map.empty()) {
    q3_game_frame(s.game, s.time_ms += step);
    if (s.restart_at != 0 && s.time_ms > s.restart_at) {
      s.restart_at = 0;
      s.pending_map = s.map_name;
      s.pending_change = MapChange::restart;
    }
    drain(s);
  }
  q3_settle_settings(s.cvars, s.game.set);
  after_call(s);
}

CommandResult q3_client_command(void* r, int slot, const std::string& line) {
  Q3Server& s = of(r);
  if (!playing(s, slot)) return CommandResult::bad;
  const std::vector<std::string_view> words = q3_split_words(line);
  if (words.empty()) return CommandResult::bad;
  q3_client_typed(s.game, slot, words);
  after_call(s);
  return CommandResult::mod;
}

bool q3_console(void* r, const std::string& line) {
  Q3Server& s = of(r);
  std::vector<std::string_view> words = q3_split_words(line);
  if (words.empty()) return true;
  if (words[0] == "vstr" && words.size() > 1) {  // a setting's text run, command by command
    bool all = true;
    const bool ended = q3_run_line(
        line, [&s](std::string_view name) { return setting_text(s, name); },
        [&](std::string_view one) { all = q3_console(r, std::string(one)) && all; });
    if (!ended)
      s.console.push_back("The line \"" + line +
                          "\" runs itself without end. What was left of it was dropped.");
    return all;
  }
  const bool sets = words[0] == "set" || words[0] == "seta" || words[0] == "sets";
  if (sets && words.size() >= 3 && (words.size() > 3 || s.cvars.find(words[1]) == nullptr)) {
    make_setting(s, words);
    return true;
  }
  if (words[0] == "set" && words.size() >= 3) words.erase(words.begin());
  const std::string_view word = words[0];
  if ((word == "map" || word == "devmap") && words.size() >= 2) {
    ask_map(s, word, words[1], MapChange::new_game);
    return true;
  }
  if (word == "kick" && words.size() >= 2) {
    if (!kick_named(s, words[1]))
      s.console.push_back("No player here is named " + q3_clean_text(words[1]) + ".");
    return true;
  }
  if (word == "botlist") {
    for (std::string& out : q3_bot_list(q3_roster_of(s))) s.console.push_back(std::move(out));
    return true;
  }
  if (word == "map_restart" || word == "restart") {
    ask_restart(s, words);
    return true;
  }
  if (const con::Cvar* setting = s.cvars.find(word); setting != nullptr) {
    if (words.size() >= 2)
      s.cvars.set(word, words[1], con::Source::local);
    else
      s.console.push_back(std::string(word) + " is \"" + setting->value + "\"");
    return true;
  }
  if (s.map == nullptr) return false;
  const bool known = q3_console_typed(s.game, words);
  after_call(s);
  return known;
}

void q3_user_info(void* r, int slot, const std::string& key, const std::string& value) {
  Q3Server& s = of(r);
  if (!seated(s, slot)) return;
  set_pair(s.clients[slot], key, value);
  if (!playing(s, slot)) return;
  s.game.user_info[slot] = info_text(s.clients[slot]);
  read_hand_settings(s, slot);
  q3_client_userinfo_changed(s.game, slot);
  after_call(s);
}

bool q3_pause(void* r, int /*slot*/, bool on) {
  Q3Server& s = of(r);
  if (std::exchange(s.paused, on) == on) return false;
  s.world.paused = on;
  return true;
}

// The players' sessions are put by at the next start, which knows whether it is a restart.
void q3_carry(void* /*r*/) {}

void q3_destroy(void* r) { delete static_cast<Q3Server*>(r); }

uint32_t q3_last_sequence(const void* r, int slot) {
  return static_cast<const Q3Server*>(r)->hands[slot].last_sequence;
}

constexpr RunnerCalls kQ3Calls = {.form = "q3",
                                  .start = &q3_start,
                                  .connect = &q3_connect,
                                  .drop = &q3_drop,
                                  .frame = &q3_frame,
                                  .client_command = &q3_client_command,
                                  .console = &q3_console,
                                  .user_info = &q3_user_info,
                                  .pause = &q3_pause,
                                  .carry = &q3_carry,
                                  .destroy = &q3_destroy,
                                  .own_words = true,
                                  .last_sequence = &q3_last_sequence};

}  // namespace

Q3Server::Q3Server() : own(std::make_unique<Q3Game>()), game(*own) {}
Q3Server::Q3Server(Q3Game& borrowed) : game(borrowed) {}
Q3Server::~Q3Server() = default;

void q3_bind_settings(ge::console::Cvars& cvars, Q3Settings& set) {
  bind_rules(cvars, set);
  q3_bind_team_arena_settings(cvars, set);
}

void q3_read_item_settings(const ge::console::Cvars& cvars, Q3Settings& set) {
  const con::Cvar* wear = cvars.find("sv_wear");
  set.wear = wear != nullptr ? q3_wear(wear->value) : nullptr;
  constexpr std::string_view kWord = "disable_";
  set.disabled_items.clear();
  for (const con::Cvar* held : cvars.sorted()) {
    const std::string_view name = held->name;
    if (name.size() > kWord.size() && name.starts_with(kWord) && q3_read_int(held->value) != 0)
      set.disabled_items.emplace_back(name.substr(kWord.size()));
  }
}

void q3_settle_settings(ge::console::Cvars& cvars, const Q3Settings& set) {
  if (set.list_entities) return;
  if (con::Cvar* asked = cvars.find("g_listentity"); asked != nullptr && asked->number != 0)
    cvars.set(*asked, "0", con::Source::code);
}

std::unique_ptr<Q3Server> make_q3_server(const Q3ServerOptions& opt) {
  auto s = std::make_unique<Q3Server>();
  s->opt = opt;
  add_settings(*s);
  s->sv.set.maxclients = s->game.set.max_clients;
  return s;
}

std::unique_ptr<Q3Server> q3_borrowed_server(Q3Game& game, const Q3ServerOptions& opt,
                                             const con::Cvars& settings) {
  auto s = std::make_unique<Q3Server>(game);
  s->opt = opt;
  s->settings = &settings;
  s->sv.set.maxclients = game.set.max_clients;
  return s;
}

void q3_borrowed_level(Q3Server& s, std::shared_ptr<const ge::brush::Map> map,
                       const std::string& name, bool restart) {
  s.map = std::move(map);
  s.entities.clear();
  s.tracer = s.map ? std::make_unique<ge::brush::BrushTracer>(*s.map) : nullptr;
  s.map_name = name;
  s.sv.set.maxclients = s.game.set.max_clients;
  if (s.map == nullptr) return;
  ++s.starts;  // a new start, as on the window's server: the bots' brains load the map's bot map
  fill_lists(s);
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {  // the bots that sat through the change
    if (!s.clients[slot].active) continue;
    if (s.clients[slot].bot) {
      let_in(s, slot, false);
    } else {  // the owner's player: mirrored again once the owner lets him in
      s.clients[slot] = ClientInfo{};
      s.hands[slot] = Q3Hand{};
    }
  }
  q3_ladder_start(s, restart);
  q3_borrowed_after(s);
}

void q3_borrowed_hand_in(Q3Server& s, int32_t time_ms, const sh::Packet* packets, int count) {
  s.time_ms = time_ms;
  s.host_ms = time_ms;
  if (s.map == nullptr) return;
  for (int i = 0; i < count; ++i) take_packet(s, packets[i]);
}

void q3_borrowed_after(Q3Server& s) {
  if (s.map == nullptr) return;
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {  // the owner's players, as the match holds
    ClientInfo& c = s.clients[slot];
    if (c.active && c.bot) continue;
    const bool in =
        slot < s.game.set.max_clients && s.game.clients[slot].pers.connected != Q3Connected::no;
    if (!in) {
      if (c.active) s.clients[slot] = ClientInfo{}, s.hands[slot] = Q3Hand{};
      continue;
    }
    if (!c.active) {
      c.active = true;
      c.userid = s.next_userid++;
      c.entered_at = s.time_ms * 0.001;
    }
    c.spectator = s.game.clients[slot].sess.team == gc::kQ3TeamSpectator;
    set_pair(c, "name", std::string(q3_info_get(s.game.user_info[slot], "name")));
  }
  note_turns(s);
  fill_rows(s);
  mirror_pool(s);
}

RulesRunner q3_runner(std::unique_ptr<Q3Server> s) {
  Q3Server* p = s.release();
  return {&kQ3Calls, p, p};
}

Q3Server* q3_of(const RulesRunner& r) {
  return r.calls == &kQ3Calls ? static_cast<Q3Server*>(r.rules) : nullptr;
}

std::vector<Q3BotInfo> q3_roster_of(const Q3Server& s) {
  const con::Cvar* file = q3_settings_of(s).find("g_botsFile");
  return q3_bot_roster(s.opt.read, file != nullptr ? std::string_view(file->value) : "",
                       s.opt.list);
}

bool q3_bots_enabled(const Q3Server& s) {
  if (s.game.module) return false;  // a mod's own rules seat their own bots
  const con::Cvar* on = q3_settings_of(s).find("bot_enable");
  return on == nullptr || on->number != 0;
}

int32_t q3_take_bot_slot(Q3Server& s) {
  for (int slot = 0; slot < s.game.set.max_clients && slot < sh::kMaxClients; ++slot) {
    if (s.clients[slot].active) continue;
    if (s.bot_seat != nullptr && !s.bot_seat(s.bot_ctx, RulesCommon::BotSeat::take, slot, "", ""))
      continue;
    ClientInfo& c = s.clients[slot];
    c = ClientInfo{};
    c.active = true;
    c.bot = true;
    c.own_bot = true;
    c.address = "bot";
    c.userid = s.next_userid++;
    c.entered_at = s.time_ms * 0.001;
    s.hands[slot] = Q3Hand{};
    return slot;
  }
  return -1;
}

void q3_give_back_bot_slot(Q3Server& s, int slot) {
  if (slot < 0 || slot >= sh::kMaxClients || !s.clients[slot].own_bot) return;
  s.clients[slot] = ClientInfo{};
  s.hands[slot] = Q3Hand{};
  if (s.bot_seat != nullptr) s.bot_seat(s.bot_ctx, RulesCommon::BotSeat::leave, slot, "", "");
}

void q3_seat_bot(Q3Server& s, int slot, const std::string& name, const Q3InfoPairs& info) {
  seat(s, slot, name, false, true, info);
}

gc::Q3Command q3_command_of(Q3Server& s, int slot, const sh::MoveCmd& cmd) {
  Q3Hand& hand = s.hands[slot];
  keep_hand(hand, s.game.clients[slot].ps, cmd.impulse);
  hand.command_time = std::clamp(hand.command_time + cmd.msec, s.time_ms - kClockBehindMs,
                                 s.time_ms + kClockAheadMs);
  gc::Q3Command out{};
  out.server_time = hand.command_time;
  const float named[3] = {cmd.angles.x, cmd.angles.y, cmd.angles.z};
  int32_t view[3];
  bool taken = hand.forced;
  for (int k = 0; k < 3; ++k) {
    view[k] = gc::q3_angle_to_short(named[k]) & kTurnMask;
    const auto off = static_cast<int16_t>(view[k] - hand.forced_angles[k]);
    taken = taken && off >= -kTakenWithin && off <= kTakenWithin;
  }
  if (taken) {  // his client looks where the rules turned him: the turn is his own view now
    hand.forced = false;
    std::copy(hand.delta_seen, hand.delta_seen + 3, hand.spent);
  }
  for (int k = 0; k < 3; ++k) out.angles[k] = (view[k] - hand.spent[k]) & kTurnMask;
  if (cmd.buttons & sh::kButtonAttack) out.buttons |= gc::kQ3ButtonAttack;
  if (cmd.buttons & sh::kButtonUse) out.buttons |= gc::kQ3ButtonUseHoldable;
  out.buttons |= hand.buttons;
  out.weapon = hand.choice.wanted;
  out.forward_move = axis(cmd.forward);
  out.right_move = axis(cmd.side);
  out.up_move = (cmd.buttons & sh::kButtonJump) ? int8_t{127} : axis(cmd.up);
  return out;
}

}  // namespace shooters_edge::server
