// Quake II's rules as a runner (q2_server.hpp states the rules): the map's start, the
// players' slots, `kill`, the console, saves and the runner's calls the host makes. Settings and
// spawns are in q2_server_spawn.cpp, the frame in q2_server_frames.cpp.
//
// ge:summary Quake II's runner: the map started, players' slots, the console, the runner's calls
// ge:keywords q2 q2-server q2-runner kill deathmatch q2_runner runner-calls connect drop
// ge:skill shooter
// ge:test tests/shooters_edge_q2_server_test.cpp
#include "shooters_edge/games/q2/server/q2_server.hpp"

#include "shooters_edge/games/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_own_arms.hpp"
#include "shooters_edge/games/q2/server/q2_server_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_server;

namespace detail::q2_server {

// The physics `sv_physics` names (null: the game's own) and the trace's rules, which go with the
// collision the match plays, whatever family the map is.
void wear_physics(Q2Server& s) {
  s.worn_feel = profiles::q2_feel_as(s.cvars.find("sv_physics")->value);
  if (s.tracer != nullptr)
    s.tracer->set_rules(
        ge::classic::q2_collision_of(s.worn_feel != nullptr ? *s.worn_feel : profiles::MoveFeel{})
            .trace_rules);
}

bool sq_start(void* r, const MapSpec& map, std::string& error) {
  Q2Server& s = sq(r);
  if (map.brushes == nullptr) {
    error = "Quake II's rules cannot start map '" + map.name +
            "': it has no brushes (MapSpec::brushes). Read the version 38 map with "
            "bsp::read_bsp and pass it whole.";
    return false;
  }
  s.restored = 0;
  s.cvars.apply_latched();  // the settings that wait for a new map (cheats, gamename, ...)
  // A load asked (q2_save.hpp) sets the save's game first.
  if (!s.load_file.empty() && !q2_load_begin(s, error)) return false;
  if (s.map != nullptr) q2_logged(s, gc::log_ends());
  ctf_begin(s);
  ctf_things(s);
  q2_leave(s);  // the level left kept for a return within its unit, or the unit's forgotten
  s.map = map.brushes;
  s.tracer = std::make_unique<ge::bsp::BrushTracer>(*s.map);
  wear_physics(s);
  s.body = ge::shooter::body_boxes(s.cvars.find("sv_body")->value);
  if (s.body == &ge::shooter::kQ2Body) s.body = nullptr;  // the game's own
  s.light = std::make_unique<ge::bsp::LightProbe>(ge::bsp::make_light_probe(*s.map));
  s.map_name = map.name;
  s.looks = {};
  const std::string& wear = s.cvars.find("sv_wear")->value;
  if (const profiles::RemixLooks* worn = profiles::remix_looks("q2", wear); worn != nullptr)
    s.looks = worn->looks;
  else if (const profiles::RemixArms* arms = profiles::remix_arms("q2", wear); arms != nullptr)
    s.looks = arms->looks;  // the weapons whole, the other things renamed
  s.lent = sq_lent(wear);
  s.lent_flames = {};
  s.monster_fires.clear();
  if (s.lent != nullptr) s.looks = s.lent->told_looks();
  s.worn_arms = quake_arms_worn(s)   ? SqArsenal::quake
                : arena_arms_worn(s) ? SqArsenal::arena
                                     : SqArsenal::own;
  s.worn_ours = wear == ge::classic::kOwnThings;
  s.entities.clear();
  int cubes = 0;                // the power cubes so far (each its own bit in coop)
  std::vector<char> inhibited;  // by the map's order: left out by skill or mode
  for (size_t i = 1; i < s.map->entities.size(); i++) {
    const ge::bsp::Entity& b = s.map->entities[i];
    Q2Entity e;
    e.block = static_cast<int>(i);
    e.classname = b.get_any_case("classname");
    e.targetname = b.get_any_case("targetname");
    e.target = b.get_any_case("target");
    e.model = b.get_any_case("model");
    e.origin = parse_vec(b.get_any_case("origin"));
    if (!b.get_any_case("angles").empty())
      e.angles = parse_vec(b.get_any_case("angles"));
    else if (!b.get_any_case("angle").empty())
      e.angles.y = std::strtof(b.get_any_case("angle").c_str(), nullptr);
    if (e.model.size() > 1 && e.model[0] == '*') e.modelindex = std::atoi(e.model.c_str() + 1);
    e.spawnflags = std::atoi(b.get_any_case("spawnflags").c_str());
    // The map `command`'s trigger *27 is there on hard too (the map left it out by mistake).
    if (q2_same_name(s.map_name, "command") && q2_same_name(e.classname, "trigger_once") &&
        q2_same_name(e.model, "*27"))
      e.spawnflags &= ~0x400;
    // fact2's spawner at (-1504, 512, 72) stood in the floor: 8 units down.
    if (q2_same_name(s.map_name, "fact2") && e.classname == "target_spawner" &&
        e.origin.x == -1504 && e.origin.y == 512 && e.origin.z == 72)
      e.origin.z = 64;
    if (s.opt.pack == gc::Q2Pack::ground_zero) e.classname = std::string(gz_classname(e.classname));
    e.item = sq_item(e.classname, s.things);
    if (e.item >= 0) e.team = b.get_any_case("team");
    inhibited.push_back(left_out(s, e.spawnflags) ? 1 : 0);
    e.gone = inhibited.back() != 0 || dm_left_out(s, e.item);
    // An item keeps its own flags only as a power cube: TRIGGER_SPAWN (1) hides it until used,
    // NO_TOUCH (2) leaves it lying there, never taken. Any other item's are cleared, and said.
    // Ground Zero's items keep TRIGGER_SPAWN alone (gz_trigger_spawned).
    const bool gz_spawned = s.opt.pack == gc::Q2Pack::ground_zero && (e.spawnflags & 0xff) == 1;
    if (e.item >= 0 && (e.spawnflags & 0xff) != 0 && e.classname != "key_power_cube" &&
        !gz_spawned) {
      if (!e.gone)
        s.console.push_back(e.classname + " at " + q2_pos(e.origin) +
                            " has invalid spawnflags set");
      e.spawnflags &= ~0xff;
    }
    if (e.item >= 0 && (e.spawnflags & 1) != 0) e.hidden = true;
    if (e.classname == "key_power_cube" && s.cvars.find("coop")->on())  // its own bit in coop
      e.spawnflags |= 1 << (8 + cubes++);
    s.entities.push_back(std::move(e));
  }
  lent_monsters_named(s);
  s.models.assign(1, "");
  for (size_t i = 1; i < s.map->models.size(); i++) s.models.push_back("*" + std::to_string(i));
  for (Q2Entity& e : s.entities) {  // each item's model, once
    if (e.item < 0) continue;
    const std::string model = kSqItems[e.item].model;
    const auto found = std::find(s.models.begin(), s.models.end(), model);
    e.modelindex = static_cast<int>(found - s.models.begin());
    if (found == s.models.end()) s.models.push_back(model);
  }
  s.item_models.assign(size_t(kSqItemCount), 0);  // every item's, for those a player drops
  for (int i = 0; i < kSqItemCount; i++) {
    if (!gc::q2_pack_has(s.things, kSqItems[i].pack)) continue;  // a pack's under it alone
    const std::string model = kSqItems[i].model;
    const auto found = std::find(s.models.begin(), s.models.end(), model);
    s.item_models[size_t(i)] = static_cast<int>(found - s.models.begin());
    if (found == s.models.end()) s.models.push_back(model);
  }
  s.sounds.assign(1, "");
  fight_precache(s);
  monster_precache(s);
  gz_decoys_reserve(s);  // Ground Zero's deathmatch: a Doppleganger's row for each slot
  campaign_start(s);
  fight_clear(s);
  s.models.emplace_back(kSqPowerScreenModel);  // the plate a power screen shows when struck
  map_precache(s);
  s.models.push_back(kQ2PlayerModel);
  s.player_model = static_cast<int>(s.models.size()) - 1;
  s.frame_number = 0;
  s.level_time = 0;
  s.fps = level_fps(s);
  s.sub = 0;
  s.fast_number = 0;
  s.step = s.fps == 10 ? 0.1f : static_cast<float>(1.0 / double(s.fps));
  s.tenth = true;
  s.exit_now = false;
  // Single player's gravity is the map's (worldspawn's `gravity`; 800 without it).
  if (!s.cvars.find("deathmatch")->on() && !s.map->entities.empty()) {
    const std::string& g = s.map->entities[0].get_any_case("gravity");
    s.cvars.set("sv_gravity", g.empty() ? "800" : g, con::Source::local);
  }
  // What a bot of the match reads it from: the rules themselves fall by the cvar.
  s.sv.set.move.gravity = static_cast<float>(s.cvars.find("sv_gravity")->number);
  q2_spawn_lines(s, inhibited);
  // A lamp nothing switches only lit the map's bake: it takes no entity, or a big map's last ones
  // would be numbered past what a client is ever sent (a wall there is solid and unseen).
  std::erase_if(s.entities, [](const Q2Entity& e) {
    return q2_same_name(e.classname, "light") && e.targetname.empty();
  });
  map_spawn(s);
  ctf_ready(s);
  ctf_things_heard(s);
  monster_spawn(s);
  actor_spawn(s);  // an actor's own health (q2_actor.hpp)
  q2_count_lines(s, static_cast<int>(std::count(inhibited.begin(), inhibited.end(), 1)));
  q2_start_lines(s);
  s.host_time = 0;
  s.map_stopped = false;
  s.pending_map.clear();
  s.intermission_at = 0;
  s.next_map.clear();
  fill_lists(s);
  // The pool the world is mirrored into: every row the world has, and room past them.
  s.sv.set.max_edicts = std::max(s.sv.set.max_edicts, int(s.world.entities.size()) + 8);
  s.sv.edicts.assign(size_t(s.sv.set.max_edicts), sh::Edict{});
  // A level of this unit entered again, or a saved game's, read over the fresh map; the autosave.
  if (!q2_enter(s, error)) return false;
  for (int i = 0; i < sh::kMaxClients; i++) {
    s.players[i].last_sequence = 0;  // a client numbers its packets afresh on every map
    if (s.clients[i].active && deathmatch(s)) s.players[i].frags = 0;  // each map scores afresh
    if (s.clients[i].active) spawn_player(s, i, false);
  }
  if (s.loading && !q2_load_end(s, error)) return false;  // the save's players in their bodies
  fill_rows(s);
  q2_logged(s, gc::log_begins("\\mapname\\" + s.map_name));
  s.entered_told = 0;
  for (int i = 0; i < sh::kMaxClients; i++)  // every player entered again on the new map
    if (s.clients[i].active) {
      announce_entry(s, i);
      s.entered_told |= 1u << i;
      q2_logged(s, gc::log_enters(i));
    }
  return true;
}

void set_info(std::vector<std::pair<std::string, std::string>>& info, const std::string& key,
              const std::string& value) {
  for (auto& kv : info)
    if (kv.first == key) {
      kv.second = value;
      return;
    }
  info.emplace_back(key, value);
}

// A player's entry or exit flash ("sq_login", "sq_logout") where the world last showed him: the
// window throws its burst and light, the wire sends it as the protocol's flash (q2_wire.cpp).
void arrival_flash(Q2Server& s, int slot, const char* name) {
  const size_t row = size_t(slot) + 1;
  if (row >= s.world.entities.size() || s.world.entities[row].free) return;
  NetEvent ev;
  ev.kind = EventKind::point_effect;
  ev.to = 0xffffffffu;  // everyone
  ev.ent = slot + 1;
  ev.origin = s.world.entities[row].origin;
  ev.values[3] = 1;
  ev.text = name;
  ev.time = s.level_time;
  s.out.events.push_back(std::move(ev));
  s.out.events_total++;
}

std::string info_name(const Q2Server& s, int slot) {
  for (const auto& [k, v] : s.clients[slot].userinfo)
    if (k == "name") return v;
  return "someone";
}

// A game for one: neither deathmatch nor co-op is single player, whatever room the server has
// (the window hosts single player on a server with slots to spare).
bool one_player(const Q2Server& s) {
  return s.sv.set.maxclients <= 1 || (!deathmatch(s) && !coop(s));
}

// A player placed on the map, said to everyone at the high level with his login flash: in
// deathmatch always (on joining and on every new map), in co-op only when the server has room for
// more than one, in single player never.
void announce_entry(Q2Server& s, int slot) {
  if (!deathmatch(s) && one_player(s)) return;
  if (!s.clients[slot].spectator) arrival_flash(s, slot, "sq_login");
  fight_print(s, -1, info_name(s, slot) + " entered the game\n", 2);
}

void sq_connect(void* r, int slot, const std::string& name, bool spectator, bool bot,
                const float* /*parms: a deathmatch body starts from scratch*/) {
  Q2Server& s = sq(r);
  if (slot < 0 || slot >= sh::kMaxClients) return;
  ClientInfo& c = s.clients[slot];
  if (c.active && (s.restored & (1u << slot)) != 0) {  // his body from a load: he takes it over
    s.restored &= ~(1u << slot);
    set_info(c.userinfo, "name", name);
    if (s.map != nullptr) fill_rows(s);
    return;
  }
  // Seated again after a level change (the network server's `begin`): the slot the rules kept
  // through the change is his, placed on the new map with what he carried and his score.
  if (c.active && (ctf_on(s) || c.spectator == spectator) && c.bot == bot && s.map != nullptr) {
    set_info(c.userinfo, "name", name);
    fill_rows(s);
    if ((s.entered_told & (1u << slot)) == 0) announce_entry(s, slot);  // said at the load
    s.entered_told &= ~(1u << slot);
    return;
  }
  c = ClientInfo{};
  c.active = true;
  if (!one_player(s)) s.console.push_back(name + " connected");  // the console's alone
  c.spectator = spectator;
  c.bot = bot;
  c.userid = s.next_userid++;
  c.entered_at = s.level_time;
  set_info(c.userinfo, "name", name);
  q2_logged(s, gc::log_comes(slot));
  q2_logged(s, gc::log_known(slot, "n\\" + name));
  pool_slot(s, slot).speedjump = false;
  s.players[slot] = Q2Player{};
  s.players[slot].time_budget_ms = kTimeBudgetMs;
  s.players[slot].want_spectator = spectator && deathmatch(s);
  if (spectator && ctf_on(s)) set_info(c.userinfo, "spectator", "1");  // what the seat goes by
  if (s.map != nullptr) q2_mods_connect(s, slot);
  ctf_arrived(s, slot);
  if (s.map != nullptr) spawn_player(s, slot, false);
  if (s.map != nullptr) fill_rows(s);
  if (s.map != nullptr) announce_entry(s, slot);
  q2_logged(s, gc::log_enters(slot));
}

void sq_drop(void* r, int slot) {
  Q2Server& s = sq(r);
  if (slot < 0 || slot >= sh::kMaxClients) return;
  if (s.map != nullptr && s.clients[slot].active) q2_mods_disconnect(s, slot);
  if (s.map != nullptr && s.clients[slot].active && !s.clients[slot].spectator)
    arrival_flash(s, slot, "sq_logout");
  if (s.map != nullptr && s.clients[slot].active)
    fight_print(s, -1, info_name(s, slot) + " disconnected\n", 2);
  if (s.map != nullptr && s.clients[slot].active) gz_tag_left(s, slot);
  if (s.map != nullptr && s.clients[slot].active) ctf_let_go(s, slot);
  if (s.clients[slot].active) q2_logged(s, gc::log_leaves(slot));
  s.clients[slot] = ClientInfo{};
  pool_slot(s, slot).speedjump = false;
  s.players[slot] = Q2Player{};
  if (s.map != nullptr) fill_rows(s);
}

// The rocket jump helper's question (rjump_rules.hpp): the launcher chosen when it is not in
// hand (its raising is waited for), and fired by the first command of a frame with the hand ready.
sh::RjumpReady sq_rocket_ready(void* r, int slot, sh::MoveCmd& /*cmd*/, std::string& why) {
  Q2Server& s = sq(r);
  Q2Player& p = s.players[slot];
  const int rl = int(SqWeapon::rocket_launcher);
  if (!p.alive || s.clients[slot].spectator || s.intermission_at > 0) return sh::RjumpReady::never;
  if (!sq_holds(p.body, rl)) {
    why = "You have no rocket launcher.\n";
    return sh::RjumpReady::never;
  }
  if (!sq_can_fire(p.body, rl)) {
    why = "You have no rockets.\n";
    return sh::RjumpReady::never;
  }
  if (p.hand.weapon != rl || (p.hand.pending >= 0 && p.hand.pending != rl)) {
    if (p.hand.pending != rl) fight_choose(s, slot, rl);
    return sh::RjumpReady::soon;
  }
  if (p.hand.state != SqHandState::ready || p.stepped) return sh::RjumpReady::soon;
  return sh::RjumpReady::now;
}

void sq_frame(void* r, const sh::Packet* packets, int count) {
  Q2Server& s = sq(r);
  if (s.map == nullptr || s.paused) return;
  s.rj_packets.assign(packets, packets + count);
  for (sh::Packet& p : s.rj_packets) {
    const bool shot = rjump_packet(s, p, &s, &sq_rocket_ready, s.level_time);
    if (p.client < 0 || p.client >= sh::kMaxClients) continue;
    // The view a shot turned is put back once it has fired: the view before it.
    const sh::Vec3f before = s.players[p.client].view_angles;
    take_packet(s, p);
    if (shot) s.players[p.client].view_angles = before;
  }
  s.host_time += s.sv.set.mintic;
  while (s.host_time + 1e-9 >= next_frame_time(s)) rules_frame(s);
  fill_rows(s);
}

CommandResult sq_client_command(void* r, int slot, const std::string& line) {
  Q2Server& s = sq(r);
  if (slot < 0 || slot >= sh::kMaxClients || !s.clients[slot].active) return CommandResult::bad;
  ge::quakec::Words w;
  ge::quakec::tokenize_words(line.c_str(), w);
  if (w.count == 0) return CommandResult::bad;
  const std::string cmd = ge::quakec::word(w, 0);
  // The intermission takes the scores, the help and the chat alone (q2_commands.hpp).
  const bool between = s.intermission_at > 0 && !commands_in_intermission(cmd);
  if (!between && screens_command(s, slot, cmd)) {
    fill_rows(s);
    return CommandResult::mod;
  }
  if (!between && cmd == "kill") {
    Q2Player& p = s.players[slot];
    if (p.alive && s.level_time >= p.respawn_time + kKillAfter) {
      p.god = false;
      if (s.opt.pack == gc::Q2Pack::ground_zero) gz_sphere_remove(s, slot);  // his sphere goes too
      fight_kill(s, slot, slot, -1);
    }
    fill_rows(s);
    return CommandResult::mod;
  }
  std::string rest;
  for (int i = 1; i < w.count; i++) rest.append(i > 1 ? " " : "").append(ge::quakec::word(w, i));
  if (!between && (cmd == "use" || cmd == "drop") &&
      commands_refuse_item(s, slot, cmd == "use", rest))
    return CommandResult::mod;
  if (!between && fight_command(s, slot, cmd, rest)) {
    fill_rows(s);
    return CommandResult::mod;
  }
  commands_run(s, slot, line);  // the chat, the cheats, the gestures; an unknown word is said
  fill_rows(s);
  return CommandResult::mod;
}

bool sq_console(void* r, const std::string& line) {
  Q2Server& s = sq(r);
  ge::quakec::Words w;
  ge::quakec::tokenize_words(line.c_str(), w);
  if (w.count == 0) return true;
  const std::string cmd = ge::quakec::word(w, 0);
  if ((cmd == "map" || cmd == "changelevel" || cmd == "gamemap") && w.count >= 2) {
    // A level string (q2_campaign.hpp): its shows first, the map, the spawn spot; a leading `!`
    // (stop the server when the map is missing) is taken off.
    std::string text(ge::quakec::word(w, 1));
    if (!text.empty() && text.front() == '!') text.erase(0, 1);
    const ge::classic::LevelString ls = ge::classic::level_string(text);
    s.pending_map = ls.map;
    s.cinematic = ls.shows;
    s.next_spawn = ls.spawn;
    s.pending_change = cmd == "map" ? MapChange::new_game : MapChange::change_level;
    return true;
  }
  if (cmd == "say" && w.count >= 2) {  // the operator's chat line, to everyone, as "console:"
    std::string text = line.substr(line.find_first_not_of(" \t", line.find("say") + 3));
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
      text = text.substr(1, text.size() - 2);
    NetEvent ev;
    ev.kind = EventKind::print;
    ev.to = 0xffffffffu;  // everyone
    ev.reliable = true;
    ev.level = 3;  // the chat level
    ev.text = "console: " + text + "\n";
    ev.time = s.level_time;
    s.console.push_back("console: " + text);
    s.out.events.push_back(std::move(ev));
    s.out.events_total++;
    return true;
  }
  if (cmd == "sv") {  // the game's own server words
    const std::string word = w.count >= 2 ? std::string(ge::quakec::word(w, 1)) : std::string();
    if (q2_same_name(word, "test")) {
      s.console.push_back("Svcmd_Test_f()");
      return true;
    }
    for (const char* ip : {"addip", "removeip", "listip", "writeip"})
      if (q2_same_name(word, ip)) return false;  // the network server's filter answers these
    s.console.push_back("Unknown server command \"" + word + "\"");
    return true;
  }
  if (cmd == "restart") {
    s.pending_map = s.map_name;
    s.pending_change = MapChange::restart;
    return true;
  }
  if (cmd == "serverinfo" && w.count >= 3) {  // a key every client is told (classic remix's)
    const std::string key(ge::quakec::word(w, 1)), value(ge::quakec::word(w, 2));
    auto at = std::find_if(s.serverinfo.begin(), s.serverinfo.end(),
                           [&](const auto& kv) { return kv.first == key; });
    if (at == s.serverinfo.end())
      s.serverinfo.emplace_back(key, value);
    else
      at->second = value;
    s.settings_changes++;
    return true;
  }
  if (cmd == "set" && w.count >= 3 && s.cvars.find(ge::quakec::word(w, 1)) != nullptr)
    return sq_console(r,
                      std::string(ge::quakec::word(w, 1)) + " \"" + ge::quakec::word(w, 2) + "\"");
  if (s.cvars.find(cmd) != nullptr) {
    if (w.count >= 2) {
      s.cvars.set(cmd, ge::quakec::word(w, 1), con::Source::local);
      if (cmd == "pm_speedjump")
        s.sv.set.move.speedjump = static_cast<float>(s.cvars.find(cmd)->number);
      if (cmd == "sv_physics") wear_physics(s);
    } else
      s.console.push_back(cmd + " is \"" + s.cvars.find(cmd)->value + "\"");
    return true;
  }
  return false;
}

void sq_user_info(void* r, int slot, const std::string& key, const std::string& value) {
  Q2Server& s = sq(r);
  if (slot < 0 || slot >= sh::kMaxClients || !s.clients[slot].active) return;
  if (key == "name" && value != info_name(s, slot))
    q2_logged(s, gc::log_known(slot, "n\\" + value));
  set_info(s.clients[slot].userinfo, key, value);
  if (key == "spectator") {
    // In capture the flag watching is having no side: asked for, his is given up.
    if (ctf_side(s, slot) != CtfSide::none && !value.empty() && value != "0")
      ctf_join(s, slot, CtfSide::none);
    s.players[slot].want_spectator = spectate_wish(s, slot);
  }
  if (key == "skin") ctf_dress(s, slot);
  if (key == "cl_speedjump") pool_slot(s, slot).speedjump = value == "1";  // the easy jump's ask
  if (key == kAimHelpKey) pool_slot(s, slot);  // the grant lands on a seat the pool keeps
  note_aim_help_info(s, slot, key, value);
  if (s.map != nullptr) fill_rows(s);
}

bool sq_pause(void* r, int /*slot*/, bool on) {
  Q2Server& s = sq(r);
  if (s.paused == on) return false;
  s.paused = on;
  s.world.paused = on;
  return true;
}

void sq_carry(void* /*r*/) {}  // a deathmatch body starts from scratch on every map

void sq_destroy(void* r) { delete static_cast<Q2Server*>(r); }

void sq_aid(const void* r, int slot, sh::MoveState& state, sh::SpeedJumpRules& air) {
  const Q2Server& s = *static_cast<const Q2Server*>(r);
  state = q2_aid_state(s, slot);
  air = sh::q2_jump_rules(q2_air_accelerate(s));
}

std::string sq_save_problem(const void* r) {
  return q2_save_problem(*static_cast<const Q2Server*>(r));
}

bool sq_save(const void* r, std::vector<uint8_t>& out, std::string& error, int64_t saved_unix) {
  return q2_save(*static_cast<const Q2Server*>(r), out, error, saved_unix);
}

std::vector<uint8_t> sq_take_autosave(void* r) {
  return std::exchange(static_cast<Q2Server*>(r)->autosave, std::vector<uint8_t>());
}

uint32_t sq_last_sequence(const void* r, int slot) {
  return static_cast<const Q2Server*>(r)->players[slot].last_sequence;
}

std::string sq_take_cinematic(void* r) {
  return std::exchange(static_cast<Q2Server*>(r)->cinematic, {});
}

void sq_clock(const void* r, int slot, int64_t& frame, double& age, sh::Vec3f& pushed) {
  const Q2Server& s = *static_cast<const Q2Server*>(r);
  frame = s.frame_number;
  age = s.host_time - s.level_time;
  pushed = s.players[slot].pushed;
}

void sq_area_bits(const void* r, const sh::Vec3f& eye, std::vector<uint8_t>& out) {
  map_area_bits(*static_cast<const Q2Server*>(r), eye, out);
}

constexpr RunnerCalls kQ2Calls = {"q2",
                                  &sq_start,
                                  &sq_connect,
                                  &sq_drop,
                                  &sq_frame,
                                  &sq_client_command,
                                  &sq_console,
                                  &sq_user_info,
                                  &sq_pause,
                                  &sq_carry,
                                  &sq_destroy,
                                  false,
                                  &q2_start_mods,
                                  true,
                                  true,
                                  &sq_aid,
                                  &sq_save_problem,
                                  &sq_save,
                                  &sq_take_autosave,
                                  &sq_last_sequence,
                                  &sq_take_cinematic,
                                  &sq_clock,
                                  &sq_area_bits};

}  // namespace detail::q2_server

