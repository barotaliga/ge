// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE III ARENA'S PLAYERS COMING AND GOING: a client let in, told to the others, put in the
// world, put back after a death with his corpse left behind, and taken out again.
//
// - **Connecting** reads the client's info text: the password, the name (cleaned: no leading or
//   run of more than three spaces, colour marks kept but black, at most 35 bytes), the handicap
//   as the most health; the session (team, spectating, wins) starts anew the first time and is
//   kept through restarts after. What the others need is one numbered text a player.
// - **A spawn point** is the map's deathmatch starts that would not telefrag, sorted farthest
//   from where the player last was; one of the farther half is drawn. A spectator starts at the
//   intermission's view.
// - **Spawning** clears everything of the player but what a death keeps (score and such, the
//   session, the ping, the hit counts), gives the starting weapons and 25 health over the most,
//   kills whoever stands there, uses the spawn point's targets, and runs one think and one
//   frame's end so the first snapshot is whole.
// - **The body queue**: eight entities kept for corpses, taken in turn; a corpse sinks after
//   five seconds, a unit a frame, and is gone at 6.5.
//
// ge:summary Quake III Arena's players: connect, info text, spawn points, spawning, corpses
// ge:keywords q3 q3-players client-connect client-begin client-spawn userinfo clean-name
// ge:keywords handicap spawn-point telefrag body-queue body-sink respawn view-angle session
// ge:keywords pick-team disconnect
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <bit>
#include <utility>

#include "gen3/spots.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/server/q3_antilag.hpp"
#include "shooters_edge/games/q3/server/q3_flag_things.hpp"
#include "shooters_edge/games/q3/server/q3_mod_host.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

// The standing box of the players' body: the game's own, or another game's (`sv_body`).
const sh::BodyBoxes& body_of(const Q3Game& g) {
  return g.set.body != nullptr ? *g.set.body : sh::kQ3Body;
}
sh::Vec3f body_mins(const Q3Game& g) {
  const sh::BodyBoxes& b = body_of(g);
  return {-b.half, -b.half, b.bottom};
}
sh::Vec3f body_maxs(const Q3Game& g) {
  const sh::BodyBoxes& b = body_of(g);
  return {b.half, b.half, b.stand_top};
}
constexpr int kMaxPath = 64;
constexpr int32_t kBodyRestsMs = 5000, kBodyGoneMs = 6500;  // a corpse lies, then has sunk away
constexpr int32_t kLungsMs = 12000;
constexpr int32_t kStartHoldMs = 100;
// Every weapon's bit but the one for no weapon.
constexpr uint32_t kRealWeapons = (1u << static_cast<uint32_t>(gc::kQ3TeamArenaWeaponCount)) - 2u;

bool would_telefrag(Q3Game& g, const Q3Ent& spot) {
  return !ge::gen3::space_spot_free(g.space, g.ents, gc::q3_vec(spot.s.origin), body_mins(g),
                                    body_maxs(g), [](const Q3Ent& e) { return e.is_client; });
}

// The map's entities of a class, through the rules' own find.
const auto find_in = [](const Q3Game& g) {
  return [&g](int32_t after, std::string_view match) { return q3_find_class(g, after, match); };
};

int32_t use_spot(const Q3Game& g, int32_t spot, sh::Vec3f& origin, sh::Vec3f& angles) {
  origin = gc::q3_vec(g.ents[spot].s.origin);
  origin.z += 9;
  angles = gc::q3_vec(g.ents[spot].s.angles);
  return spot;
}

// The start marked as the first one, when free; else as any spawn.
int32_t select_initial_spawn_point(Q3Game& g, sh::Vec3f& origin, sh::Vec3f& angles) {
  int32_t at = -1;
  while ((at = q3_find_class(g, at, "info_player_deathmatch")) >= 0)
    if (g.ents[at].spawn_flags & 1) break;
  if (at < 0 || would_telefrag(g, g.ents[at])) return q3_select_spawn_point(g, {}, origin, angles);
  return use_spot(g, at, origin, angles);
}

