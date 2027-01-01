// Quake II's runner, its frame (q2_server.hpp states the rules): a player's command through
// the move, the intermission, each view, respawns, the 10 Hz rules frame, and the world's rows
// and lists the host reads.
//
// ge:summary Quake II's runner: commands moved, intermission, the 10 Hz frame, the world's rows
// ge:keywords q2 q2-runner run-command intermission frame-100ms fill-world world-rows mirror-pool
// ge:skill shooter
// ge:test tests/shooters_edge_q2_server_test.cpp
#include <algorithm>
#include <cstdlib>

#include "shooters_edge/games/q2/server/q2_server_internal.hpp"

#include "shooters_edge/games/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"

namespace shooters_edge::server {

void turn_player(Q2Player& p, const int16_t (&want)[3]) {
  for (int k = 0; k < 3; k++) {
    p.move.delta_angles[k] = int16_t(want[k] - p.cmd_angles[k]);
    p.forced_angles[k] = want[k];
  }
  p.forced = true;
  p.turned = true;
}

using namespace detail::q2_server;

namespace detail::q2_server {

void note_turns(Q2Server& s) {
  constexpr float kDegreesATurn = 360.0f / 65536;
  for (int i = 0; i < sh::kMaxClients; i++) {
    Q2Player& p = s.players[i];
    const bool living = s.clients[i].active && p.alive;
    const int16_t(&now)[3] = p.move.delta_angles;
    if (s.clients[i].active && (p.turned || !std::equal(now, now + 3, p.told_delta))) {
      float to[3];
      for (int k = 0; k < 3; k++) {
        p.told_delta[k] = now[k];
        to[k] = float(int16_t(p.cmd_angles[k] + now[k])) * kDegreesATurn;
      }
      p.turned = false;
      s.tell_turn(i, s.alive[i] && living, {to[0], to[1], to[2]}, p.told_delta);
    }
    s.alive[i] = living;
  }
}

void run_command(Q2Server& s, int slot, const sh::MoveCmd& c, int64_t turns_taken) {
  q2_mods_pre_think(s, slot);
  Q2Player& p = s.players[slot];
  if (s.clients[slot].spectator && s.intermission_at <= 0 && spectate_command(s, slot, c)) return;
  ge::classic::Q2Move pm;
  pm.s = p.move;
  if (s.intermission_at > 0 || (!p.alive && p.hunter_cam != -1))  // or riding a hunter sphere
    pm.s.type = ge::classic::Q2Type::freeze;
  else if (p.noclip && p.alive)  // `noclip` (q2_commands.hpp): the spectator's flight, no walls
    pm.s.type = ge::classic::Q2Type::spectator;
  else if (pm.s.type != ge::classic::Q2Type::spectator || !s.clients[slot].spectator)
    pm.s.type = p.alive    ? ge::classic::Q2Type::normal
                : p.gibbed ? ge::classic::Q2Type::gib  // his head: the gib's box, no input
                           : ge::classic::Q2Type::dead;
  pm.s.gravity = static_cast<int16_t>(float(s.cvars.find("sv_gravity")->integer()) * p.gravity);
  pm.cmd = ge::classic::q2_command(c);  // the jump button the up move (q2_move.hpp)
  const bool takes_view = s.opt.clients_take_view || ((s.opt.view_takers >> slot) & 1u) != 0;
  if (takes_view && turns_taken >= 0) {  // what he has added himself comes off the view he names
    int16_t added[3];
    s.taken_offset(slot, turns_taken, added);
    for (int k = 0; k < 3; k++) pm.cmd.angles[k] = int16_t(pm.cmd.angles[k] - added[k]);
    if (!p.turned && turns_taken >= int64_t{s.turns[slot].count}) p.forced = false;
  } else if (takes_view && p.forced &&  // a sender that says nothing: once he looks where turned
             std::equal(p.forced_angles, p.forced_angles + 3, pm.cmd.angles)) {
    for (int k = 0; k < 3; k++) pm.s.delta_angles[k] = p.told_delta[k] = 0;
    p.forced = p.turned = false;
  }
  pm.changed = p.changed;
  ge::classic::q2_feel(pm, q2_move_feel(s, slot));
  if (s.clients[slot].protocol != 0)  // a stock client's flight, as it predicts it
    ge::classic::q2_fly_for_protocol(pm, s.clients[slot].protocol);
  list_blockers(s);
  MapWorld mw{&s, p.alive ? sh::kSqMaskPlayerSolid : sh::kSqMaskDeadSolid};
  const bool was_on_ground = p.on_ground;
  ge::classic::q2_move(pm, mw.world());
  p.move = pm.s;
  p.changed = false;
  for (int i = 0; i < 3; i++) p.cmd_angles[i] = pm.cmd.angles[i];
  if (!p.alive) p.pressed = static_cast<uint8_t>(p.pressed | (c.buttons & ~p.buttons));
  p.buttons = c.buttons;
  p.view_angles = pm.view_angles;
  p.mins = pm.mins;
  p.maxs = pm.maxs;
  p.view_height = pm.view_height;
  p.water_level = pm.water_level;
  p.water_type = pm.water_type;
  p.on_ground = pm.ground_entity >= 0;
  p.ground = pm.ground_entity;
  if (p.noclip && p.alive) {  // flying: no water, no falls, no triggers, no pickups
    p.water_level = 0;
    p.water_type = 0;
    p.old_fall = 0;
  }
  if (!p.alive || s.clients[slot].spectator || s.intermission_at > 0) return;
  gz_gravity_touch(s, slot);  // Ground Zero's gravity triggers, for his next move
  if (p.noclip) {
    if (c.impulse >= 1 && c.impulse <= kSqWeaponCount)
      fight_choose(s, slot, impulse_weapon(s, c.impulse));
    if ((c.buttons & sh::kButtonAttack) != 0 && !p.stepped) {
      p.stepped = true;
      fight_step(s, slot, true);
    }
    return;
  }
  fight_moved(s, slot, was_on_ground, pm.cmd.up);
  grapple_pull(s, slot);
  touch_items(s, slot);
  map_touch(s, slot);
  if (c.impulse >= 1 && c.impulse <= kSqWeaponCount)
    fight_choose(s, slot, impulse_weapon(s, c.impulse));
  // The first command of the frame that presses attack steps the hand at once.
  if ((c.buttons & sh::kButtonAttack) != 0 && !p.stepped) {
    p.stepped = true;
    fight_step(s, slot, true);
  }
}

// The commands a packet brings: those a lost packet left unrun (up to the two it carries), then
// its newest. A packet older than the last one run brings nothing.
void take_packet(Q2Server& s, const sh::Packet& pk) {
  if (pk.client < 0 || pk.client >= sh::kMaxClients || !s.clients[pk.client].active) return;
  Q2Player& p = s.players[pk.client];
  if (p.last_sequence != 0 && pk.sequence <= p.last_sequence) return;
  const uint32_t gap = p.last_sequence == 0 ? 0 : pk.sequence - p.last_sequence - 1;
  const int lost = gap > 2 ? 2 : static_cast<int>(gap);
  const bool check = s.cvars.find("sv_speedcheck")->on();
  for (int i = 2 - lost; i <= 2; i++) {
    p.time_budget_ms -= pk.cmds[i].msec;
    if (check && p.time_budget_ms < 0) {
      s.moves_held++;
      continue;
    }
    s.sv.ran.push_back({pk.client, pk.cmds[i]});  // for a recording's commands track
    run_command(s, pk.client, pk.cmds[i], pk.turns_taken);
    spectate_follow(s, pk.client);  // the chase cameras on him, behind his new view
  }
  p.last_sequence = pk.sequence;
  q2_mods_post_think(s, pk.client);
}

// The intermission begins: the dead stand up, and everyone is moved to its spot (the first
// `info_player_intermission`, else the first start) and frozen there facing its angles, with no
// weapon and no model, until a button is pressed 5 s on.
void start_intermission(Q2Server& s) {
  s.intermission_at = s.level_time;
  if (s.match_log.on) {  // the scores, best first
    std::vector<int> order;
    for (int i = 0; i < sh::kMaxClients; i++)
      if (s.clients[i].active && !s.clients[i].spectator) order.push_back(i);
    std::stable_sort(order.begin(), order.end(),
                     [&](int a, int b) { return s.players[a].frags > s.players[b].frags; });
    for (const int i : order)
      q2_logged(s, gc::log_score(static_cast<int32_t>(s.players[i].frags), s.clients[i].ping_ms, i,
                                 info_name(s, i)));
  }
  screens_intermission(s);
  for (const std::string& l : fight_midair_report(s)) fight_print(s, -1, l);
  // One of the first four intermission spots: 0..3 steps on from the first, wrapping round
  // (so with three, the first twice as often); none, the first start.
  const Q2Entity* spot = nullptr;
  std::vector<const Q2Entity*> spots;
  for (const Q2Entity& e : s.entities)
    if (e.classname == "info_player_intermission") spots.push_back(&e);
  if (!spots.empty()) {
    const auto steps = static_cast<size_t>(ge::core::int_in(s.rng, 0, 3));
    spot = spots[steps % spots.size()];
  }
  for (const Q2Entity& e : s.entities)
    if (spot == nullptr && e.classname == "info_player_start") spot = &e;
  sh::Vec3f at = spot != nullptr ? spot->origin : sh::Vec3f{};
  if (q2_same_name(s.map_name, "fact1")) at = {1037, 1100, 222};  // a portal there garbled it
  const sh::Vec3f look = spot != nullptr ? spot->angles : sh::Vec3f{};
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!s.clients[i].active) continue;
    Q2Player& p = s.players[i];
    if (!p.alive && !s.clients[i].spectator) spawn_player(s, i, false);
    const float pos[3] = {at.x, at.y, at.z};
    for (int k = 0; k < 3; k++) {
      p.move.origin[k] = static_cast<int16_t>(num::to_int32(pos[k] * 8));
      p.move.velocity[k] = 0;
    }
    p.move.type = ge::classic::Q2Type::freeze;
    const int16_t want[3] = {to_short_angle(look.x), to_short_angle(look.y), 0};
    turn_player(p, want);
    p.changed = true;
    p.view_angles = {look.x, look.y, 0};
  }
}