Q2Server::Q2Server() { turns_by_offset = true; }
Q2Server::~Q2Server() = default;

std::unique_ptr<Q2Server> make_q2_server(const Q2ServerOptions& opt) {
  auto s = std::make_unique<Q2Server>();
  s->opt = opt;
  s->rng = ge::core::make_rng(opt.seed);
  register_cvars(*s);
  if (opt.pack == gc::Q2Pack::ground_zero) gz_cvars(*s);
  if (opt.pack == gc::Q2Pack::ctf) ctf_cvars(*s);
  add_aim_help(*s);
  s->console.push_back("==== InitGame ====");
  return s;
}

RulesRunner q2_runner(std::unique_ptr<Q2Server> s) {
  Q2Server* p = s.release();
  return {&kQ2Calls, p, p};
}

Q2Server* q2_of(const RulesRunner& r) {
  return r.calls == &kQ2Calls ? static_cast<Q2Server*>(r.rules) : nullptr;
}

void q2_hold_speed(const Q2Server& s, sh::Vec3f& velocity) {
  const float most = static_cast<float>(s.cvars.find("sv_maxvelocity")->number);
  velocity.x = std::clamp(velocity.x, -most, most);
  velocity.y = std::clamp(velocity.y, -most, most);
  velocity.z = std::clamp(velocity.z, -most, most);
}

