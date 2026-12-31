// Quake II runner's fight (q2_fight.hpp; the rules in q2_server.hpp and q2_combat.hpp): the
// fight's side the server calls: precache, spawn, the body's frames, limits, a step, a kill and
// obituaries, the weapon chosen, and the calls monsters make. Damage, shots and missiles are
// in q2_fight_damage.cpp, q2_fight_shots.cpp and q2_fight_missiles.cpp.
//
// ge:summary Quake II runner's fight: precache, body frames, kills and obituaries, monster shots
// ge:keywords q2 fight obituary death frags use-weapon weapnext body-frame fraglimit monster-shots
// ge:skill shooter
// ge:test tests/shooters_edge_q2_fight_test.cpp
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/classic/lent_deaths.hpp"

#include "shooters_edge/games/q2/server/q2_fight_internal.hpp"
#include "shooters_edge/games/q2/server/q2_round_host.hpp"

namespace shooters_edge::server {

using namespace detail::q2_fight;

void fight_dealt(Q2Server& s, int attacker, int target_entity, int points) {
  if (attacker < 0 || attacker >= sh::kMaxClients || points <= 0) return;
  if (target_entity == attacker + 1) return;  // his own blow on himself reports nothing
  // One report a frame per attacker: this frame's, summed into, or a new one.
  for (size_t i = s.out.events.size(); i-- > 0;) {
    NetEvent& e = s.out.events[i];
    if (e.time != s.level_time) break;
    if (e.text == "te_damage_dealt" && e.ent == attacker + 1) {
      e.values[0] = std::min(32767.0f, e.values[0] + float(points));
      return;
    }
  }
  NetEvent ev;
  ev.kind = EventKind::point_effect;
  ev.to = 1u << attacker;
  ev.ent = attacker + 1;
  ev.values[0] = std::min(32767.0f, float(points));
  ev.text = "te_damage_dealt";
  event(s, std::move(ev));
}

size_t fight_first_row(const Q2Server& s) { return 1 + sh::kMaxClients + s.entities.size(); }

void fight_precache(Q2Server& s) {
  const auto model = [&s](const char* name) {
    if (name[0] == '\0') return 0;
    const auto found = std::find(s.models.begin(), s.models.end(), name);
    if (found != s.models.end()) return static_cast<int>(found - s.models.begin());
    s.models.emplace_back(name);
    return static_cast<int>(s.models.size()) - 1;
  };
  for (int w = 0; w < kSqWeaponCount; w++)
    if (sq_weapon_plays(w, s.things, s.worn_arms))
      s.weapon_models[w] = model(kSqWeapons[w].view_model);
  // The weapons as others see them carried: names a client takes from the player's own model
  // folder ("#" and the file), in the order a client numbers them from 1 (the skin's high byte).
  for (const Carried& c : kCarried)
    if (gc::q2_pack_has(s.things, c.pack))
      s.carried_models[static_cast<int>(c.weapon)] = model(c.name);
  for (int k = 0; k < kSqShotKinds; k++)
    if (sq_shot_flies(k, s.things, s.worn_arms)) s.missile_models[k] = model(kSqShotModels[k]);
  gibs_precache(s);
  if (sq_weapon_plays(int(SqWeapon::plasma_beam), s.things, s.worn_arms))
    s.beam_lit_model = model(kSqBeamLit);
  const auto add_sound = [&s](const char* name) {
    if (std::find(s.sounds.begin(), s.sounds.end(), name) == s.sounds.end())
      s.sounds.emplace_back(name);
  };
  for (int w = 0; w < kSqWeaponCount; w++)
    if (sq_weapon_plays(w, s.things, s.worn_arms)) add_sound(kSqWeapons[w].sound);
  if (s.worn_arms == SqArsenal::quake)
    for (const char* name : kQuakeArmSounds) add_sound(name);
  if (s.worn_arms == SqArsenal::arena)
    for (const char* name : kArenaArmSounds) add_sound(name);
  lent_arms_precache(s);
  for (const char* name :
       {kClick, kBoom, kGrenadeBoom, kBounce, kHandBounce, kFuse, kGib, kSqHandSound[0].sample,
        kSqHandSound[1].sample, kSqHandSound[2].sample, kSqHandSound[3].sample})
    add_sound(name);
  if (gc::q2_pack_has(s.things, gc::Q2Pack::reckoning))  // its trap's, its dual fire's
    for (const char* name : {"weapons/trapsuck.wav", "weapons/trapdown.wav", "items/quadfire1.wav",
                             "items/quadfire2.wav"})
      add_sound(name);
  for (const char* name : kOwnSounds) add_sound(name);
  for (const char* name : kBodySounds) add_sound(name);
  for (int k = 0; k < kSqLoops; k++) {
    if (k >= kSqBaseLoops && k < kSqReckoningLoops &&
        !gc::q2_pack_has(s.things, gc::Q2Pack::reckoning))
      continue;
    if (k >= kSqReckoningLoops && !gc::q2_pack_has(s.things, gc::Q2Pack::ground_zero)) continue;
    add_sound(kLoops[k]);
    s.loop_sounds[k] =
        static_cast<int>(std::find(s.sounds.begin(), s.sounds.end(), kLoops[k]) - s.sounds.begin());
  }
}

void fight_spawn(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  stats_spawn(s, slot);
  p.hand = SqHand{};
  p.stepped = false;
  p.killer = -1;
  screens_spawned(s, slot);
  for (const SqPower& pw : sq_powers()) p.*pw.until = 0;
  p.silencer_shots = 0;
  p.power_on = false;
  p.power_flash = 0;
  p.air_until = s.level_time + 12;
  p.drown_at = 0;
  p.drown_damage = 2;
  p.old_fall = 0;
  p.frame_damage = 0;
  p.pain_sound_at = -100;
  p.old_water_level = 0;
  p.gibbed = false;
  p.hurt_by = -1;
  p.hunter_cam = -1;
  p.grapple = {};
  p.view = {};
  quake_arms_spawn(s, slot);
  arena_arms_spawn(s, slot);
  p.lent_cut_at = p.lent_roar_at = 0;
  if (sq_lent_arm(s.lent, int(SqWeapon::shotgun)) != nullptr)
    p.hand.weapon = int(SqWeapon::shotgun);
}

namespace detail::q2_fight {

// The water's sounds as the body goes in and out (the level it was at the last frame's end): in
// (lava's own), out, the head under, and the breath on surfacing by the air it had left: a gasp
// when it ran out, a breath when more than a second of it was spent.
void water_sounds(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  const int was = p.old_water_level, now_level = p.water_level;
  p.old_water_level = now_level;
  if (was == now_level) return;
  if (was == 0)
    body_sound(s, slot, kBodyChannel,
               (p.water_type & sh::kSqLava) != 0 ? "player/lava_in.wav" : "player/watr_in.wav");
  if (now_level == 0) body_sound(s, slot, kBodyChannel, "player/watr_out.wav");
  if (now_level == 3) body_sound(s, slot, kBodyChannel, "player/watr_un.wav");
  if (was == 3) {
    const double left = p.air_until - s.level_time;
    if (left < 0)
      body_sound(s, slot, kVoiceChannel, "player/gasp1.wav");
    else if (left < 11)
      body_sound(s, slot, kVoiceChannel, "player/gasp2.wav");
  }
}

// The body's frame: the air, the liquids and the fall (fight_body_frame); false when it died.
bool body_frame(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  const double now = s.level_time;
  const bool suit = p.suit_until > now;
  water_sounds(s, slot);
  // A power about to run out says so 30 frames before: the first held of these, alone.
  if (const SqPower* pw = sq_first_power(p, now))
    if (std::floor((p.*pw->until - now) * 10 + 0.5) == 30 && pw->warn != nullptr)
      body_sound(s, slot, kItemChannel, pw->warn);
  // Air: refilled by the rebreather or the suit (a breath every 2.5 s under water, counted to the
  // rebreather's end even under the suit alone); once it runs out under water, a blow each second
  // that grows by 2 to 15 (4 first), no armour against it, a gurp (the last: a drowning cry).
  if (std::max(p.breather_until, p.suit_until) > now) {
    p.air_until = std::max(p.air_until, now + 10);
    const auto left = static_cast<int64_t>(std::floor((p.breather_until - now) * 10 + 0.5));
    if (p.water_level == 3 && left % 25 == 0) {
      body_sound(s, slot, kAutoChannel,
                 p.breath_second ? "player/u_breath2.wav" : "player/u_breath1.wav");
      p.breath_second = !p.breath_second;
    }
  }
  if (p.water_level < 3) {
    p.air_until = std::max(p.air_until, now + 12);
    p.drown_damage = 2;
  } else if (now >= p.air_until && now >= p.drown_at) {
    p.drown_at = now + 1;
    p.drown_damage = std::min(p.drown_damage + 2, 15);
    const int blow = p.drown_damage;
    body_sound(
        s, slot, kVoiceChannel,
        float(blow) >= p.health ? "player/drown1.wav" : kOwnSounds[6 + variant(s, slot, 2, 2)]);
    p.pain_sound_at = now;
    hurt(s, slot, -1, {}, blow, 0, false, kSqByWater, true);
    if (!p.alive) return false;
  }
  // Lava and slime each frame he is in them, by how deep; lava burns aloud now and then.
  if (p.water_level > 0 && (p.water_type & sh::kSqLava) != 0) {
    if (p.invulnerable_until <= now && now > p.pain_sound_at) {
      body_sound(s, slot, kVoiceChannel,
                 variant(s, slot, 3, 2) == 0 ? "player/burn1.wav" : "player/burn2.wav");
      p.pain_sound_at = now + 1;
    }
    hurt(s, slot, -1, {}, (suit ? 1 : 3) * p.water_level, 0, false, kSqByLava);
    if (!p.alive) return false;
  }
  if (p.water_level > 0 && (p.water_type & sh::kSqSlime) != 0 && !suit) {
    hurt(s, slot, -1, {}, p.water_level, 0, false, kSqBySlime);
    if (!p.alive) return false;
  }
  // Falling: the fall speed lost since the last frame (the last frame's when still falling but
  // slower, else the change on landing), squared × 0.0001; less in water. A landing over 1 is a
  // step, over 15 a thud, over 30 a cry in the player's own voice (over 55 the far one) and a
  // blow of half the rest.
  const float vz = unpack(p.move.velocity).z;
  float delta = 0;
  if (p.old_fall < 0 && vz > p.old_fall && !p.on_ground)
    delta = p.old_fall;
  else if (p.on_ground)
    delta = vz - p.old_fall;
  p.old_fall = vz;
  if (grapple_breaks_fall(s, slot)) return true;
  delta = delta * delta * 0.0001f;
  if (p.water_level == 3) return true;
  if (p.water_level == 2) delta *= 0.25f;
  if (p.water_level == 1) delta *= 0.5f;
  if (delta < 1) return true;
  p.landed = true;
  gc::q2_view_fall(p.view, delta);  // a hard landing dips the view
  if (delta < 15) {
    body_sound(s, slot, kBodyChannel, kBodySounds[12 + variant(s, slot, 4, 4)]);
    return true;
  }
  if (delta <= 30) {
    body_sound(s, slot, kAutoChannel, "player/land1.wav");
    return true;
  }
  body_sound(s, slot, kAutoChannel, delta >= 55 ? "*fall1.wav" : "*fall2.wav");
  p.pain_sound_at = now;
  // No harm under dmflags 8, nor under Quake's physics (`sv_physics q1`): its
  // arena hurts nobody for a fall.
  bool no_falling = deathmatch(s) && (s.cvars.find("dmflags")->integer() & 8) != 0;
#if SE_REMIX_Q1_Q2
  no_falling = no_falling || s.worn_feel == &profiles::kQ1Feel;
#endif
  if (no_falling) return true;
  hurt(s, slot, -1, {0, 0, -1}, std::max(1, static_cast<int>((delta - 30) / 2)), 0, false,
       kSqByFall);
  return p.alive;
}

}  // namespace detail::q2_fight

void fight_stride(Q2Server& s, int slot) {
  const Q2Player& p = s.players[slot];
  if (!fightable(s, slot) || !p.alive || p.landed) return;
  // g_footsteps: 1 running faster than 225 on the ground; 2 any pace on the ground; 3+ always.
  const int32_t when = s.cvars.find("g_footsteps")->integer();
  if (when < 1 || (when < 3 && !p.on_ground)) return;
  const sh::Vec3f v = unpack(p.move.velocity);
  if (when == 1 && v.x * v.x + v.y * v.y <= 225.0f * 225.0f) return;
  body_sound(s, slot, kBodyChannel, kBodySounds[12 + variant(s, slot, 9, 4)]);
}

void fight_body_frame(Q2Server& s, int slot) {
  s.players[slot].landed = false;
  if (!fightable(s, slot)) return;
  Q2Player& p = s.players[slot];
  const bool alive = body_frame(s, slot);
  // The frame's blows cry out once in the player's own voice, by the health left (at most every
  // 0.75 s; not while invulnerable).
  const double now = s.level_time;
  const int damage = p.frame_damage;
  p.frame_damage = 0;
  if (!alive || damage <= 0 || p.invulnerable_until > now || now <= p.pain_sound_at + kPainEvery)
    return;
  p.pain_sound_at = now;
  const int band = p.health < 25 ? 0 : p.health < 50 ? 1 : p.health < 75 ? 2 : 3;
  body_sound(s, slot, kVoiceChannel, kOwnSounds[9 + band * 2 + variant(s, slot, 5, 2)]);
}

void fight_moved(Q2Server& s, int slot, bool was_on_ground, int up) {
  const Q2Player& p = s.players[slot];
  if (was_on_ground && !p.on_ground && up >= 10 && p.water_level == 0) {
    body_sound(s, slot, kVoiceChannel, "*jump1.wav");
    monster_noise(s, slot, unpack(p.move.origin), false);  // a jump is heard
  }
}

namespace detail::q2_fight {

// Whether two words match ignoring case.
bool same_word(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++)
    if (std::tolower(static_cast<unsigned char>(a[i])) !=
        std::tolower(static_cast<unsigned char>(b[i])))
      return false;
  return true;
}

}  // namespace detail::q2_fight