// A name as the game keeps it: no leading spaces and no more than three in a row, colours (a
// caret and the byte after it) kept whole or not at all and never black, 35 bytes at most; one
// with nothing to show is "UnnamedPlayer".
std::string clean_name(std::string_view in) {
  constexpr size_t kRoom = kQ3NameChars - 1;
  constexpr size_t kSpacesInARow = 3;
  in = in.substr(0, in.find('\0'));
  std::string kept;
  bool shows = false;
  size_t gap = 0;  // the spaces on end so far
  // Piece by piece: a colour is two bytes, all else one; half a colour ends the name.
  while (!in.empty() && in != "^") {
    const std::string_view piece = in.substr(0, in.front() == '^' ? 2 : 1);
    in.remove_prefix(piece.size());
    const bool colour = piece.size() == 2, space = piece == " ";
    if (space) gap = kept.empty() ? 0 : gap + 1;
    if (!space && !colour) gap = 0;
    const bool black = colour && (piece.back() & 7) == ('0' & 7);
    if (black || (space && (kept.empty() || gap > kSpacesInARow))) continue;
    if (kept.size() + piece.size() > kRoom) break;
    kept += piece;
    shows = shows || !colour;
  }
  return shows ? kept : "UnnamedPlayer";
}

constexpr int32_t kFullHealth = 100;

int32_t handicap_of(std::string_view info) {
  const int32_t most = ge::gen3::read_int(ge::gen3::info_get(info, "handicap"));
  return most < 1 || most > kFullHealth ? kFullHealth : most;
}

std::string cut(std::string s, size_t chars) {
  if (s.size() > chars) s.resize(chars);
  return s;
}

void init_session(Q3Game& g, int32_t n, std::string_view info) {
  Q3Client& c = g.clients[n];
  Q3Session& sess = c.sess;
  if (g.set.game_type >= gc::kQ3GameTeam) {
    if (g.set.team_auto_join) {
      sess.team = q3_pick_team(g, -1);
      q3_broadcast_team_change(g, c, -1);
    } else {
      sess.team = gc::kQ3TeamSpectator;
    }
  } else if (const std::string team = ge::gen3::info_get(info, "team");
             !team.empty() && team[0] == 's') {
    sess.team = gc::kQ3TeamSpectator;
  } else if (g.set.game_type == gc::kQ3GameTournament) {
    sess.team = g.level.non_spectator_clients >= 2 ? gc::kQ3TeamSpectator : gc::kQ3TeamFree;
  } else {
    sess.team =
        g.set.max_game_clients > 0 && g.level.non_spectator_clients >= g.set.max_game_clients
            ? gc::kQ3TeamSpectator
            : gc::kQ3TeamFree;
  }
  sess.spectator = Q3Spectator::free;
  sess.spectator_time = g.level.time;
  g.session_store[n] = sess;
}

// The frame a fallen body lies in: the last one of the death that felled it.
int32_t lying_frame(int32_t legs) {
  switch (legs & ~gc::kQ3AnimToggle) {
    case gc::kQ3AnimDeath1:
    case gc::kQ3AnimDead1:
      return gc::kQ3AnimDead1;
    case gc::kQ3AnimDeath2:
    case gc::kQ3AnimDead2:
      return gc::kQ3AnimDead2;
    default:
      return gc::kQ3AnimDead3;
  }
}

// Where a player starts a life: the place, the way he faces, and the map's start (-1: none).
struct Start {
  sh::Vec3f origin, angles;
  int32_t spot = -1;
};

Start choose_start(Q3Game& g, Q3Client& c, bool bot) {
  Start at;
  if (c.sess.team == gc::kQ3TeamSpectator) {
    q3_find_intermission_point(g);
    return {g.level.intermission_origin, g.level.intermission_angle};
  }
  if (g.set.game_type >= gc::kQ3GameCaptureTheFlag) {
    at.spot = q3_select_team_spawn_point(g, c.sess.team, c.pers.team_notes.state == 0, at.origin,
                                         at.angles);
    return at;
  }
  // A start kept from bots, or from people, is drawn again.
  const int32_t barred = bot ? kQ3FlNoBots : kQ3FlNoHumans;
  do {
    // The server's own player first appears at the start marked for it.
    const bool first = c.pers.local_client && !std::exchange(c.pers.initial_spawn, true);
    at.spot = first ? select_initial_spawn_point(g, at.origin, at.angles)
                    : q3_select_spawn_point(g, gc::q3_vec(c.ps.origin), at.origin, at.angles);
  } while (at.spot >= 0 && (g.ents[at.spot].flags & barred));
  return at;
}