sh::MoveState q2_aid_state(const Q2Server& s, int slot) {
  const Q2Player& p = s.players[slot];
  sh::MoveState m;
  m.origin = unpack(p.move.origin);
  m.velocity = unpack(p.move.velocity);
  m.ground = p.on_ground ? 0 : -1;
  m.waterlevel = p.water_level;
  const bool playing = p.alive && !s.clients[slot].spectator && s.intermission_at <= 0;
  m.type = playing ? sh::MoveType::normal : sh::MoveType::none;
  return m;
}

float q2_air_accelerate(const Q2Server& s) {
  return deathmatch(s) ? static_cast<float>(s.cvars.find("sv_airaccelerate")->number) : 0;
}

profiles::MoveFeel q2_move_feel(const Q2Server& s) {
  profiles::MoveFeel f;
  if (s.worn_feel != nullptr) {
    f = *s.worn_feel;  // another game's ground, air and collision
  } else {
    f.air_accelerate = q2_air_accelerate(s);
    f.land_pause = s.cvars.find("sv_landjump")->integer() == 0;
    f.surface_lift = s.cvars.find("sv_waterjump")->integer() == 0;
  }
  f.body = static_cast<uint8_t>(ge::shooter::body_number(s.body));  // and another game's boxes
  return f;
}