bool fight_limits(Q2Server& s) {
  if (!s.pending_map.empty() || s.intermission_at > 0) return false;
  const int frags = static_cast<int>(s.cvars.find("fraglimit")->number);
  const double minutes = s.cvars.find("timelimit")->number;
  std::string why;
  if (minutes > 0 && s.level_time >= minutes * 60) why = "Timelimit hit.";
  for (int i = 0; i < sh::kMaxClients && why.empty() && frags > 0; i++)
    if (s.clients[i].active && s.players[i].frags >= float(frags)) why = "Fraglimit hit.";
  if (why.empty() && ctf_limit(s)) why = "Capturelimit hit.";
  if (why.empty()) return false;
  print_all(s, why + "\n", 2);  // at the high level
  q2_logged(s, gc::log_over(why));
  // The next map: the word after this one in `sv_maplist` (split at spaces, commas and line ends,
  // found ignoring case, wrapping); a list without this map is passed over; then the world's
  // `nextmap`, then the map's first exit, then this map again.
  std::vector<std::string> list;
  std::string word;
  for (const char c : s.cvars.find("sv_maplist")->value + " ") {
    if (c == ' ' || c == ',' || c == '\r' || c == '\n') {
      if (!word.empty() && word != "0") list.push_back(word);  // "0" names none
      word.clear();
    } else {
      word += c;
    }
  }
  std::string next;
  for (size_t i = 0; i < list.size() && next.empty(); i++)
    if (same_word(list[i], s.map_name)) next = list[(i + 1) % list.size()];
  if (next.empty() && s.map && !s.map->entities.empty())
    next = s.map->entities[0].get_any_case("nextmap");
  for (size_t i = 0; i < s.entities.size() && next.empty(); i++)
    if (s.entities[i].classname == "target_changelevel") next = s.entities[i].map;
  if (next.empty()) next = s.map_name;
  s.next_map = dmflag(s, 32) ? s.map_name : next;  // the same level again
  return true;
}