// The intermission's frame: past 5 s, any button pressed leaves for the next map, however long
// it takes; a deathmatch with no person in it (bots alone) leaves by itself after 20 s.
void intermission_frame(Q2Server& s) {
  if (s.game_over || !s.pending_map.empty() ||
      s.level_time <= s.intermission_at + kIntermissionHold + 0.001)
    return;
  bool people = false;
  for (const ClientInfo& c : s.clients) people = people || (c.active && !c.bot);
  const bool over =
      deathmatch(s) && !people && s.level_time + 0.001 >= s.intermission_at + kIntermissionMost;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (over || (s.clients[i].active && s.players[i].buttons != 0)) {
      s.pending_map = s.next_map;
      s.cinematic = s.next_cinematic;
      s.game_over = s.next_map.empty();
      s.pending_change = MapChange::change_level;
      return;
    }
}

// A living player's figure as others see it: a third of the view's pitch, the view's yaw, and a
// lean into a strafe of four times `sv_rollangle` at `sv_rollspeed` sideways (less below it).
sh::Vec3f figure_angles(const Q2Server& s, const Q2Player& p) {
  float pitch = p.view_angles.x;
  if (pitch > 180) pitch -= 360;
  const float most = static_cast<float>(s.cvars.find("sv_rollangle")->number);
  const float at = static_cast<float>(s.cvars.find("sv_rollspeed")->number);
  const float side = sh::dot(unpack(p.move.velocity), sh::angle_vectors(p.view_angles).right);
  const float size = side < 0 ? -side : side;
  const float lean = size < at ? size * most / at : most;
  return {pitch / 3, p.view_angles.y, (side < 0 ? -lean : lean) * 4};
}