// A new life: everything of the player goes but what a death keeps (who he is, his session,
// his ping, his accuracy, the counters his client reads, the events already told).
void begin_life(Q3Game& g, int32_t n) {
  const Q3Client& was = g.clients[n];
  Q3Client fresh;
  fresh.sess = was.sess;
  fresh.pers = was.pers;
  fresh.accuracy_shots = was.accuracy_shots;
  fresh.accuracy_hits = was.accuracy_hits;
  fresh.last_killed_client = -1;
  fresh.air_out_time = g.level.time + kLungsMs;
  gc::Q3PlayerState& ps = fresh.ps;
  ps.client = n;
  ps.ping = was.ps.ping;
  ps.event_sequence = was.ps.event_sequence;
  // The teleport bit flips so no client eases him over from where he died; a vote cast stays
  // cast.
  constexpr int32_t kKept = gc::kQ3EfTeleportBit | gc::kQ3EfVoted | gc::kQ3EfTeamVoted;
  ps.entity_flags = (was.ps.entity_flags & kKept) ^ gc::kQ3EfTeleportBit;
  std::ranges::copy(was.ps.persistant, ps.persistant);
  ps.persistant[gc::kQ3PersTeam] = was.sess.team;
  ++ps.persistant[gc::kQ3PersSpawnCount];
  ps.stats[gc::kQ3StatMaxHealth] = fresh.pers.max_health = handicap_of(g.user_info[n]);
  g.clients[n] = fresh;
}

// The entity of a player alive.
void become_player(const Q3Game& g, Q3Ent& e) {
  e.class_name = "player";
  e.flags = 0;
  e.water_type = e.water_level = 0;
  e.in_use = e.is_client = e.take_damage = true;
  e.die = Q3Die::player;
  e.clip_mask = gc::kQ3MaskPlayerSolid;
  e.r.contents = gc::kQ3Body;
  e.r.maxs = body_maxs(g);
  e.r.mins = body_mins(g);
  e.s.flags &= ~gc::kQ3EfKamikaze;
  e.s.ground_entity = gc::kQ3EntityNone;
}

}  // namespace

void q3_sp_player_deathmatch(Q3Game& g, Q3Ent& e) {
  int32_t flag = 0;
  q3_spawn_int(g, "nobots", "0", flag);
  if (flag) e.flags |= kQ3FlNoBots;
  q3_spawn_int(g, "nohumans", "0", flag);
  if (flag) e.flags |= kQ3FlNoHumans;
}

void q3_sp_player_start(Q3Game& g, Q3Ent& e) {
  e.class_name = "info_player_deathmatch";
  q3_sp_player_deathmatch(g, e);
}

int32_t q3_select_spawn_point(Q3Game& g, sh::Vec3f avoid, sh::Vec3f& origin, sh::Vec3f& angles) {
  constexpr std::string_view kStart = "info_player_deathmatch";
  constexpr int kFarthestKept = 64;
  struct Spot {
    float away;
    int32_t slot;
  };
  Spot free[gc::kQ3MaxEntities];
  int found = 0;
  ge::gen3::each_of_class(find_in(g), kStart, [&](int32_t at) {
    if (!would_telefrag(g, g.ents[at]))
      free[found++] = {sh::length(gc::q3_vec(g.ents[at].s.origin) - avoid), at};
    return true;
  });
  if (!found) {
    // Every start would telefrag: the first one all the same.
    const int32_t first = q3_find_class(g, -1, kStart);
    if (first >= 0) return use_spot(g, first, origin, angles);
    if (g.fault.empty())
      g.fault = "the map has no player start (info_player_deathmatch): nobody can spawn";
    origin = angles = {};
    return -1;
  }
  // One of the farther half of the farthest starts; equally far ones stay in the map's order.
  std::stable_sort(free, free + found,
                   [](const Spot& a, const Spot& b) { return a.away > b.away; });
  const int half = std::min(found, kFarthestKept) / 2;
  const auto pick = static_cast<int>(q3_random(g) * static_cast<float>(half));
  return use_spot(g, free[pick].slot, origin, angles);
}

void q3_init_body_queue(Q3Game& g) {
  g.level.body_queue_index = 0;
  for (int i = 0; i < kQ3BodyQueue; ++i) {
    Q3Ent& e = q3_spawn(g);
    e.class_name = "bodyque";
    e.never_free = true;
    g.level.body_queue[i] = q3_num(g, e);
  }
}