void fight_clear(Q2Server& s) {
  for (Q2Missile& m : s.missiles) m = Q2Missile{};
  for (Q2Drop& d : s.drops) d = Q2Drop{};
  for (Q2Body& b : s.bodies) b = Q2Body{};
  s.next_body = 0;
  gibs_clear(s);
  s.obituaries.clear();
}

void fight_step(Q2Server& s, int slot, bool attack) {
  Q2Player& p = s.players[slot];
  if (!fightable(s, slot)) return;
  if (s.worn_arms == SqArsenal::quake) quake_arms_frame(s, slot, attack);
  // g_swap_speed: frames a lower or raise advances a frame; 1 or less, or 65535 or more, is 1.
  const int swap = s.cvars.find("g_swap_speed")->integer();
  if (const ge::console::Cvar* fast = s.cvars.find("g_fast_weap_switch"); fast != nullptr)
    sq_hand_hasten(p.hand, fast->integer());
  // Dual fire (q2_powers.hpp) and the Time Accel (q2_techs.hpp) step the hand twice a frame, every
  // weapon but the thrown ones and the grapple's throw.
  if (grapple_hand(s, slot, attack)) return;
  const bool twice = p.dual_fire_until > s.level_time || tech_of(s, slot) == Q2Tech::accel;
  const bool hook = p.hand.weapon == int(SqWeapon::grapple) && p.hand.state == SqHandState::firing;
  const int steps = twice && !sq_thrown(p.hand.weapon) && !hook ? 2 : 1;
  for (int i = 0; i < steps; i++) {
    const SqStep step = fight_hand_step(s, slot, attack, fight_anyflag(s, 8192) || fight_midair(s),
                                        swap > 1 && swap < 65535 ? swap : 1);
    if (step.click) sound(s, slot + 1, unpack(p.move.origin), kClick);
    if (step.shots > 0 && sq_thrown(p.hand.weapon))
      throw_grenade(s, slot, step.throw_speed, step.fuse_left);
    else if (step.shots > 0)
      fire(s, slot, step.shots);
    if (step.shots > 0) tech_fired(s, slot);
  }
}