// The walk a player's client asked to draw itself (`cl_stride`: 1 the bob and the run's tilt, 2
// the gun's stride sway), from his user info; 0 none.
static int own_walk(const Q2Server& s, int slot) {
  for (const auto& [k, v] : s.clients[slot].userinfo)
    if (k == "cl_stride") return std::atoi(v.c_str()) & 3;
  return 0;
}

// The player's view this frame (games/shooters_edge/games/q2/defs/q2_view.hpp): the bob, the tilts
// and the kicks into `Q2Player::seen`; dead, the view lying on its side, looking up at the killer.
void view_frame(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  ge::classic::Q2ViewSettings set;
  set.run_pitch = static_cast<float>(s.cvars.find("run_pitch")->number);
  set.run_roll = static_cast<float>(s.cvars.find("run_roll")->number);
  set.bob_up = static_cast<float>(s.cvars.find("bob_up")->number);
  set.bob_pitch = static_cast<float>(s.cvars.find("bob_pitch")->number);
  set.bob_roll = static_cast<float>(s.cvars.find("bob_roll")->number);
  set.gun_x = static_cast<float>(s.cvars.find("gun_x")->number);
  set.gun_y = static_cast<float>(s.cvars.find("gun_y")->number);
  set.gun_z = static_cast<float>(s.cvars.find("gun_z")->number);
  ge::classic::Q2ViewIn in;
  in.velocity = unpack(p.move.velocity);
  in.view_angles = p.view_angles;
  in.view_height = p.view_height;
  in.health = p.health;
  in.on_ground = p.on_ground;
  in.ducked = (p.move.flags & ge::classic::kSqDucked) != 0;
  in.dead = !p.alive;
  const int own = own_walk(s, slot);
  in.own_walk = (own & 1) != 0;
  in.own_gun_walk = (own & 2) != 0;
  const float scale = in.ducked ? 4.0f : 1.0f;  // the stride's clock, as the view reads it
  const int stride = static_cast<int>(p.view.bob_time * scale);
  p.seen = ge::classic::step_q2_view(p.view, set, in);
  if (static_cast<int>(p.view.bob_time * scale) != stride) fight_stride(s, slot);
  if (p.alive) return;
  float yaw = p.view_angles.y;
  if (p.killer >= 0 && p.killer != slot && p.killer < sh::kMaxClients) {
    const sh::Vec3f to = unpack(s.players[p.killer].move.origin) - unpack(p.move.origin);
    if (to.x != 0 || to.y != 0)
      yaw = static_cast<float>(ge::core::libm::atan2(to.y, to.x) * 180 / 3.14159265358979323846);
  }
  p.dead_angles = {ge::classic::kQ2DeadPitch, yaw, ge::classic::kQ2DeadRoll};
}

