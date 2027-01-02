// Quake III Arena's recording read into the shared demo state (q3_demo_play.hpp): each snapshot
// read, the entry points and the eye's glide.
//
// ge:summary Quake III Arena's recording into the shared demo state: frames, lists, entities, lines
// ge:keywords q3 demo dm_68 next_q3 playback demo-state snapshot
// ge:skill shooter replay
// ge:test tests/shooters_edge_q3_demo_play_test.cpp
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"

#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/sound/drawn_sounds.hpp"
#include "shooters_edge/client/view/view_jolt.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play_internal.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/net/gen3_voice.hpp"

namespace shooters_edge::client {

using namespace detail::q3_demo_play;

namespace detail::q3_demo_play {

// r_respawns: each pickup heard matched to the nearest item of its row gone from the frame, which
// is then due back by the game's own clock; every item due back within a second is the scene's.
// One not back a while after it was due (a map's own wait, a team's pick) is forgotten.
void take_back(Play& p, Q3Scene& scene, const std::array<bool, gc::kQ3MaxEntities>& seen,
               int32_t now) {
  const std::span<const gc::Q3Item> items = gc::q3_items(true);
  gc::Q3Pickup how;
  how.game_type = scene.game_type;
  for (size_t n = 0; n < p.lying.size(); ++n)
    if (seen[n]) p.lying[n].back_at = 0;  // there (again)
  std::erase_if(p.picked, [&](const Play::Picked& pick) {
    if (now - pick.time > kPickedForMs) return true;
    size_t best = p.lying.size();
    float best_d = kPickedReach * kPickedReach;
    for (size_t n = 0; n < p.lying.size(); ++n) {
      const Play::Lying& l = p.lying[n];
      if (seen[n] || l.item != pick.item || l.back_at != 0) continue;
      const ge::shooter::Vec3f d = l.origin - pick.at;
      const float d2 = d.x * d.x + d.y * d.y + d.z * d.z;
      if (d2 < best_d) best_d = d2, best = n;
    }
    if (best == p.lying.size()) return false;  // not gone yet: the next frame's
    Play::Lying& l = p.lying[best];
    const int32_t secs =
        size_t(l.item) < items.size() ? gc::q3_return_seconds(items[size_t(l.item)], how) : 0;
    if (secs > 0)
      l.back_at = pick.time + secs * 1000;
    else
      l = {};
    return true;
  });
  for (size_t n = 0; n < p.lying.size(); ++n) {
    Play::Lying& l = p.lying[n];
    if (l.back_at == 0) continue;
    if (now - l.back_at > kOverdueMs) {
      l = {};
      continue;
    }
    const int32_t left = l.back_at - now;
    if (left < 0 || left > kReturningShownMs) continue;
    Q3SceneReturning r;
    r.entity = int32_t(n);
    r.item = l.item;
    r.origin = l.origin;
    r.angles = l.angles;
    r.left_ms = left;
    scene.returning.push_back(r);
  }
}

// A speaker's loop beside a moving thing's (90 to 127), as DemoEntity::loop_volume's byte.
constexpr int kSpeakerLoop = 181;

void read_snapshot(Demo& d, Play& p) {
  DemoState& s = d.state;
  const net::Q3ServerStream& stream = p.reader.stream;
  const net::Q3Snapshot& snap = stream.newest;
  const net::Q3PlayerState me = net::q3_player_of(stream);
  p.hosted = q3_hosted_sounds_on(&stream);
  // The pieces' splats, unless a mod's client game sounds its own.
  s.takes_drawn_once = true;
  for (const DemoSound& heard : drawn_sounds().take_once())
    if (!p.hosted) s.started.push_back(heard);
  s.time = double(snap.server_time) / 1000.0;
  // The snapshot's bits mark the areas hidden; the state keeps the areas shown.
  s.areas.resize(size_t(snap.area_bytes));
  for (size_t i = 0; i < s.areas.size(); ++i) s.areas[i] = uint8_t(~snap.areas[i]);
  s.view_height = float(me.view_height);
  s.eye = {me.origin[0], me.origin[1], me.origin[2] + float(me.view_height)};
  s.eye_unset = false;
  s.own_at = ge::shooter::Vec3f{me.origin[0], me.origin[1], me.origin[2]};
  s.angles = {me.view_angles[0], me.view_angles[1], me.view_angles[2]};
  s.velocity = {me.velocity[0], me.velocity[1], me.velocity[2]};
  s.velocity_read = true;
  s.player = me.client;
  s.intermission =
      me.move_type == gc::kQ3MoveIntermission || me.move_type == gc::kQ3MoveSoloIntermission;
  s.following = (me.move_flags & gc::kQ3MfFollow) != 0;
  s.teleport_bit = (me.entity_flags & gc::kQ3EfTeleportBit) != 0;
  s.stats[kStatHealth] = me.stats[gc::kQ3StatHealth];
  s.stats[kStatArmour] = me.stats[gc::kQ3StatArmor];
  s.stats[kStatActiveWeapon] = me.weapon;
  const int32_t unseen_until = me.powerups[gc::kQ3PowerInvisibility];
  s.cloak_left_s =
      unseen_until != 0 ? std::max(0.0, (unseen_until - snap.server_time) / 1000.0) : -1.0;
  // The view model's number, none in this game: 1 while one of ours fills the slot, for the
  // window's own hand to hold (q3_demo_weapon); this game's drawer holds any other.
  s.stats[kStatWeapon] = server::q3_holds_ours(p.wear, me);
  s.stats[kStatAmmo] =
      me.weapon >= 0 && me.weapon < gc::kQ3MaxWeapons ? me.ammo[size_t(me.weapon)] : 0;
  if (me.client >= 0 && size_t(me.client) < kSlots)
    s.frags[size_t(me.client)] = me.persistant[gc::kQ3PersScore];

  take_own_events(s, p, me, snap.server_time);
  if (me.velocity[2] < 0 && me.ground_entity == gc::kQ3EntityNone) p.falling = -me.velocity[2];
  // A hard landing dips the eye; a picture between snapshots glides it on from there.
  if (p.landed != 0 && !(view_jolt_strength() > 0))  // v_jolt dips it in its place
    s.eye.z += gc::q3_land_dip(p.land_dip, snap.server_time - p.landed);
  // A crouch or standing up glides the eye to its new height.
  if (p.height_read && me.view_height != p.height)
    p.ducked = snap.server_time, p.duck_change = float(me.view_height - p.height);
  p.height = me.view_height, p.height_read = true;
  s.eye.z -= gc::q3_glide_left(p.duck_change, snap.server_time - p.ducked, gc::kQ3DuckGlideMs);
  announce(s, p, me, snap.server_time);
  warn(s, p, me, snap.server_time);
  // What the mod's own client game started since the last snapshot, as it named them.
  for (Q3HostedSound& h : q3_hosted_sounds_take(&stream)) {
    DemoSound sound;
    std::string_view name = h.name;
    if (name.starts_with("sound/")) name.remove_prefix(6);
    sound.name = kept_name(std::string(name));
    sound.channel = h.channel;
    sound.entity = h.local ? me.client : h.entity;
    sound.origin = h.placed ? h.origin : s.eye;
    sound.attenuation = h.local ? 0.0f : 1.0f;
    s.started.push_back(sound);
  }
  // A new blow kicks the view; the stride, the run and the blow move it, the dead view lies.
  if (me.damage_event != p.damage_seen && me.damage_count > 0) {
    p.blow = gc::q3_blow(me.damage_yaw, me.damage_pitch, me.damage_count,
                         me.stats[gc::kQ3StatHealth], s.angles, snap.server_time);
    if (const ge::shooter::Vec3f way = gc::q3_blow_way(me.damage_yaw, me.damage_pitch);
        way.x != 0 || way.y != 0 || way.z != 0)
      knock_blow(s.knocks, way, float(me.damage_count));
  }
  p.damage_seen = me.damage_event;
  s.kick = {};
  if (!s.intermission) {
    const gc::Q3ViewMotion m = motion_of(p, me, s.angles, snap.server_time);
    s.kick = m.angles;
    s.eye.z += m.lift;
  }

  for (DemoEntity& e : s.entities) e.present = false;
  for (DemoEntity& e : s.players) e.present = false;
  std::array<bool, gc::kQ3MaxEntities> seen = {};
  std::array<bool, kSlots> torn = {};  // gibbed this frame: the match scan's (demo_scan.hpp)
  const std::span<const gc::Q3Item> items = gc::q3_items(true);
  Q3Scene scene;
  scene.time_ms = snap.server_time;
  // Players the server sends moving on (cg_smoothClients) are drawn where their line has them.
  scene.runs_on = q3_play_switches().smooth_clients;
  {
    const std::string& info = p.reader.stream.game.strings[size_t(net::kQ3CsServerInfo)];
    scene.game_type = ge::gen3::packet_number(info_get(info, "g_gametype"));
    // Another game's weapons in the slots: drawn and heard as their own.
    p.wear = server::q3_wear(
        info_get(p.reader.stream.game.strings[size_t(net::kQ3CsSystemInfo)], "sv_wear"));
    scene.wear = p.wear;
    // Our rules' spelling, or the one a hosted module of the pack's sends.
    for (const char* key : {"g_obeliskrespawndelay", "g_obeliskRespawnDelay"})
      if (const std::string down = info_get(info, key); !down.empty())
        scene.obelisk_down_s = ge::gen3::packet_number(down);
  }
  // A slot another game's weapon fills hums with nothing of the slot's own.
  const auto worn_slot = [&p](int32_t weapon) {
    return p.wear != nullptr && weapon > gc::kQ3WeaponNone && weapon < gc::kQ3WeaponCount &&
           p.wear->arm[size_t(weapon)] != nullptr;
  };
  for (int i = 0; i < snap.entity_count; i++) {
    const net::Q3EntityState& e = stream.entity(snap, i);
    if (e.number < 0 || e.number >= gc::kQ3MaxEntities) continue;
    q3_scene_add(scene, e);
    const size_t n = size_t(e.number);
    seen[n] = true;
    const ge::shooter::Vec3f at = gc::q3_at(e.pos, snap.server_time);
    // An entity that is only an event carries it in its kind; any other in its event field,
    // whose high bits change when the same event comes again.
    const bool only_event = e.type >= gc::kQ3KindEvents;
    const int32_t mark = only_event ? e.type : e.event;
    if (mark != 0 && mark != p.event[n]) {
      const int32_t event = only_event ? e.type - gc::kQ3KindEvents : e.event & ~gc::kQ3EventBits;
      Happened h;
      h.entity = e.number, h.event = event, h.parm = e.event_parm, h.weapon = e.weapon;
      h.quad = (e.powerups & (1 << gc::kQ3PowerQuad)) != 0;
      // A player's own entity speaks with its voice; an event apart names whose it was.
      h.voice = e.number < gc::kQ3MaxClients ? e.number : only_event ? e.client : -1;
      h.at = at;
      take_event(s, p, h, snap.server_time);
      Q3EffectAsk left;
      left.event = event, left.parm = e.event_parm, left.weapon = e.weapon;
      left.client = e.client, left.other = e.other_entity, left.count = e.time;
      left.at = at, left.far = {e.origin2[0], e.origin2[1], e.origin2[2]};
      left.angles = {e.angles[0], e.angles[1], e.angles[2]};
      left.viewer = me.client;
      left.rail_ms = q3_play_switches().rail_ms;
      const bool bullet = event == gc::kQ3EvBulletHitWall || event == gc::kQ3EvBulletHitFlesh;
      if (bullet) {
        left.has_muzzle = muzzle_of(stream, snap, e.other_entity, left.muzzle);
        left.tracer_chance = q3_play_switches().tracer_chance;
        left.tracer_length = q3_play_switches().tracer_length;
        left.tracer_width = q3_play_switches().tracer_width;
      }
      const size_t before = p.effects.size();
      if (e.client >= 0 && e.client < int32_t(kSlots))
        left.colour = s.top[size_t(e.client)], left.colour2 = s.bottom[size_t(e.client)];
      q3_effects_start(left, snap.server_time, p.effects);
      // A tracer whizzes by halfway along its streak.
      for (size_t k = before; k < p.effects.size() && !p.hosted; ++k) {
        const Q3SceneEffect& streak = p.effects[k].shown;
        if (streak.kind != Q3EffectKind::tracer) continue;
        DemoSound whizz;
        whizz.entity = kWorldEntity;
        whizz.origin = (streak.at + streak.to) * 0.5f;
        whizz.channel = kQ3ChanAny;
        whizz.name = "weapons/machinegun/buletby1.wav";
        s.started.push_back(whizz);
      }
      if (event == gc::kQ3EvItemRespawn) p.returned[n] = snap.server_time;
      // A death's notice: every one is kept for whoever reads the match (the hot spots).
      if (event == gc::kQ3EvObituary && e.other_entity >= 0 && e.other_entity < int32_t(kSlots)) {
        DemoNotice told;
        told.victim = e.other_entity;
        told.killer =
            e.other_entity2 >= 0 && e.other_entity2 < int32_t(kSlots) ? e.other_entity2 : -1;
        told.what = means_word(e.event_parm);
        told.at = at;
        take_notice(s, told);
      }
      if (event == gc::kQ3EvGibPlayer && e.client >= 0 && size_t(e.client) < kSlots)
        torn[size_t(e.client)] = true;
      if (event == gc::kQ3EvObituary) tell_death(s, p, me, e);
      // The player's own, at another player's hands, is kept for the board.
      if (event == gc::kQ3EvObituary && e.other_entity == me.client) {
        const bool by_player = e.other_entity2 >= 0 && e.other_entity2 < 64;
        p.killer = by_player && e.other_entity2 != me.client ? e.other_entity2 : -1;
        p.killed_at = snap.server_time;
      }
    }
    p.event[n] = mark;
    if (only_event) continue;

    DemoEntity& x = s.entities[n];
    x = DemoEntity{};
    x.origin = at;
    x.angles = gc::q3_at(e.apos, snap.server_time);
    x.frame = e.frame;
    x.effects = e.flags;
    x.solid = e.solid;
    x.loop = e.loop_sound;
    switch (e.type) {
      case gc::kQ3KindGeneral:
      case gc::kQ3KindMover:
        x.model = e.solid == kQ3SolidBrush   ? model_index(s, "*" + std::to_string(e.model))
                  : e.model < kQ3NamedModels ? e.model
                                             : 0;
        x.more[0] = e.model2 > 0 && e.model2 < kQ3NamedModels ? e.model2 : 0;
        x.present = true;
        break;
      case gc::kQ3KindItem:
        // One the map laid (a dropped one is marked) lies here until a pickup takes it.
        if (e.model2 == 0 && (e.flags & gc::kQ3EfNoDraw) == 0)
          p.lying[n] = {e.model, at, x.angles, 0};
        else
          p.lying[n] = {};
        if (e.model > 0 && size_t(e.model) < items.size()) {
          x.model = model_index(s, items[size_t(e.model)].models[0]);
          x.more[0] = model_index(s, items[size_t(e.model)].models[1]);
        }
        x.own_drawn = true;  // the scene's item bobs and turns (q3_things.cpp); one copy only
        x.present = true;
        break;
      case gc::kQ3KindPlayer:
        x.present = true;
        x.dead = (e.flags & gc::kQ3EfDead) != 0;
        // The weapon in their hands hums, unless the server gave them a loop of its own.
        if (x.loop == 0 && !x.dead && !worn_slot(e.weapon))
          x.loop = hum_index(q3_weapon_hum(e.weapon, (e.flags & gc::kQ3EfFiring) != 0));
        // Whoever flies hums with it, over every other loop of theirs.
        if ((e.powerups & (1 << gc::kQ3PowerFlight)) != 0) x.loop = hum_index(q3_flight_hum());
        // A player's entity has his own number; a body left lying only names whose it was.
        if (e.client >= 0 && size_t(e.client) < kSlots && e.number == e.client) {
          DemoEntity& body = s.players[size_t(e.client)];
          body = x;
          body.frame = e.legs_anim & ~gc::kQ3AnimToggle;
          body.vwep = e.weapon;
        }
        break;
      case gc::kQ3KindMissile:
        if (x.loop == 0 && !worn_slot(e.weapon)) x.loop = hum_index(q3_missile_hum(e.weapon));
        x.shot = e.weapon == gc::kQ3RocketLauncher    ? ge::shooter::Launch::rocket
                 : e.weapon == gc::kQ3GrenadeLauncher ? ge::shooter::Launch::grenade
                                                      : ge::shooter::Launch::none;
        [[fallthrough]];
      case gc::kQ3KindGrapple:
        x.present = true;
        break;
      case gc::kQ3KindSpeaker:  // nothing drawn; one that sounds by itself is heard
        // One that goes round (a torch, a machine) is present for its loop alone, a little under a
        // moving thing's: 90 to its 127.
        x.present = x.loop != 0;
        x.loop_volume = kSpeakerLoop;
        if (!p.hosted) speak(s, p, e, at, snap.server_time);
        break;
      default:  // a beam, a portal, a trigger: nothing the shared state draws
        break;
    }
  }
  for (size_t n = 0; n < torn.size() && n < s.players.size(); n++) s.players[n].gib = torn[n];
  for (size_t n = 0; n < seen.size(); n++)
    if (!seen[n]) p.event[n] = 0;
  // Who is firing now, for the next frame's shots (this frame's were heard against the last).
  // A chaingun whose holder lets go winds down, heard once as its barrel slows.
  const std::array<bool, gc::kQ3MaxClients> was_firing = p.firing;
  std::array<int32_t, gc::kQ3MaxClients> held{};
  p.firing = {};
  for (int i = 0; i < snap.entity_count; i++) {
    const net::Q3EntityState& e = stream.entity(snap, i);
    if (e.type == gc::kQ3KindPlayer && e.number >= 0 && e.number < gc::kQ3MaxClients) {
      p.firing[size_t(e.number)] = (e.flags & gc::kQ3EfFiring) != 0;
      held[size_t(e.number)] = e.weapon;
    }
  }
  if (me.client >= 0 && me.client < gc::kQ3MaxClients && !seen[size_t(me.client)]) {
    p.firing[size_t(me.client)] = (me.entity_flags & gc::kQ3EfFiring) != 0;
    held[size_t(me.client)] = me.weapon;
  }
  for (size_t n = 0; n < held.size() && !p.hosted; n++) {
    if (held[n] != gc::kQ3Chaingun || !was_firing[n] || p.firing[n]) continue;
    DemoSound wind;
    wind.entity = int32_t(n);
    wind.origin = n < s.entities.size() && s.entities[n].present ? s.entities[n].origin : s.eye;
    wind.channel = kQ3ChanWeapon;
    wind.name = kept_name(std::string(q3_wind_down()));
    s.started.push_back(wind);
  }
  // The watched player is in no entity of the frame: their own weapon hums where they stand.
  if (me.client >= 0 && me.client < gc::kQ3MaxClients && !seen[size_t(me.client)] &&
      !s.intermission && me.stats[gc::kQ3StatHealth] > 0) {
    const bool firing = (me.entity_flags & gc::kQ3EfFiring) != 0;
    const bool flying = me.powerups[gc::kQ3PowerFlight] != 0;
    if (const int hum = hum_index(flying                 ? q3_flight_hum()
                                  : worn_slot(me.weapon) ? std::string_view()
                                                         : q3_weapon_hum(me.weapon, firing));
        hum != 0 || me.loop_sound != 0) {
      DemoEntity& own = s.entities[size_t(me.client)];
      own = DemoEntity{};
      own.origin = {me.origin[0], me.origin[1], me.origin[2]};
      own.loop = hum != 0 ? hum : me.loop_sound;  // else what the server says: lava's hiss
      own.present = true;
    }
  }
  q3_scene_own(scene, me);
  for (Q3SceneFigure& fig : scene.figures) {
    if (fig.own && p.landed != 0) fig.landed_ms = p.landed, fig.land_dip = p.land_dip;
    // The first colour, one bit a channel; white outside 1 to 7.
    const int32_t c1 =
        fig.client >= 0 && size_t(fig.client) < kSlots ? s.top[size_t(fig.client)] : 0;
    if (c1 >= 1 && c1 <= 7)
      for (size_t k = 0; k < 3; ++k) fig.glow[k] = uint8_t((c1 >> k & 1) * 255);
  }
  {
    // Who is on the viewer's team, where the game has teams.
    const std::vector<std::string>& told = p.reader.stream.game.strings;
    const bool teams = ge::gen3::packet_number(info_get(told[size_t(net::kQ3CsServerInfo)],
                                                        "g_gametype")) >= gc::kQ3GameTeam;
    const int32_t mine = me.persistant[gc::kQ3PersTeam];
    for (Q3SceneFigure& fig : scene.figures) {
      if (!teams || fig.client < 0 || size_t(fig.client) >= kSlots) continue;
      const std::string& who = told[size_t(kQ3CsPlayers) + size_t(fig.client)];
      const int32_t team = who.empty() ? -1 : ge::gen3::packet_number(info_get(who, "t"));
      fig.friend_of_viewer = team >= 0 && team == mine;
      fig.red_team = team == gc::kQ3TeamRed;
    }
  }
  for (Q3SceneFigure& fig : scene.figures) {
    if (fig.entity < 0 || fig.entity >= gc::kQ3MaxEntities) continue;
    if (const int32_t healed = p.healed[size_t(fig.entity)];
        healed != 0 && healed <= snap.server_time)
      fig.medkit_ms = snap.server_time - healed;
    // A shot is new to one scene, the first made after it, however the clocks stand (the
    // player's own is fired ahead of the server's frames): there it has just left the weapon.
    const size_t n = size_t(fig.entity);
    if (p.fired[n] == 0) continue;
    // The scene it is new to is remembered by its clock, so the same frame read twice says
    // the same.
    if (p.flashed[n] != p.fired[n]) p.flashed[n] = p.fired[n], p.flashed_at[n] = snap.server_time;
    const bool fresh = p.flashed_at[n] == snap.server_time;
    fig.fired_ms = fresh ? 0 : std::max(snap.server_time - p.fired[n], gc::kQ3FlashMs + 1);
    fig.shot_stamp = p.fired[n];
    fig.flash_ms = fig.fired_ms;
  }
  for (Q3SceneItem& item : scene.items)
    if (const int32_t since = p.returned[size_t(item.entity)]; since != 0)
      item.back_ms = snap.server_time - since;
  take_back(p, scene, seen, snap.server_time);
  // A destroyed obelisk sounds as it starts coming back, five seconds before it stands.
  for (const Q3SceneBase& base : scene.bases) {
    const auto n = size_t(base.entity);
    if (scene.game_type != gc::kQ3GameObelisk || base.state != 2) {
      p.base_down[n] = 0, p.base_rung[n] = false;
      continue;
    }
    if (p.base_down[n] == 0) p.base_down[n] = snap.server_time;
    const int32_t dark_ms = (scene.obelisk_down_s - 5) * 1000;
    if (p.base_rung[n] || p.hosted || snap.server_time - p.base_down[n] <= dark_ms) continue;
    p.base_rung[n] = true;
    DemoSound back;
    back.entity = kWorldEntity;
    back.origin = base.origin;
    back.channel = kQ3ChanBody;
    back.name = "items/obelisk_respawn.wav";
    s.started.push_back(back);
  }
  // A kamikaze's fire falls back in two seconds after it went off: heard everywhere.
  for (Q3LiveEffect& blast : p.effects) {
    if (blast.shown.kind != Q3EffectKind::kamikaze || blast.rung ||
        snap.server_time < blast.born_ms + kQ3KamikazeFallsBackMs)
      continue;
    blast.rung = true;
    if (p.hosted) continue;
    DemoSound back;
    back.entity = me.client;
    back.origin = s.eye;
    back.attenuation = 0.0f;
    back.name = "items/kam_implode.wav";
    s.started.push_back(back);
  }
  q3_effects_show(p.effects, snap.server_time, scene);
  q3_scene_lines(scene);
  const std::shared_ptr<Q3DemoView> view = own_view(p);
  view->scene = std::move(scene);
  s.module_view = view;
  s.frames++;
}

void Play::take_view(DemoState& s) const {
  const auto* was = dynamic_cast<const Q3DemoView*>(s.module_view.get());
  if (was == nullptr || was->stream == nullptr) return;
  const auto view = std::make_shared<Q3DemoView>(*was);
  view->stream = &reader.stream;
  s.module_view = view;
}

}  // namespace detail::q3_demo_play

void q3_play_begin(Demo& d) {
  d.state.format = DemoFormat::q3;
  d.state.module = &q3_client_module;
  d.state.protocol = net::kQ3Protocol;
  d.state.view_height = 26;
  d.pos = 0;
  d.module_state.state = std::make_unique<Play>();
}

int q3_hear_ahead(Demo& d, const gc::Q3PlayerState& ahead) {
  Play* p = play_of(d);
  if (d.state.format != DemoFormat::q3 || p == nullptr) return 0;
  Happened h;
  h.entity = ahead.client;
  h.voice = ahead.client;
  h.own = true;
  h.weapon = ahead.weapon;
  h.quad = ahead.powerups[gc::kQ3PowerQuad] != 0;
  h.at = {ahead.origin[0], ahead.origin[1], ahead.origin[2]};
  const auto felt = [&](int32_t event, int32_t parm) {
    h.event = event;
    h.parm = parm;
    take_event(d.state, *p, h, ahead.command_time);
    if (h.event == gc::kQ3EvFireWeapon) p->shot_ahead = ahead.command_time;
    if (const float rise = gc::q3_step_rise(h.event); rise != 0) {
      // A step up before the last one's glide is done rises from what is left of it.
      const float left =
          gc::q3_glide_left(p->step_change, ahead.command_time - p->stepped, gc::kQ3StepGlideMs);
      p->step_change = std::min(gc::kQ3StepMost, left + rise);
      p->stepped = ahead.command_time;
    }
  };
  const int started = ge::gen3::own_events_ahead(p->own, ahead, gc::kQ3EventBits, felt);
  if (ahead.velocity[2] < 0 && ahead.ground_entity == gc::kQ3EntityNone)
    p->falling = -ahead.velocity[2];
  if (p->height_ahead_read && ahead.view_height != p->height_ahead) {
    p->ducked_ahead = ahead.command_time;
    p->duck_change_ahead = float(ahead.view_height - p->height_ahead);
  }
  p->height_ahead = ahead.view_height, p->height_ahead_read = true;
  return started;
}

int32_t q3_flash_ahead_ms(const Demo& d, int32_t time_ms) {
  const auto* p = static_cast<const Play*>(d.module_state.state.get());
  if (d.state.format != DemoFormat::q3 || p == nullptr || p->shot_ahead == 0) return -1;
  return time_ms >= p->shot_ahead ? time_ms - p->shot_ahead : -1;
}

float q3_eye_glide(const Demo& d, int32_t time_ms) {
  if (d.state.format != DemoFormat::q3 || !d.module_state.state) return 0;
  const auto& p = *static_cast<const Play*>(d.module_state.state.get());
  float at = p.landed != 0 && !(view_jolt_strength() > 0)
                 ? gc::q3_land_dip(p.land_dip, time_ms - p.landed)
                 : 0;
  at -= gc::q3_glide_left(p.step_change, time_ms - p.stepped, gc::kQ3StepGlideMs);
  at -= gc::q3_glide_left(p.duck_change_ahead, time_ms - p.ducked_ahead, gc::kQ3DuckGlideMs);
  return at;
}

ge::shooter::Vec3f q3_view_kick(const Demo& d, const gc::Q3PlayerState& me,
                                ge::shooter::Vec3f angles, int32_t time_ms, float& lift) {
  lift = 0;
  if (d.state.format != DemoFormat::q3 || !d.module_state.state) return {};
  const auto& p = *static_cast<const Play*>(d.module_state.state.get());
  const gc::Q3ViewMotion m = motion_of(p, me, angles, time_ms);
  lift = m.lift;
  return m.angles;
}

const net::Q3ServerStream* q3_demo_stream(const Demo& d) {
  if (d.state.format != DemoFormat::q3 || !d.module_state.state) return nullptr;
  return &static_cast<const Play*>(d.module_state.state.get())->reader.stream;
}

DemoRead next_q3(Demo& d, std::string& error) {
  Play* p = play_of(d);
  if (p == nullptr) {
    error = "the recording was not begun as Quake III Arena's";
    return DemoRead::error;
  }
  p->reader.file = d.bytes;
  p->reader.at = d.pos;
  for (;;) {
    const Q3DemoRead read = q3_demo_next(p->reader, error);
    d.pos = p->reader.at;
    if (read == Q3DemoRead::error) return DemoRead::error;
    if (read == Q3DemoRead::end) {
      // A live broadcast's recording that ran out waits for its next block (tv_live.hpp).
      if (d.growing && !p->reader.marked) {
        p->reader.cut = false;
        return DemoRead::end;
      }
      d.truncated = d.truncated || p->reader.cut;
      d.ended = true;
      return DemoRead::end;
    }
    const net::Q3MessageNews& news = p->reader.news;
    if (news.game_state) {
      new_level(d, *p);
      const size_t n = p->reader.message_bytes;
      ge::classic::read_game_state_start(
          {reinterpret_cast<const char*>(d.bytes.data()) + (d.pos - n), n}, d.state.recorded_start);
    }
    if (!news.watched.empty()) d.state.watched.take(news.watched);
    for (int32_t c = news.first_command; c <= news.last_command; c++)
      take_command(d, *p, p->reader.stream.command(c));
    net::gen3_voice_read(news.tail, d.state.voice);
    if (!news.snapshot_valid || d.state.levels == 0) continue;
    if (!d.before_entry && (p->reader.stream.newest.flags & ge::gen3::kSnapNotActive)) continue;
    read_snapshot(d, *p);
    wear_figures(d.state, *p);
    return DemoRead::frame;
  }
}

void q3_view_between(const DemoModuleView& from, const DemoModuleView& to, float f,
                     std::shared_ptr<DemoModuleView>& drawn, const DemoViewAround& around) {
  if (!drawn || drawn.use_count() != 1) drawn = std::make_shared<Q3DemoView>();
  Q3DemoView& out = static_cast<Q3DemoView&>(*drawn);
  out = static_cast<const Q3DemoView&>(to);
  const auto scene_of = [](const DemoModuleView* v) {
    return v != nullptr ? &static_cast<const Q3DemoView*>(v)->scene : nullptr;
  };
  q3_scene_glide(static_cast<const Q3DemoView&>(from).scene, f, out.scene, scene_of(around.before),
                 scene_of(around.next), around.spans);
}

void q3_view_late(const DemoModuleView& to, float late_s, std::shared_ptr<DemoModuleView>& drawn) {
  if (!drawn || drawn.use_count() != 1) drawn = std::make_shared<Q3DemoView>();
  Q3DemoView& out = static_cast<Q3DemoView&>(*drawn);
  out = static_cast<const Q3DemoView&>(to);
  for (Q3SceneFigure& fig : out.scene.figures)
    if (fig.flash_ms >= 0) fig.flash_ms += int32_t(late_s * 1000);
  q3_scene_run_on(out.scene, int32_t(late_s * 1000));
}

const Q3DemoView* q3_demo_view(const DemoState& ds) {
  if (ds.format != DemoFormat::q3 || ds.module != &q3_client_module) return nullptr;
  return static_cast<const Q3DemoView*>(ds.module_view.get());
}

}  // namespace shooters_edge::client