void fight_choose(Q2Server& s, int slot, int w) {
  Q2Player& p = s.players[slot];
  if (fightable(s, slot)) sq_choose(p.hand, p.body, w);
}

float fight_floor_gap(const Q2Server& s, int slot) { return midair_height(s, slot); }

void fight_kill(Q2Server& s, int slot, int killer, int weapon) {
  Q2Player& p = s.players[slot];
  if (!p.alive) return;
  p.alive = false;
  p.health = std::min(p.health, 0.0f);
  p.died_at = s.level_time;
  p.respawn_time = s.level_time + 1;  // the respawn mark: a switch to watching waits 6 s
  p.killer = killer;
  p.move.type = gc::Q2Type::dead;
  screens_died(s, slot);
  const std::string& victim = name_of(s, slot);
  std::string line;
  if (killer >= 0 && killer != slot && fight_midair(s) && s.midair_frags > 0 &&
      !fight_teammates(s, killer, slot)) {
    // Midair: a counted hit scores by its rise and is told so (genres/shooter/midair.hpp).
    Q2Player& k = s.players[killer];
    k.frags += float(s.midair_frags);
    sh::midair_note(k.midair, s.midair_rise);
    line =
        sh::midair_line(sh::midair_band(s.midair_rise), s.midair_rise, name_of(s, killer), victim);
    line.pop_back();
  } else {
    // Single player says only that he died; co-op and deathmatch say how. Deathmatch scores it: a
    // kill by another 1 to him (1 off for a teammate), any other death 1 off the dead.
    const bool other = killer >= 0 && killer != slot;
    std::string gender;
    for (const auto& [k, v] : s.clients[slot].userinfo)
      if (k == "gender") gender = v;
    bool by_killer = false;
    if (!deathmatch(s) && !s.cvars.find("coop")->on())
      line = victim + " died.";
    else if (const SqLentArm* lent = killer >= 0 ? sq_lent_arm(s.lent, weapon) : nullptr)
      line = gc::lent_death_line(*lent->row, victim, name_of(s, killer), !other), by_killer = other;
    else
      line = sq_obituary(victim, other ? name_of(s, killer) : std::string(), killer == slot, weapon,
                         s.blow_how, gender, &by_killer);
    stats_death(s, slot, other ? killer : -1, weapon, other && fight_teammates(s, killer, slot));
    if (deathmatch(s) && !fight_midair(s)) {
      if (gz_tag_kill(s, slot, killer, by_killer)) {
        // Ground Zero's tag scored it (and passed or threw the token)
      } else if (by_killer) {
        s.players[killer].frags += fight_teammates(s, killer, slot) ? -1.0f : 1.0f;
      } else {
        p.frags -= 1;
      }
    } else if (deathmatch(s) && !other) {
      p.frags -= 1;
    }
  }
  s.obituaries.push_back(line);
  if (s.match_log.on) {
    const bool armed = weapon >= 0 && weapon < kSqWeaponCount;
    const char* const item = armed ? kSqWeapons[weapon].item : nullptr;
    q2_logged(s, gc::log_kill({.killer = killer >= 0 ? killer : gc::kLogWorld,
                               .victim = slot,
                               .means = weapon,
                               .killer_name = killer >= 0 ? name_of(s, killer) : "",
                               .victim_name = victim,
                               .means_name = item != nullptr ? item
                                             : armed         ? "weapon_blaster"
                                                             : "world"}));
  }
  print_all(s, line + "\n");
  ctf_killed(s, slot, killer);
  ctf_let_go(s, slot);
  q2_mods_death(s, slot, killer);
  const sh::Vec3f at = unpack(p.move.origin);
  if (p.health < kGibHealth) {  // thrown apart: the body is gone, his head left
    p.gibbed = true;
    p.skull = ge::core::chance(s.rng, 0.5);
    gib(s, slot + 1, at,
        {at + p.mins, at + p.maxs, unpack(p.move.velocity), p.killing_blow, SqGibSet::player});
    // He is his head now: raised 32 units and thrown, moved by the gib's box from here on.
    pack(p.move.origin, at + sh::Vec3f{0, 0, 32});
    pack(p.move.velocity, gibs_head_throw(s, unpack(p.move.velocity), p.killing_blow));
  } else {  // a death cry in the player's own voice
    body_sound(s, slot, kVoiceChannel, kOwnSounds[variant(s, slot, 1, 4)]);
  }
  fight_death_drops(s, slot);
  if (s.opt.pack == gc::Q2Pack::ground_zero) gz_sphere_died(s, slot, killer);
  for (const SqPower& pw : sq_powers()) p.*pw.until = 0;
  p.silencer_shots = 0;
}