// The dead who may respawn, on the first frame past 1 s after dying: by a fresh press of attack
// since he died (deathmatch; holding it through the death does not count) or of any button
// (co-op), or at once with `dmflags` 1024 (forced respawn, deathmatch only); by himself after 2 s
// in midair.
void respawn_frame(Q2Server& s) {
  for (int i = 0; i < sh::kMaxClients; i++) {
    Q2Player& p = s.players[i];
    if (!s.clients[i].active || s.clients[i].spectator || p.alive) continue;
    if (s.level_time <= p.died_at + kRespawnAfter + 0.001) continue;
    const bool by_himself =
        fight_midair(s) && s.level_time >= p.died_at + sh::kMidairRespawn - 0.001;
    // Single player asks for the load menu instead (q2_save.hpp).
    const bool attack = (p.pressed & sh::kButtonAttack) != 0;
    if ((deathmatch(s) && (attack || fight_dmflag(s, 1024) || by_himself)) ||
        (coop(s) && p.pressed != 0)) {
      // A respawn takes his wish as it stands: to watching, or back, with no check and no word.
      if (deathmatch(s)) s.clients[i].spectator = p.want_spectator;
      spawn_player(s, i, true);
    }
  }
}

// The level time the next rules frame starts at: the next tenth, or a step into this one.
double next_frame_time(const Q2Server& s) {
  if (s.sub + 1 >= s.fps / 10) return double(s.frame_number + 1) * kFrameSeconds;
  return double(s.frame_number) * kFrameSeconds + double(s.sub + 1) * double(s.step);
}

// A frame between tenths (`sv_fps` past 10): the movers, the shots, the drops and the pieces step,
// the dead may respawn and a limit may end the level; the 10 Hz world waits for its tenth.
void fast_frame(Q2Server& s) {
  s.fast_number++;
  s.sub++;
  s.tenth = false;
  s.level_time = double(s.frame_number) * kFrameSeconds + double(s.sub) * double(s.step);
  if (s.intermission_at > 0) return;
  map_frame(s);
  fight_missiles(s);
  fight_drops(s);
  gibs_frame(s);
  if (fight_limits(s) || s.exit_now) {
    s.exit_now = false;
    start_intermission(s);
    return;
  }
  respawn_frame(s);
}