void q3_think_body_sink(Q3Game& g, Q3Ent& body) {
  const bool sunk = g.level.time - body.timestamp > kBodyGoneMs;
  if (!sunk) {
    body.s.pos.base[2] -= 1;
    body.next_think = g.level.time + kQ3FrameMs;
    return;
  }
  // A queue's body is never freed, only taken out of the world.
  body.physics_object = false;
  q3_unlink(g.space, body);
}

void q3_copy_to_body_queue(Q3Game& g, Q3Ent& e) {
  q3_unlink(g.space, e);
  // Where nothing may be dropped no body is left either.
  const int32_t place = q3_point_contents(g.space, g.ents, gc::q3_vec(e.s.origin), -1);
  if (static_cast<uint32_t>(place) & gc::kQ3NoDrop) return;

  int32_t& turn = g.level.body_queue_index;
  const int32_t slot = g.level.body_queue[std::exchange(turn, (turn + 1) % kQ3BodyQueue)];
  Q3Ent& body = g.ents[slot];
  q3_unlink(g.space, body);

  // What the others saw of the player, stripped to a corpse lying as its death ended.
  gc::Q3EntityState seen = e.s;
  seen.number = slot;
  seen.flags = gc::kQ3EfDead;
  // A kamikaze's timer waits on the body now.
  if (e.s.flags & gc::kQ3EfKamikaze) {
    seen.flags |= gc::kQ3EfKamikaze;
    q3_kamikaze_to_body(g, e.s.number, slot);
  }
  seen.event = seen.loop_sound = seen.powerups = 0;
  seen.legs_anim = seen.torso_anim = lying_frame(seen.legs_anim);
  if (seen.ground_entity != gc::kQ3EntityNone) {
    seen.pos.kind = gc::kQ3TrStationary;
  } else {
    seen.pos.kind = gc::kQ3TrGravity;
    seen.pos.time = g.level.time;
    std::ranges::copy(g.client_of(e).ps.velocity, seen.pos.delta);
  }
  body.s = seen;

  // The player's box, and the player its owner, so he walks out of it.
  Q3Shared& r = body.r;
  r.owner = e.s.number;
  r.sv_flags = e.r.sv_flags;
  r.contents = gc::kQ3Corpse;
  r.origin = gc::q3_vec(seen.pos.base);
  r.absmax = e.r.absmax;
  r.absmin = e.r.absmin;
  r.maxs = e.r.maxs;
  r.mins = e.r.mins;
  body.clip_mask = gc::kQ3Solid | gc::kQ3PlayerClip;
  body.physics_bounce = 0;
  body.physics_object = true;
  body.timestamp = g.level.time;
  body.take_damage = e.health > gc::kQ3GibHealth;  // one already burst takes no more
  body.die = Q3Die::body;
  body.think = Q3Think::body_sink;
  body.next_think = g.level.time + kBodyRestsMs;
  q3_link(g.space, body);
}

void q3_set_view_angle(Q3Game& g, Q3Ent& e, sh::Vec3f angles) {
  Q3Client& c = g.client_of(e);
  const float a[3] = {angles.x, angles.y, angles.z};
  for (int k = 0; k < 3; ++k) {
    c.ps.delta_angles[k] = gc::q3_angle_to_short(a[k]) - c.pers.cmd.angles[k];
    e.s.angles[k] = a[k];
    c.ps.view_angles[k] = a[k];
  }
}

void q3_respawn(Q3Game& g, Q3Ent& e) {
  q3_copy_to_body_queue(g, e);
  q3_client_spawn(g, e);
  Q3Ent& flash = q3_temp_entity(g, gc::q3_vec(g.client_of(e).ps.origin), gc::kQ3EvPlayerTeleportIn);
  flash.s.client = e.s.client;
}

int32_t q3_select_team_spawn_point(Q3Game& g, int32_t team, bool fresh, sh::Vec3f& origin,
                                   sh::Vec3f& angles) {
  constexpr int kDrawnAmong = 32;
  constexpr std::string_view kStarts[2][2] = {{"team_CTF_redspawn", "team_CTF_redplayer"},
                                              {"team_CTF_bluespawn", "team_CTF_blueplayer"}};
  if (team != gc::kQ3TeamRed && team != gc::kQ3TeamBlue)
    return q3_select_spawn_point(g, {}, origin, angles);
  const std::string_view start = kStarts[team - gc::kQ3TeamRed][fresh];
  int32_t open[kDrawnAmong];
  int found = 0;
  ge::gen3::each_of_class(find_in(g), start, [&](int32_t at) {
    if (!would_telefrag(g, g.ents[at])) open[found++] = at;
    return found < kDrawnAmong;
  });
  // Somebody on every one of them: the first all the same.
  const int32_t spot = found ? open[g.rand.next() % found] : q3_find_class(g, -1, start);
  if (spot < 0) return q3_select_spawn_point(g, {}, origin, angles);
  return use_spot(g, spot, origin, angles);
}