bool fight_dmflag(const Q2Server& s, int bit) { return dmflag(s, bit); }
bool fight_anyflag(const Q2Server& s, int bit) {
  return (s.cvars.find("dmflags")->integer() & bit) != 0;
}

void fight_hurt(Q2Server& s, int target, int attacker, sh::Vec3f dir, int damage, int knockback,
                int weapon, int flags) {
  hurt(s, target, attacker, dir, damage, knockback, (flags & 4) != 0, weapon, (flags & 1) != 0,
       (flags & 2) != 0);
}

void fight_blast(Q2Server& s, sh::Vec3f at, int attacker, int damage, float radius, int weapon,
                 int ignore, bool energy, int ignore_entity, uint32_t skip) {
  blast(s, at, attacker, damage, radius, ignore, weapon, energy, ignore_entity, -1, skip);
}

void fight_print(Q2Server& s, int slot, const std::string& text, int level) {
  if (slot < 0)
    print_all(s, text, level);
  else
    print_to(s, slot, text);
}

void fight_monster_bullet(Q2Server& s, int from, sh::Vec3f start, sh::Vec3f end, int damage,
                          int kick, int cause) {
  sh::Vec3f dir = end - start;
  sh::normalize(dir);
  MonsterRound round(s, from, damage, kick, cause);
  gc::q2_round_to(round, start, end, dir, gc::kQ2BulletSpreadH, gc::kQ2BulletSpreadV);
}