// One rules frame: the time advances, the dead who press attack a second after dying respawn.
void rules_frame(Q2Server& s) {
  if (s.sub + 1 < s.fps / 10) {
    fast_frame(s);
    return;
  }
  s.sub = 0;
  s.tenth = true;
  s.fast_number++;
  if (s.frame_number % kTimeBudgetFrames == 0)
    for (Q2Player& p : s.players) p.time_budget_ms = kTimeBudgetMs;
  s.frame_number++;
  s.level_time = double(s.frame_number) * kFrameSeconds;
  for (Q2Player& p : s.players) p.pushed = {};
  q2_mods_start_frame(s);
  bool placed[sh::kMaxClients] = {};
  spectate_frame(s, placed);  // before anything else moves
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!placed[i]) continue;
    spawn_player(s, i, false);  // no body left behind, at a spawn spot as a respawn picks
    s.players[i].respawn_time = s.level_time;
    if (s.clients[i].spectator) continue;
    arrival_flash(s, i, "sq_login");  // back to play: the login flash and a short hold
    s.players[i].move.flags |= ge::classic::kSqTimeTeleport;
    s.players[i].move.time = kRespawnHold;
  }
  item_frame(s);
  screens_frame(s);
  if (s.intermission_at > 0) {
    intermission_frame(s);
    return;
  }
  map_frame(s);
  if (s.frame_number == 2) {
    drop_items(s);
    gz_tag_start(s);  // Ground Zero's tag: a token where the map placed none
  }
  monster_frame(s);
  campaign_frame(s);
  fight_missiles(s);
  fight_drops(s);
  gz_tag_frame(s);
  ctf_frame(s);
  techs_frame(s);
  gibs_frame(s);
  for (int i = 0; i < sh::kMaxClients; i++) {  // the hands no command stepped this frame
    Q2Player& p = s.players[i];
    if (s.clients[i].active && !p.stepped) fight_step(s, i, (p.buttons & sh::kButtonAttack) != 0);
    p.stepped = false;
    if (s.clients[i].active) fight_body_frame(s, i);
  }
  lent_arms_frame(s);
  lent_monsters_frame(s);
  for (int i = 0; i < sh::kMaxClients; i++)  // the bodies' frames, once the frame is done
    if (s.clients[i].active && !s.clients[i].spectator) pose_player(s, i);
  ctf_look_frame(s);
  fight_tell_teams(s);
  commands_frame(s);  // a completed switch leaves the last weapon for `weaplast`
  for (int i = 0; i < sh::kMaxClients; i++)  // and what each sees of it, and its tint
    if (s.clients[i].active) {
      view_frame(s, i);
      blend_frame(s, i);
    }
  if (fight_limits(s) || s.exit_now) {
    s.exit_now = false;
    start_intermission(s);
    return;
  }
  respawn_frame(s);
  q2_save_frame(s);  // single player's dead: a button asks for the load menu
}