int32_t q3_team_count(const Q3Game& g, int32_t ignore, int32_t team) {
  int32_t count = 0;
  for (int32_t i = 0; i < g.level.max_clients; ++i) {
    if (i == ignore || g.clients[i].pers.connected == Q3Connected::no) continue;
    if (g.clients[i].sess.team == team) ++count;
  }
  return count;
}

int32_t q3_team_leader(const Q3Game& g, int32_t team) {
  for (int32_t i = 0; i < g.level.max_clients; ++i) {
    const Q3Client& c = g.clients[i];
    if (c.pers.connected != Q3Connected::no && c.sess.team == team && c.sess.team_leader) return i;
  }
  return -1;
}

int32_t q3_pick_team(const Q3Game& g, int32_t ignore) {
  const int32_t blue = q3_team_count(g, ignore, gc::kQ3TeamBlue);
  const int32_t red = q3_team_count(g, ignore, gc::kQ3TeamRed);
  if (blue > red) return gc::kQ3TeamRed;
  if (red > blue) return gc::kQ3TeamBlue;
  // Even: the team that is behind.
  return g.level.team_scores[gc::kQ3TeamBlue] > g.level.team_scores[gc::kQ3TeamRed]
             ? gc::kQ3TeamRed
             : gc::kQ3TeamBlue;
}

void q3_client_userinfo_changed(Q3Game& g, int32_t n) {
  if (g.module) return q3_mod_user_info(g, n);
  Q3Ent& e = g.ents[n];
  Q3Client& c = g.clients[n];
  std::string info = g.user_info[n];
  // An info text may hold neither a quote nor a semicolon.
  if (info.find('"') != std::string::npos || info.find(';') != std::string::npos)
    info = "\\name\\badinfo";

  if (ge::gen3::info_get(info, "ip") == "localhost") c.pers.local_client = true;
  c.pers.predict_item_pickup = ge::gen3::read_int(ge::gen3::info_get(info, "cg_predictItems")) != 0;

  const std::string old_name = c.pers.name;
  c.pers.name = clean_name(ge::gen3::info_get(info, "name"));
  if (c.sess.team == gc::kQ3TeamSpectator && c.sess.spectator == Q3Spectator::scoreboard)
    c.pers.name = "scoreboard";
  if (c.pers.connected == Q3Connected::yes && old_name != c.pers.name)
    q3_send(g, -1, "print \"" + old_name + "^7 renamed to " + c.pers.name + "\n\"");

  const bool guard = gc::q3_persistent_of(c.ps.stats[gc::kQ3StatPersistent]) == gc::kQ3PowerGuard;
  c.pers.max_health = guard ? 2 * kFullHealth : handicap_of(info);
  c.ps.stats[gc::kQ3StatMaxHealth] = c.pers.max_health;

  const bool team_game = g.set.game_type >= gc::kQ3GameTeam;
  const std::string model =
      cut(ge::gen3::info_get(info, team_game ? "team_model" : "model"), kMaxPath - 1);
  const std::string head =
      cut(ge::gen3::info_get(info, team_game ? "team_headmodel" : "headmodel"), kMaxPath - 1);
  const bool bot = (e.r.sv_flags & kQ3SvBot) != 0;
  int32_t team = c.sess.team;
  if (team_game && bot) {
    const std::string wish = ge::gen3::info_get(info, "team");
    if (ge::gen3::same_text(wish, "red") || ge::gen3::same_text(wish, "r"))
      team = gc::kQ3TeamRed;
    else if (ge::gen3::same_text(wish, "blue") || ge::gen3::same_text(wish, "b"))
      team = gc::kQ3TeamBlue;
    else
      team = q3_pick_team(g, n);
  }

  const std::string overlay = ge::gen3::info_get(info, "teamoverlay");
  c.pers.team_info = overlay.empty() || ge::gen3::read_int(overlay) != 0;

  // What every client is told of this player.
  const int32_t task = ge::gen3::read_int(ge::gen3::info_get(info, "teamtask"));
  std::string told = "n\\" + c.pers.name + "\\t\\" + std::to_string(team) + "\\model\\" + model +
                     "\\hmodel\\" + head;
  if (!bot)
    told += "\\g_redteam\\" + ge::gen3::info_get(info, "g_redteam") + "\\g_blueteam\\" +
            ge::gen3::info_get(info, "g_blueteam");
  told += "\\c1\\" + ge::gen3::info_get(info, "color1") + "\\c2\\" +
          ge::gen3::info_get(info, "color2") + "\\hc\\" + std::to_string(c.pers.max_health) +
          "\\w\\" + std::to_string(c.sess.wins) + "\\l\\" + std::to_string(c.sess.losses);
  if (bot) told += "\\skill\\" + ge::gen3::info_get(info, "skill");
  told += "\\tt\\" + std::to_string(task) + "\\tl\\" + std::to_string(c.sess.team_leader ? 1 : 0);
  q3_log(g, gc::log_known(n, told));
  q3_set_config(g, kQ3CsPlayers + n, std::move(told));
}