void fight_monster_launch(Q2Server& s, int from, SqShot kind, sh::Vec3f start, sh::Vec3f dir,
                          int damage, float speed, int cause) {
  Q2Missile* m = new_missile(s);
  if (m == nullptr) return;
  *m = Q2Missile{};
  m->live = true;
  m->kind = kind;
  m->owner = -1;
  m->from = from;
  m->weapon = cause;
  m->origin = start;
  m->damage = damage;
  m->velocity = dir * speed;
  m->dies_at = s.level_time + (kind == SqShot::grenade       ? 2.5
                               : kind == SqShot::heat_rocket ? 1e6  // no end but a wall
                                                             : 8000.0 / double(speed));
  if (kind == SqShot::grenade) {  // a radius of its damage and 40
    MonsterRound throws(s, from, damage, 0, cause);
    m->velocity = gc::q2_grenade_throw(throws, Axes{.forward = dir, .right = {}, .up = {}}, speed);
    m->radius_damage = damage;
    m->radius = float(damage + 40);
  } else if (kind == SqShot::rocket) {  // a splash of its damage within its damage and 20
    m->radius_damage = damage;
    m->radius = float(damage + 20);
  } else if (kind == SqShot::heat_rocket) {  // its damage within 50, re-aimed from 0.1 s on
    m->radius_damage = damage;
    m->radius = 50;
    m->think_at = s.level_time + 0.1;
  } else if (kind == SqShot::plasma) {  // the beta gladiator's: 60 within 60
    m->radius_damage = 60;
    m->radius = 60;
  } else if (kind == SqShot::ripper) {  // the ripper guard's disc: 3 s
    m->dies_at = s.level_time + 3;
  } else if (kind == SqShot::blue_bolt || kind == SqShot::spit) {  // 2 s
    m->dies_at = s.level_time + 2;
  }
}