void fill_rows(Q2Server& s) {
  note_turns(s);
  RulesWorld& w = s.world;
  w.time = s.level_time;
  w.paused = s.paused;
  for (int i = 0; i < sh::kMaxClients; i++) {
    const ClientInfo& c = s.clients[i];
    const Q2Player& p = s.players[i];
    WorldClient& wc = w.clients[i];
    wc.active = c.active;
    wc.spectator = c.spectator;
    wc.bot = c.bot;
    wc.userid = c.userid;
    wc.name.clear();
    for (const auto& [k, v] : c.userinfo)
      if (k == "name") wc.name = v;
    wc.userinfo = c.userinfo;
    wc.ping_ms = c.ping_ms;
    wc.entered_at = c.entered_at;
    if (wc.layout != p.layout) wc.layout = c.active ? p.layout : std::string();
    if (wc.inventory != p.inventory) wc.inventory = c.active ? p.inventory : std::vector<int16_t>();
    wc.numbers = {};
    WorldEntity& e = w.entities[size_t(i) + 1];
    e = {};
    if (!c.active) continue;
    wc.numbers.health = p.health;
    wc.numbers.armour = float(p.body.armour_count);
    wc.numbers.armour_type = kSqArmours[static_cast<int>(p.body.armour)].normal;
    // The HUD's four counters: shells, bullets, rockets, cells.
    const SqAmmo shown[4] = {SqAmmo::shells, SqAmmo::bullets, SqAmmo::rockets, SqAmmo::cells};
    for (int k = 0; k < 4; k++) wc.numbers.ammo[k] = float(p.body.ammo[static_cast<int>(shown[k])]);
    // The bots' numbers: the weapon in hand and those carried as bits (1 << the weapon's index),
    // and every ammunition from shells on.
    // (the rows these 32 bits hold; Quake III Arena's past them are left out).
    constexpr int kBits = 31;
    wc.numbers.held = p.hand.weapon < kBits ? int32_t(1) << p.hand.weapon : 0;
    for (int k = 0; k < kSqWeaponCount && k < kBits; k++)
      if (sq_holds(p.body, k)) wc.numbers.carried |= int32_t(1) << k;
    for (int k = 1; k < kSqAmmoKinds; k++) wc.numbers.stock[k - 1] = float(p.body.ammo[k]);
    wc.numbers.frags = p.frags;
    wc.numbers.view_z = p.view_height;
    wc.numbers.view_set = true;
    wc.numbers.own_walk = own_walk(s, i);
    const bool still = s.intermission_at > 0 || c.spectator;  // no bob, no kick
    const sh::Vec3f off =
        still ? sh::Vec3f{0, 0, s.intermission_at > 0 ? 0 : p.view_height} : p.seen.offset;
    const sh::Vec3f kick = still ? sh::Vec3f{} : p.seen.kick;
    const float offs[3] = {off.x, off.y, off.z}, kicks[3] = {kick.x, kick.y, kick.z};
    const sh::Vec3f go = p.seen.gun_offset, ga = p.seen.gun_angles;
    const float guns[6] = {go.x, go.y, go.z, ga.x, ga.y, ga.z};
    for (int k = 0; k < 3; k++) {
      wc.numbers.view_offset[k] = offs[k];
      wc.numbers.kick[k] = kicks[k];
      wc.numbers.gun_offset[k] = still ? 0 : guns[k];
      wc.numbers.gun_angles[k] = still ? 0 : guns[k + 3];
    }
    wc.numbers.fov = fight_fov(s, i);
    if (gz_sphere_view(s, i)) {  // riding a hunter sphere: its wide eye, 8 up
      wc.numbers.fov = 140;
      wc.numbers.view_z = 8;
      wc.numbers.view_offset[0] = wc.numbers.view_offset[1] = 0;
      wc.numbers.view_offset[2] = 8;
    }
    wc.numbers.rdflags = sq_power_shown(p.ir_until - s.level_time) ? 4 : 0;  // IR goggles
    for (int k = 0; k < 4; k++) {
      const bool none = s.intermission_at > 0;
      wc.numbers.blend[k] = none ? 0 : p.blend[k];
      wc.numbers.blend_apart[k] = none ? 0 : p.blend_apart[k];
      wc.numbers.damage_blend[k] = none ? 0 : p.damage_blend[k];
    }
    e.free = false;
    e.origin = unpack(p.move.origin);
    e.velocity = unpack(p.move.velocity);
    e.angles = p.alive ? figure_angles(s, p) : sh::Vec3f{0, p.view_angles.y, 0};
    e.view_angles = p.alive || c.spectator ? p.view_angles : p.dead_angles;  // dead: lying there
    e.mins = p.mins;
    e.maxs = p.maxs;
    e.absmin = e.origin + p.mins;
    e.absmax = e.origin + p.maxs;
    e.flags = p.on_ground ? sh::kFlagOnGround : 0;
    e.waterlevel = p.water_level;
    e.watertype = (p.water_type & sh::kSqLava) != 0    ? sh::kContentsLava
                  : (p.water_type & sh::kSqSlime) != 0 ? sh::kContentsSlime
                                                       : sh::kContentsWater;
    e.health = p.health;
    e.frame = p.pose.frame;
    const bool unseen = c.spectator || s.intermission_at > 0;
    e.modelindex = unseen ? 0 : s.player_model;
    e.carried_model = unseen || !p.alive ? 0 : s.carried_models[p.hand.weapon];
    if (p.gibbed && !unseen) {  // thrown apart: his head lies where his body is
      gibs_player_head(s, i, e.modelindex, e.skin);
      e.frame = 0;
      e.origin.z += p.mins.z;
      e.angles = {0, p.dead_angles.y, 0};
    } else if (p.gibbed) {
      e.modelindex = 0;
    }
    if (!p.alive && p.hunter_cam != -1) e.modelindex = 0;  // his view rides a hunter sphere
    if (s.opt.pack == gc::Q2Pack::ground_zero) e.render_fx |= 0x8000;  // seen through IR goggles
    if (p.disguised) e.render_fx |= 1 << 18;  // Ground Zero's disguise: its folder's skin
    if (p.alive && s.intermission_at <= 0) {  // the powers held, blinking as they run out
      for (const SqPower& pw : sq_powers())
        if ((pw.effects | pw.render) != 0 && sq_power_shown(p.*pw.until - s.level_time)) {
          e.effects |= pw.effects;
          e.render_fx |= pw.render;
        }
      if (p.god) {  // god mode: a white shell
        e.effects |= kSqColourShellEffect;
        e.render_fx |= kSqGodShellRender;
      }
      if (gz_tag_holder(s, i)) e.effects |= kGzTagTrailEffect;  // the token's holder
      if (s.level_time < p.power_flash) {  // power armour that took a blow: its plate or shell
        if (p.body.counts[sq_item("item_power_shield")] > 0) {
          e.effects |= kSqColourShellEffect;
          e.render_fx |= kSqShieldShellRender;
        } else {
          e.effects |= kSqPowerScreenEffect;
        }
      }
    }
  }
  // The frame's sounds by the names the players were told (`sv_wear`).
  if (!s.looks.empty())
    for (NetEvent& ev : s.out.events)
      if (ev.kind == EventKind::sound)
        if (const profiles::Look* l = profiles::look_of(s.looks, ev.text); l != nullptr)
          ev.text = std::string(l->to);
  for (size_t i = 0; i < s.entities.size(); i++) {  // the items shown or hidden
    const Q2Entity& m = s.entities[i];
    if (m.item < 0) continue;
    sh::WorldEntity& e = w.entities[1 + sh::kMaxClients + i];
    e.free = m.gone || m.hidden;
    // Where it lies: dropped to the floor 0.2 s in, as a loaded level has it (a worn look's own
    // offset kept, sq_dress).
    e.origin = m.origin;
    if (e.modelindex > 0 && size_t(e.modelindex) < s.model_looks.size())
      if (const profiles::Look* l = s.model_looks[size_t(e.modelindex)]; l != nullptr)
        e.origin = e.origin + sh::Vec3f{l->offset[0], l->offset[1], l->offset[2]};
    // Its glow, once: on the tenth it showed (a frame between tenths shows none).
    e.event = !e.free && s.tenth && m.back_frame == s.frame_number ? kSqItemBackEvent : 0;
    // Taken in deathmatch: how long until it shows again, and the model it will show.
    const bool waits = e.free && !m.gone && m.hidden && m.respawn_at > s.level_time;
    e.back_in = waits ? static_cast<float>(m.respawn_at - s.level_time) : -1;
    e.back_model = waits ? m.modelindex : 0;
  }
  map_rows(s);
  monster_rows(s);
  targets_rows(s);
  fight_rows(s);
  ctf_rows(s);
  fight_power_frame(s);
  bar_rows(s);
  mirror_pool(s);
}