std::string q3_client_connect(Q3Game& g, int32_t n, bool first_time, bool is_bot) {
  if (g.module) return q3_mod_connect(g, n, first_time, is_bot);
  Q3Ent& e = g.ents[n];
  const std::string& info = g.user_info[n];
  const std::string ip = ge::gen3::info_get(info, "ip");
  if (q3_address_banned(g, ip)) return "You are banned from this server.";
  if (!(e.r.sv_flags & kQ3SvBot) && ip != "localhost") {
    const std::string& password = g.set.password;
    if (!password.empty() && !ge::gen3::same_text(password, "none") &&
        password != ge::gen3::info_get(info, "password"))
      return "Invalid password";
  }

  Q3Client& c = g.clients[n];
  c = Q3Client{};
  c.pers.connected = Q3Connected::connecting;
  if (first_time || g.level.new_session) init_session(g, n, info);
  c.sess = g.session_store[n];

  if (is_bot) {
    e.r.sv_flags |= kQ3SvBot;
    e.in_use = true;
  }
  q3_log(g, gc::log_comes(n));
  q3_client_userinfo_changed(g, n);
  if (first_time) q3_send(g, -1, "print \"" + c.pers.name + "^7 connected\n\"");
  if (g.set.game_type >= gc::kQ3GameTeam && c.sess.team != gc::kQ3TeamSpectator)
    q3_broadcast_team_change(g, c, -1);
  q3_calculate_ranks(g);
  return {};
}

void q3_client_begin(Q3Game& g, int32_t n) {
  if (g.module) return q3_mod_begin(g, n);
  Q3Ent& e = g.ents[n];
  Q3Client& c = g.clients[n];
  if (e.r.linked) q3_unlink(g.space, e);
  e.in_use = true;
  e.class_name = "noclass";
  e.s.number = n;
  e.r.owner = gc::kQ3EntityNone;
  e.touch = Q3Touch::none;
  e.is_client = true;

  c.pers.connected = Q3Connected::yes;
  c.pers.enter_time = g.level.time;
  c.pers.team_notes.state = 0;
  // Only the entity flags outlive a new player state (a vote cast, the teleport bit).
  const int32_t flags = c.ps.entity_flags;
  c.ps = gc::Q3PlayerState{};
  c.ps.entity_flags = flags;

  q3_client_spawn(g, e);

  if (c.sess.team != gc::kQ3TeamSpectator) {
    Q3Ent& flash = q3_temp_entity(g, gc::q3_vec(c.ps.origin), gc::kQ3EvPlayerTeleportIn);
    flash.s.client = e.s.client;
    if (g.set.game_type != gc::kQ3GameTournament)
      q3_send(g, -1, "print \"" + c.pers.name + "^7 entered the game\n\"");
  }
  q3_log(g, gc::log_enters(n));
  q3_calculate_ranks(g);
}