void fight_monster_bfg(Q2Server& s, int from, sh::Vec3f start, sh::Vec3f dir, float speed,
                       int burst, float reach, int cause) {
  fight_monster_launch(s, from, SqShot::bfg, start, dir, 200, speed, cause);
  for (Q2Missile& m : s.missiles) {  // the one just launched: the player's ball's blast
    if (!m.live || m.from != from || m.kind != SqShot::bfg || m.burst != 0) continue;
    m.radius_damage = 200;
    m.radius = 100;
    m.burst = burst;
    m.reach = reach;
  }
}

void fight_monster_rail(Q2Server& s, int from, sh::Vec3f start, sh::Vec3f end, int damage, int kick,
                        int cause) {
  sh::Vec3f dir = end - start;
  sh::normalize(dir);
  const sh::Vec3f far = start + dir * kRange;
  uint32_t skip = 0;
  for (int n = 0; n <= sh::kMaxClients; n++) {
    const Line l = shoot_line(s, start, far, skip, from);
    if (l.player < 0) {
      if (l.mover >= 0 && monster_index(s, l.mover) >= 0)
        monster_damage(s, l.mover, -2 - from, damage, dir, false, &l.end);
      else
        map_damage(s, l.mover, -1, damage);
      line_effect(s, "te_railtrail", start, l.end, map_row(from));
      return;
    }
    hurt(s, l.player, -1, dir, damage, kick, false, cause);
    skip |= 1u << l.player;
  }
}

void fight_kick(Q2Server& s, int slot, sh::Vec3f push) {
  Q2Player& p = s.players[slot];
  pack(p.move.velocity, unpack(p.move.velocity) + push);
}

void fight_effect(Q2Server& s, const char* name, sh::Vec3f at, sh::Vec3f way) {
  effect(s, name, at, way);
}

void fight_monster_line(Q2Server& s, const char* name, int from, sh::Vec3f a, sh::Vec3f b,
                        int flash) {
  line_effect(s, name, a, b, map_row(from));
  s.out.events.back().values[3] = static_cast<float>(flash);
}

LaserEnd fight_laser(Q2Server& s, sh::Vec3f start, sh::Vec3f end, int damage, int attacker,
                     int skip_entity) {
  sh::Vec3f dir = end - start;
  sh::normalize(dir);
  uint32_t skip = 0;
  for (int n = 0; n < 64; n++) {  // start walks on past each body burnt
    const Line l = shoot_line(s, start, end, skip, skip_entity);
    const bool monster =
        l.player < 0 && l.fraction < 1 && l.mover >= 0 && monster_index(s, l.mover) >= 0;
    if (l.player >= 0 || monster) {  // burnt, and the line goes on through
      // The hornet is proof against lasers: the beam passes it unharmed.
      if (monster && !monster_laser_proof(s, l.mover))
        monster_damage(s, l.mover, attacker, damage, dir, false, &l.end);
      if (l.player >= 0) hurt(s, l.player, attacker, dir, damage, 1, true, kSqByLaser);
      skip |= l.player >= 0 ? 1u << l.player : 0u;
      skip_entity = monster ? l.mover : skip_entity;
      start = l.end;
      continue;
    }
    const bool hurt = l.fraction < 1 && !l.sky && map_damage(s, l.mover, attacker, damage);
    // Ground Zero's beam passes on through a thing it could hurt (a crate, a shot door).
    if (hurt && l.mover >= 0 && s.opt.pack == gc::Q2Pack::ground_zero) {
      // On from where the line leaves its box (a brush mover is never skipped by the trace).
      const Q2Entity& m = s.entities[size_t(l.mover)];
      const sh::Vec3f lo = m.origin + m.mins, hi = m.origin + m.maxs;
      float out = 1e9f;
      for (int k = 0; k < 3; k++) {
        const float d = k == 0 ? dir.x : k == 1 ? dir.y : dir.z;
        const float at = k == 0 ? l.end.x : k == 1 ? l.end.y : l.end.z;
        const float edge = d > 0 ? (k == 0   ? hi.x
                                    : k == 1 ? hi.y
                                             : hi.z)
                                 : (k == 0   ? lo.x
                                    : k == 1 ? lo.y
                                             : lo.z);
        if (d != 0) out = std::min(out, (edge - at) / d);
      }
      start = l.end + dir * (out + 0.125f);
      if (sh::dot(end - start, dir) <= 0) return {end, {}};
      continue;
    }
    return {l.end, l.fraction < 1 ? l.normal : sh::Vec3f{}};
  }
  return {start, {}};
}