profiles::MoveFeel q2_move_feel(const Q2Server& s, int slot) {
  profiles::MoveFeel f = q2_move_feel(s);
  const ClientInfo& c = s.clients[slot];
  // A client that is not told the feel predicts the stock landing and lift: at 1 they stay his.
  bool told = c.bot;
  for (const auto& [k, v] : c.userinfo)
    if (k == "*ge_ext") told = told || (std::atoi(v.c_str()) & 64) != 0;
  if (!told && s.cvars.find("sv_landjump")->integer() < 2) f.land_pause = true;
  if (!told && s.cvars.find("sv_waterjump")->integer() < 2) f.surface_lift = true;
  return f;
}

void sq_dress(const Q2Server& s, WorldEntity& e) {
  if (e.modelindex <= 0 || size_t(e.modelindex) >= s.model_looks.size()) return;
  const profiles::Look* l = s.model_looks[size_t(e.modelindex)];
  if (l == nullptr) return;
  e.skin = l->skin;
  e.origin = e.origin + sh::Vec3f{l->offset[0], l->offset[1], l->offset[2]};
  if (l->to.ends_with(".bsp")) {
    e.turns = false;
    e.effects = 0;
    e.render_fx = 0;
  }
}

void q2_frames_alone(Q2Server& s, int frames) {
  bool active[sh::kMaxClients];
  for (int i = 0; i < sh::kMaxClients; i++) {
    active[i] = s.clients[i].active;
    s.clients[i].active = false;
  }
  const int64_t until = s.frame_number + frames;  // tenths, whatever `sv_fps` is
  while (s.frame_number < until) rules_frame(s);
  for (int i = 0; i < sh::kMaxClients; i++) s.clients[i].active = active[i];
  s.host_time = s.level_time;
  fill_rows(s);
}