void q3_client_spawn(Q3Game& g, Q3Ent& e) {
  const int32_t n = q3_num(g, e);
  Q3Client& c = g.clients[n];
  const Start start = choose_start(g, c, q3_is_bot(e));
  c.pers.team_notes.state = 1;
  begin_life(g, n);
  q3_lag_forget(g, n);
  become_player(g, e);

  gc::Q3PlayerState& ps = c.ps;
  const int32_t now = g.level.time;
  gc::q3_spawn_loadout(ps, e.health, g.set.game_type);
  ps.weapon_state = gc::kQ3WeaponReady;
  ps.weapon = gc::kQ3WeaponNone;
  q3_set_origin(e, start.origin);
  gc::q3_put(ps.origin, start.origin);
  c.pers.cmd = g.last_cmd[n];
  q3_set_view_angle(g, e, start.angles);
  if (c.sess.team != gc::kQ3TeamSpectator) {
    q3_kill_box(g, e);
    q3_link(g.space, e);
    ps.weapon = gc::kQ3Machinegun;
  }
  // The start's own respawn mark (gone once attack and jump come up), and no move for a moment
  // so a held jump does not throw him off it.
  ps.move_flags |= gc::kQ3MfRespawned | gc::kQ3MfTimeKnockback;
  ps.move_time = kStartHoldMs;
  ps.legs_anim = gc::kQ3LegsIdle;
  ps.torso_anim = gc::kQ3TorsoStand;
  c.latched_buttons = 0;
  c.inactivity_time = now + g.set.inactivity * 1000;
  c.respawn_time = now;

  if (g.level.intermission_time) {
    q3_move_to_intermission(g, e);
  } else {
    // What the start's targets give comes first; then the best weapon held is the one in hand.
    if (start.spot >= 0) q3_use_targets(g, g.ents[start.spot], n);
    const uint32_t owned = static_cast<uint32_t>(ps.stats[gc::kQ3StatWeapons]) & kRealWeapons;
    ps.weapon = owned ? std::bit_width(owned) - 1 : 1;
  }

  // One turn and one frame's end at once, so the first snapshot shows him whole and on the floor.
  ps.command_time = now - kStartHoldMs;
  q3_client_think(g, n);
  if (c.sess.team != gc::kQ3TeamSpectator) {
    gc::q3_player_to_entity(ps, e.s, true);
    e.r.origin = gc::q3_vec(ps.origin);
    q3_link(g.space, e);
  }
  q3_client_end_frame(g, e);
  gc::q3_player_to_entity(ps, e.s, true);
}

void q3_client_disconnect(Q3Game& g, int32_t n) {
  if (g.module) return q3_mod_disconnect(g, n);
  Q3Ent& e = g.ents[n];
  if (!e.is_client) return;
  Q3Client& c = g.clients[n];

  // Whoever watched this player watches freely again.
  for (int32_t i = 0; i < g.level.max_clients; ++i) {
    const Q3Session& s = g.clients[i].sess;
    if (s.team == gc::kQ3TeamSpectator && s.spectator == Q3Spectator::follow &&
        s.spectator_client == n)
      q3_stop_following(g, g.ents[i]);
  }

  if (c.pers.connected == Q3Connected::yes && c.sess.team != gc::kQ3TeamSpectator) {
    Q3Ent& flash = q3_temp_entity(g, gc::q3_vec(c.ps.origin), gc::kQ3EvPlayerTeleportOut);
    flash.s.client = e.s.client;
    q3_toss_client_items(g, e);
    q3_drop_persistent(g, e);
    q3_hook_let_go(g, e);
    q3_tech_lost(g, e);
    if (g.set.game_type == gc::kQ3GameHarvester) q3_toss_cubes(g, e);
  }

  q3_log(g, gc::log_leaves(n));
  // The one behind in a duel walking out of the match gives the other the win.
  const Q3Level& level = g.level;
  const bool forfeits = g.set.game_type == gc::kQ3GameTournament && !level.intermission_time &&
                        !level.warmup_time && level.sorted_clients[1] == n;
  if (forfeits) {
    const int32_t winner = level.sorted_clients[0];
    ++g.clients[winner].sess.wins;
    q3_client_userinfo_changed(g, winner);
  }
  q3_unlink(g.space, e);
  e.s.model = 0;
  e.in_use = false;
  e.class_name = "disconnected";
  c.pers.connected = Q3Connected::no;
  c.ps.persistant[gc::kQ3PersTeam] = gc::kQ3TeamFree;
  c.sess.team = gc::kQ3TeamFree;
  q3_set_config(g, kQ3CsPlayers + n, "");
  q3_calculate_ranks(g);
}

}  // namespace shooters_edge::server