// The pool's trace (`sh::Server::world_trace`): the map and its solid movers as a shot meets them
// (solid and windows), the hit as the world's row (0 the world, a mover's row) or -1.
sh::HullTrace pool_trace(const void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                         sh::Vec3f end) {
  const auto& s = *static_cast<const Q2Server*>(ctx);
  const ge::classic::Q2Trace t = map_trace(s, start, mins, maxs, end, sh::kSqSolid | sh::kSqWindow);
  sh::HullTrace tr;
  tr.allsolid = t.all_solid;
  tr.startsolid = t.start_solid;
  tr.inopen = !t.all_solid;
  tr.fraction = t.fraction;
  tr.endpos = t.all_solid ? start : t.end;
  tr.plane.normal = t.normal;
  tr.plane.dist = t.normal.x * t.end.x + t.normal.y * t.end.y + t.normal.z * t.end.z;
  tr.plane.type = sh::plane_type(t.normal);
  tr.ent = t.entity;
  return tr;
}

// The world's rows mirrored into the loop's pool (`sv.edicts`), which the QuakeWorld endpoint, the
// listen's view and the hit tests still read by slot: the same entities, as the world shows them.
void mirror_pool(Q2Server& s) {
  const RulesWorld& w = s.world;
  if (s.sv.edicts.size() < w.entities.size()) return;  // sized at the map's start
  s.sv.time = s.host_time;
  if (s.tracer != nullptr) {
    const ge::bsp::Model& m = s.map->models[0];
    s.world_solid = sh::brushes_solid(*s.tracer, 0, {}, {m.mins[0], m.mins[1], m.mins[2]},
                                      {m.maxs[0], m.maxs[1], m.maxs[2]});
    s.sv.brushes = &s.world_solid;
    s.sv.world_ctx = &s;
    s.sv.world_trace = &pool_trace;
  }
  pool_from_rows(w, s.sv);
  list_blockers(s);  // for whoever traces the finished frame (the bots, the listen's view)
  // A live monster blocks as its box (the bots' senses take only a solid one as a foe; a body
  // lying dead does not block).
  for (const Q2Monster& m : s.monsters) {
    const size_t row = size_t(map_row(m.entity));
    const Q2Entity& me = s.entities[size_t(m.entity)];
    if (row < w.entities.size() && !me.gone && !me.hidden && me.health > 0)
      s.sv.edicts[row].solid = sh::kSolidSlidebox;
  }
  // How fast a mover turns, which the rows do not carry: a lever tipping over is stepped clear of.
  for (const int32_t n : roster(s).brushes) {
    const Q2Entity& e = s.entities[size_t(n)];
    const size_t row = size_t(map_row(n));
    if (row < w.entities.size() && !e.gone) s.sv.edicts[row].avelocity = e.avelocity;
  }
  // A hurting field stands as its box while it is there, though nothing draws it: the bots' way
  // waits on one something removes (boss1's before its wall button, gone once a plate is pressed).
  for (const int32_t n : roster(s).hurts) {
    const Q2Entity& f = s.entities[size_t(n)];
    const size_t row = size_t(map_row(n));
    if (f.gone || row >= w.entities.size()) continue;
    if (!f.trigger) continue;  // turned off by its name (ware1's tracks, dead once the cube is out)
    sh::Edict& e = s.sv.edicts[row];
    if (!e.free) continue;
    e.free = false;
    e.origin = f.origin;
    e.mins = f.mins;
    e.maxs = f.maxs;
    e.size = f.maxs - f.mins;
    e.absmin = f.origin + f.mins;
    e.absmax = f.origin + f.maxs;
    e.modelindex = 0;
    e.health = 0;
  }
  if (s.sv.clients.size() < size_t(sh::kMaxClients)) s.sv.clients.resize(sh::kMaxClients);
  for (int i = 0; i < sh::kMaxClients; i++) {
    s.sv.edicts[size_t(i) + 1].view_ofs = {0, 0, s.players[i].view_height};
    sh::ClientSlot& slot = s.sv.clients[size_t(i)];
    slot.active = s.clients[i].active;
    slot.spectator = s.clients[i].spectator;
    slot.bot = s.clients[i].bot;
    slot.last_sequence = s.players[i].last_sequence;
  }
}