void fight_gib(Q2Server& s, int ent, sh::Vec3f at, const SqGibThrow& t) { gib(s, ent, at, t); }

// A player's noise the monsters hear (his shot, its impact), outside deathmatch.
void monster_noise(Q2Server& s, int slot) {
  if (slot >= 0 && slot < sh::kMaxClients && s.players[slot].disguised)
    s.players[slot].violator_until = s.level_time + 0.5;  // Ground Zero's disguise: his shot shows
  monster_noise(s, slot, unpack(s.players[slot].move.origin), false);
}

void monster_noise(Q2Server& s, int slot, sh::Vec3f at, bool impact) {
  if (slot < 0 || slot >= sh::kMaxClients || deathmatch(s) || s.players[slot].notarget) return;
  if (s.players[slot].disguised) return;  // Ground Zero's disguise: his noises go unheeded
  Q2Player& p = s.players[slot];
  (impact ? p.impact_frame : p.noise_frame) = s.frame_number;
  (impact ? p.impact_at : p.noise_at) = at;
}

FightLagScope::FightLagScope(Q2Server& sv, int slot) : s(sv) { s.lag_shooter = slot; }
FightLagScope::~FightLagScope() { s.lag_shooter = -1; }
FightHitScope::FightHitScope(Q2Server& sv, const sh::HitRules& hits) : s(sv), was(sv.line_hits) {
  s.line_hits = &hits == &sh::kQ2Hits ? nullptr : &hits;
}
FightHitScope::~FightHitScope() { s.line_hits = was; }
Line fight_line(Q2Server& s, sh::Vec3f from, sh::Vec3f to, uint32_t skip, int skip_entity) {
  return shoot_line(s, from, to, skip, skip_entity);
}
void fight_sound(Q2Server& s, int ent, sh::Vec3f at, const char* sample, float volume) {
  sound(s, ent, at, sample, volume);
}
void fight_item_sound(Q2Server& s, int slot, const char* sample) {
  body_sound(s, slot, kItemChannel, sample);
}
void fight_taken_sound(Q2Server& s, int slot, int item) {
  const SqItem& it = kSqItems[item];
  const std::string_view name = it.classname;
  const char* sample = it.sound;
  if (s.players[slot].body.worn == SqArsenal::arena) {  // the sounds of what it looks like
    if (it.kind == SqKind::armour)
      sample = name == "item_armor_shard" ? "misc/ar1_pkup.wav" : "misc/ar2_pkup.wav";
    else if (name == "item_quad")
      sample = "items/quaddamage.wav";
    else if (name == "item_invulnerability" || name == "item_enviro")
      sample = "items/protect.wav";
  } else if (s.players[slot].body.worn == SqArsenal::quake) {  // its powers', each its own
    if (name == "item_quad")
      sample = "items/damage.wav";
    else if (name == "item_invulnerability")
      sample = "items/protect.wav";
    else if (name == "item_enviro")
      sample = "items/suit.wav";
  }
  if (sample != nullptr) fight_item_sound(s, slot, sample);
}
void fight_flash(Q2Server& s, int slot, int value) {
  muzzle_flash(s, slot, unpack(s.players[slot].move.origin), value);
}
void fight_line_effect(Q2Server& s, const char* name, sh::Vec3f from, sh::Vec3f to, int ent) {
  line_effect(s, name, from, to, ent);
}
Q2Missile* fight_new_missile(Q2Server& s) { return new_missile(s); }
int fight_missile_entity(const Q2Server& s, const Q2Missile& m) { return int(missile_row(s, m)); }
sh::Vec3f fight_aim(Q2Server& s, int slot, sh::Vec3f from, sh::Vec3f forward) {
  return muzzle_aim(s, slot, from, forward);
}
float fight_crandom(Q2Server& s) { return crandom(s); }
FightBlowFrom::FightBlowFrom(Q2Server& server, int from) : s(server), was(server.blow_from) {
  s.blow_from = from;
}
FightBlowFrom::~FightBlowFrom() { s.blow_from = was; }

}  // namespace shooters_edge::server