void q2_rebuild(Q2Server& s) {
  fill_lists(s);
  s.sv.set.max_edicts = std::max(s.sv.set.max_edicts, int(s.world.entities.size()) + 8);
  s.sv.edicts.assign(size_t(s.sv.set.max_edicts), sh::Edict{});
  fill_rows(s);
}

void q2_spawn(Q2Server& s, int slot) {
  spawn_player(s, slot, false);
  fill_rows(s);
}

bool q2_console(Q2Server& s, const std::string& line) { return sq_console(&s, line); }

void q2_user_info(Q2Server& s, int slot, const std::string& key, const std::string& value) {
  sq_user_info(&s, slot, key, value);
}

void q2_connect(Q2Server& s, int slot, const std::string& name) {
  sq_connect(&s, slot, name, false, false, nullptr);
}

bool sq_give(Q2Server& s, int slot, int item) {
  if (item < 0 || item >= kSqItemCount || dm_left_out(s, item)) return false;
  Q2Player& p = s.players[slot];
  if (!p.alive) return false;
  const SqItem& it = kSqItems[item];
  p.body.health = static_cast<int>(p.health);
  const int grenades = p.body.ammo[static_cast<int>(it.ammo)];  // its kind's before
  if (!sq_pick_up(item, p.body, deathmatch(s), skill(s), s.level_time)) return false;
  p.health = static_cast<float>(p.body.health);
  if (it.kind == SqKind::weapon && fight_anyflag(s, 8192)) {  // infinite ammo: a full stock
    const int k = static_cast<int>(it.ammo);
    p.body.ammo[k] = std::max(p.body.ammo[k], std::min(1000, p.body.max_ammo[k]));
  }
  p.taken.push_back(item);
  fight_took(s, slot, item, grenades);
  return true;
}

void q2_logged(Q2Server& s, std::string_view line) {
  gc::log_line(s.match_log, static_cast<int64_t>(s.level_time * 1000), line);
}

}  // namespace shooters_edge::server