void fill_lists(Q2Server& s) {
  RulesWorld& w = s.world;
  w.map_name = s.map_name;
  w.map_title.clear();
  if (!s.map->entities.empty()) w.map_title = s.map->entities[0].get_any_case("message");
  // The music: the world's `music` (a track's name) when set, else its `sounds` (a number).
  if (!s.map->entities.empty()) {
    w.cd_track = s.map->entities[0].get_any_case("music");
    if (w.cd_track.empty()) w.cd_track = s.map->entities[0].get_any_case("sounds");
  } else {
    w.cd_track.clear();
  }
  // The other game's things the rules wear (`sv_wear`): every name as the players are told it,
  // in the lists the window and the wire both read; the names were looked up as the map started.
  s.model_looks.assign(s.models.size(), nullptr);
  for (size_t i = 0; i < s.models.size(); i++)
    if (const profiles::Look* l = profiles::look_of(s.looks, s.models[i]); l != nullptr) {
      s.model_looks[i] = l;
      s.models[i] = std::string(l->to);
    }
  for (std::string& name : s.sounds)
    if (const profiles::Look* l = profiles::look_of(s.looks, name); l != nullptr)
      name = std::string(l->to);
  w.models = s.models;
  w.sounds = s.sounds;
  w.vwep.clear();
  w.statics.clear();
  w.max_clients = sh::kMaxClients;
  w.entities.assign(
      1 + sh::kMaxClients + s.entities.size() + kQ2Missiles + kQ2Drops + kQ2Bodies + kQ2Gibs,
      WorldEntity{});
  w.entity_count = static_cast<int>(w.entities.size());
  bar_start(s);
  w.entities[0].free = false;
  w.entities[0].modelindex = 1;
  for (size_t i = 0; i < s.entities.size(); i++) {
    const Q2Entity& m = s.entities[i];
    WorldEntity& e = w.entities[1 + sh::kMaxClients + i];
    // Triggers, fields and the map's points are never drawn.
    e.free =
        m.gone || m.hidden || ((m.trigger || m.classname.rfind("trigger_", 0) == 0) && m.pad == 0);
    e.origin = m.origin;
    e.angles = m.angles;
    e.modelindex = m.modelindex;
    // An item turns where it lies, unless the map placed it untouchable (NO_TOUCH, 2).
    e.turns = m.item >= 0 && sq_turns(m.item) && (m.spawnflags & 2) == 0;
    e.effects = e.turns ? kSqTurnEffect : 0;
    e.render_fx = m.item >= 0 && (m.spawnflags & 2) == 0 ? kSqGlowRender : 0;  // its light pulses
    if (gz_tag_token(m.item)) e.effects |= kGzTagTrailEffect;
    if (m.pad != 0) {  // a teleporter's disc: the pad's skin and specks, the exit plain
      e.skin = m.pad == 1 ? 1 : 0;
      e.effects = m.pad == 1 ? kSqTeleporterEffect : 0;
      e.mins = kDiscMins;
      e.maxs = kDiscMaxs;
      e.solid_box = true;
    }
    sq_dress(s, e);
  }
}

}  // namespace detail::q2_server

}  // namespace shooters_edge::server
