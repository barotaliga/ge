// The arena's players: coming in, spawning, the frame around each command (dying, drowning,
// burning, respawning, firing), pain and death, the body's cycles, the jump and the swim heard,
// the kill command and leaving.
//
// ge:summary The arena's player rules in C++: spawning, the frame round a command, pain, death
// ge:keywords arena native-arena putclientinserver playerprethink playerpostthink player_die
// ge:keywords player_pain clientkill clientdisconnect player_body drowning
// ge:skill quakec shooter
// ge:test tests/shooters_edge_arena_rules_test.cpp
#include <cstdint>

#include "shooter/body_boxes.hpp"
#include "shooter/liquid_harm.hpp"
#include "shooters_edge/games/q1/server/rules_variant.hpp"

namespace shooters_edge::server::rules::SE_RULES_NS {

namespace {

// A dead player comes back when he presses attack, jump or use after a second, or after five.
void player_dead_frame(A& q) {
  if (quake_rules(q)) {
    quake_dead_frame(q);
    return;
  }
  const int32_t me = q.self();
  quake_acting(q);  // the death run's next frame
  const float ready = q.f(me, f_respawn_ready);
  if (q.time() < ready) return;
  // Midair: back by himself 2 s after the death (`ready` is a second after it).
  if (midair_on(q) & (q.time() >= ready + 1)) {
    player_respawn(q);
    return;
  }
  if ((q.f(me, q.L.f.button0) != 0) | (q.f(me, q.L.f.button1) != 0) |
      (q.f(me, q.L.f.button2) != 0) | (q.time() > ready + 4)) {
    player_respawn(q);
  }
}

#if defined(SE_RULES_CAMPAIGN)
constexpr bool kCampaignWater = true;
#else
constexpr bool kCampaignWater = false;
#endif

// Drowning, and lava and slime. The campaign's player also hears the liquid (going in by its
// kind, coming out, the gasp when the eyes come up after more than 3 s under, or after drowning),
// is slowed by it, 0.8 of the speed a second for each level, has the damage clock start again on
// going in (so a second tick follows the first at once), and drowns harder each second, 4, 6 and
// so on to 14, then 10 again. The arena's player keeps the plain rules.
void player_water(A& q) {
  const int32_t me = q.self();
  // Quake's deathmatch hears the liquids and drowns harder as the campaign does; the slowing is
  // the move's own there (its water friction).
  const bool heard = kCampaignWater || quake_rules(q);
  if (quake_rules(q) & (q.f(me, q.L.f.movetype) == kMovetypeNoclip)) return;
  if (q.f(me, q.L.f.waterlevel) == 3) {
    if ((q.f(me, f_air_finished) < q.time()) & (q.f(me, f_pain_finished) < q.time())) {
      q.set_i(me, f_deathtype, q.s(s_drowned));
      float amount = 4;
      if (heard) {
        amount = q.f(me, f_dmg) + 2;
        if (amount > 15) amount = 10;
        q.set_f(me, f_dmg, amount);
      }
      damage(q, me, q.world(), q.world(), amount);
      q.set_f(q.self(), f_pain_finished, q.time() + 1);
    }
  } else {
    if (heard) {
      if (q.f(me, f_air_finished) < q.time()) {
        q.sound(me, kChanVoice, q.s(s_gasp2_wav), 1, kAttnNorm);
      } else if (q.f(me, f_air_finished) < q.time() + 9) {
        q.sound(me, kChanVoice, q.s(s_gasp1_wav), 1, kAttnNorm);
      }
      q.set_f(me, f_dmg, 2);
    }
    q.set_f(me, f_air_finished, q.time() + 12);
  }
  const int32_t s = q.self();
  const float level = q.f(s, q.L.f.waterlevel);
  const float type = q.f(s, q.L.f.watertype);
  const bool due = q.f(s, f_hazard_finished) < q.time();
  const bool suit = q.f(s, f_suit_finished) > q.time();  // lava once a second, slime not at all
  // The liquid's ticks by the level (shooter/liquid_harm.hpp), on the hazard's clock.
  const ge::water::Harm harm = ge::shooter::classic_harm(static_cast<int>(type), suit);
  if ((level >= 1) & (level <= 3) & due & (harm.kind != ge::water::HarmKind::none)) {
    q.set_f(s, f_hazard_finished, q.time() + static_cast<float>(harm.interval));
    q.set_i(s, f_deathtype, q.s(type == kContentLava ? s_burned : s_dissolved));
    damage(q, s, q.world(), q.world(), static_cast<float>(harm.tick[static_cast<int>(level) - 1]));
  }
  if (!heard) return;
  const int32_t w = q.self();
  const float flags = q.f(w, q.L.f.flags);
  const bool in = band(flags, kFlInWater) != 0;
  if (q.f(w, q.L.f.waterlevel) == 0) {
    if (in) {
      q.sound(w, kChanBody, q.s(s_outwater_wav), 1, kAttnNorm);
      q.set_f(w, q.L.f.flags, flags - kFlInWater);
    }
    return;
  }
  if (!in) {
    const float kind = q.f(w, q.L.f.watertype);
    const St sample = kind == kContentLava    ? s_inlava_wav
                      : kind == kContentSlime ? s_slimbrn2_wav
                                              : s_inh2o_wav;
    q.sound(w, kChanBody, q.s(sample), 1, kAttnNorm);
    q.set_f(w, q.L.f.flags, flags + kFlInWater);
    q.set_f(w, f_hazard_finished, 0);  // the clock starts again: a second tick at once
  }
  if (!kCampaignWater) return;
  const float keep = 1 - 0.8f * q.f(w, q.L.f.waterlevel) * q.gf(q.L.g.frametime);
  const Vec3 v = q.v(w, q.L.f.velocity);
  q.set_v(w, q.L.f.velocity, {v.x * keep, v.y * keep, v.z * keep});
}

// The player model's cycles, a frame every 0.1 s: running (0-5 with the blade, 6-11 with any
// other weapon) while he moves across the plan, standing (17-28 with the blade, 12-16 otherwise)
// when he does not; a change of cycle starts the new one at its first frame. Pain and firing
// play their own frames first (`quake_act`), under every rule set.
void player_body(A& q) {
  const int32_t me = q.self();
  if (quake_acting(q)) return;  // pain, firing: their own frames
  if (q.time() < q.f(me, f_body_next)) return;
  q.set_f(me, f_body_next, q.time() + 0.1f);
  const Vec3 vel = q.v(me, q.L.f.velocity);
  float first;
  float count;
  if ((vel.x != 0) | (vel.y != 0)) {
    count = 6;
    first = q.f(me, q.L.f.weapon) == kWBlade ? 0.0f : 6.0f;
  } else if (q.f(me, q.L.f.weapon) == kWBlade) {
    first = 17;
    count = 12;
  } else {
    first = 12;
    count = 5;
  }
  if ((first != q.f(me, f_body_first)) | (q.f(me, f_body_step) >= count)) {
    q.set_f(me, f_body_first, first);
    q.set_f(me, f_body_step, 0);
  }
  q.set_f(me, q.L.f.frame, first + q.f(me, f_body_step));
  q.set_f(me, f_body_step, q.f(me, f_body_step) + 1);
}

}  // namespace

// void() ClientConnect.
void ClientConnect(A& q) {
  say_all(q, kPrintHigh, {q.i(q.self(), q.L.f.netname), q.s(s_entered_the_game)});
}

// void() PutClientInServer: a fresh player on the next clear spawn point.
void PutClientInServer(A& q) {
  const int32_t me = q.self();
  q.set_i(me, q.L.f.classname, q.s(s_player));
  q.set_f(me, q.L.f.health, 100);
  q.set_f(me, q.L.f.max_health, 100);
  q.set_f(me, q.L.f.takedamage, kDamageAim);
  q.set_f(me, q.L.f.solid, kSolidSlidebox);
  q.set_f(me, q.L.f.movetype, kMovetypeWalk);
  q.set_f(me, q.L.f.flags, kFlClient);
  q.set_f(me, q.L.f.deadflag, kDeadNo);
  q2_hand_drop(q);  // the weapon he starts with is up at once
  q.set_f(me, q.L.f.effects, 0);
  q.set_f(me, f_super_damage_finished, 0);
  q.set_f(me, f_invincible_finished, 0);
  q.set_f(me, f_invisible_finished, 0);
  q.set_f(me, f_suit_finished, 0);
  q.set_f(me, f_power_said, 0);
  q.set_f(me, f_attack_finished, q.time());
  q.set_f(me, f_pain_finished, 0);
  q.set_f(me, f_air_finished, q.time() + 12);
  q.set_f(me, q.L.f.dmg_take, 0);
  q.set_f(me, q.L.f.dmg_save, 0);
  q.set_i(me, f_deathtype, 0);
  q.set_f(me, f_maxspeed, 320);
  q.set_f(me, f_gravity, 1);
  q.set_f(me, f_spawn_time, q.time());
  q.set_f(me, f_act_last, 0);
  q.set_f(me, f_act_fire, 0);
  q.set_f(me, f_freed, 0);
  q.set_f(me, f_fall_speed, 0);
  give_inventory(q);
  const int32_t spot = quake_rules(q) ? quake_spawn_spot(q) : spawn_point(q);
  const int32_t s = q.self();
  q.set_v(s, q.L.f.origin, q.v(spot, q.L.f.origin) + Vec3{0, 0, 1});
  q.set_v(s, q.L.f.angles, q.v(spot, q.L.f.angles));
  q.set_f(s, q.L.f.fixangle, 1);
  q.set_v(s, q.L.f.velocity, {0, 0, 0});
  q.set_v(s, q.L.f.view_ofs, {0, 0, 22});
  q.setmodel(s, q.s(s_player_mdl));
  // The standing box: Quake's, or another game's width (the server's `sv_body`); Quake's move
  // never crouches, and the dead lie as no solid at all.
  const ge::shooter::BodyBoxes* body =
      ge::shooter::body_boxes(q.text(q.cvar_string(q.s(s_sv_body))));
  const float half = body != nullptr ? body->half : 16;
  q.setsize(q.self(), {-half, -half, -24}, {half, half, 32});
  q.setorigin(q.self(), q.v(q.self(), q.L.f.origin));
  if (quake_rules(q)) {
    // Quake's: a flash 20 ahead of the spot with its sound after it, and the spot taken.
    q.makevectors(q.v(q.self(), q.L.f.angles));
    quake_flash(q, q.v(q.self(), q.L.f.origin) + q.v_forward() * 20);
    telefrag(q, q.self());
  } else if (on(q.deathmatch())) {
    // A deathmatch spawn is heard, and it takes the spot, for when every spawn point is taken.
    q.sound(q.self(), kChanVoice, q.s(s_r_tele1_wav), 1, kAttnNorm);
    telefrag(q, q.self());
  }
  if (on(q.g(g_match_over))) {
    q.set_f(q.self(), q.L.f.takedamage, kDamageNo);
    q.set_f(q.self(), q.L.f.movetype, kMovetypeNone);
  }
}

void player_pain(A& q) {
  if (quake_rules(q)) {
    quake_pain(q);
    return;
  }
  const int32_t me = q.self();
  // The campaign's player burns aloud in lava and slime at every hurt, the pain's clock aside.
  if (kCampaignWater &&
      ((q.f(me, q.L.f.watertype) == kContentLava) | (q.f(me, q.L.f.watertype) == kContentSlime))) {
    q.sound(me, kChanVoice, q.s(q.random() < 0.5f ? s_lburn1_wav : s_lburn2_wav), 1, kAttnNorm);
    return;
  }
  if (q.time() < q.f(me, f_pain_finished)) return;
  q.set_f(me, f_pain_finished, q.time() + 0.5f);
  if (q.f(me, f_act_fire) == 0) body_pain_frames(q);  // never over a shot's frames
  if (q.is(q.i(me, f_deathtype), "drowned")) {
    q.sound(me, kChanVoice, q.s(s_drown1_wav), 1, kAttnNorm);
  } else {
    q.sound(me, kChanVoice, q.s(s_pain1_wav), 1, kAttnNorm);
  }
}

void player_die(A& q) {
  const int32_t me = q.self();
  q.set_f(me, q.L.f.deadflag, kDeadDead);
  q.set_f(me, q.L.f.takedamage, kDamageNo);
  q.set_f(me, q.L.f.solid, kSolidNot);
  q.set_f(me, q.L.f.movetype, kMovetypeToss);
  const float flags = q.f(me, q.L.f.flags);
  q.set_f(me, q.L.f.flags, flags - band(flags, kFlOnground));
  q.set_v(me, q.L.f.view_ofs, {0, 0, -8});
  if (!quake_rules(q)) {  // Quake's own toss: quake_die
    Vec3 vel = q.v(me, q.L.f.velocity);
    vel.z = vel.z + 160;
    q.set_v(me, q.L.f.velocity, vel);
  }
  q.set_i(me, q.L.f.weaponmodel, 0);
  q.set_f(me, q.L.f.effects, 0);
  flag_dies(q, me);
  if (!midair_on(q)) drop_on_death(q);  // no pack lies on the map in midair; powers kept till now
  if (on(q.f(me, f_invisible_finished))) q.setmodel(me, q.s(s_player_mdl));
  q.set_f(me, f_super_damage_finished, 0);
  q.set_f(me, f_invincible_finished, 0);
  q.set_f(me, f_invisible_finished, 0);
  q.set_f(me, f_suit_finished, 0);
  const float items = q.f(me, q.L.f.items);
  q.set_f(me, q.L.f.items,
          items - band(items, kItQuad | kItInvulnerability | kItInvisibility | kItSuit));
  const int32_t s = q.self();
  q.set_f(s, f_respawn_ready, q.time() + 1);
  if (quake_rules(q)) {
    q.set_v(s, q.L.f.angles, {0, q.v(s, q.L.f.angles).y, 0});
    quake_die(q);
    return;
  }
  if (q.f(s, q.L.f.health) < -40) {  // gibbed, as Quake's rules gib him: pieces and his head
    q.sound(s, kChanVoice, q.s(s_udeath_wav), 1, kAttnNone);
    gib_player(q);
    return;
  }
  q.sound(s, kChanVoice, q.s(s_death1_wav), 1, kAttnNorm);
  q.set_f(s, f_act_fire, 0);
  body_death_frames(q, false);  // the body falls as Quake's figure does, whoever's rules
}

// A jump leaving the ground: its sound on the body.
void jump_sound(A& q) { q.sound(q.self(), kChanBody, q.s(s_plyrjmp8_wav), 1, kAttnNorm); }

// Swimming up: a splash, one of two, at most once a second.
void swim_sound(A& q) {
  const int32_t me = q.self();
  if (q.time() < q.f(me, f_splash_next)) return;
  q.set_f(me, f_splash_next, q.time() + 1);
  if (q.random() < 0.5f) {
    q.sound(me, kChanBody, q.s(s_water1_wav), 1, kAttnNorm);
  } else {
    q.sound(me, kChanBody, q.s(s_water2_wav), 1, kAttnNorm);
  }
}

// void() PlayerPreThink.
void PlayerPreThink(A& q) {
  const int32_t me = q.self();
  const float effects = q.f(me, q.L.f.effects);
  q.set_f(me, q.L.f.effects, effects - band(effects, kEfMuzzleflash));
  if (on(q.g(g_match_over))) return;
  if (q.f(me, q.L.f.deadflag) != kDeadNo) {
    player_dead_frame(q);
    return;
  }
  player_water(q);
  flag_before(q);
  player_body(q);
  player_jump(q);
}

// A fall's harm, only under `sv_falldamage 1` (classic remix with Quake II's physics): the speed
// down lost on landing, squared x 0.0001 (a half in water to the waist, a quarter to the chest,
// none under it), hurts (that - 30) / 2 past 30, at least 1, with the hard landing's sound.
void player_fall(A& q) {
  const int32_t me = q.self();
  const float vz = q.v(me, q.L.f.velocity).z;
  if (band(q.f(me, q.L.f.flags), kFlOnground) == 0) {
    q.set_f(me, f_fall_speed, vz);
    return;
  }
  const float fall = q.f(me, f_fall_speed);
  q.set_f(me, f_fall_speed, 0);
  if ((fall >= 0) | (q.cvar(q.s(s_sv_falldamage)) == 0)) return;
  float delta = (vz - fall) * (vz - fall) * 0.0001f;
  const float level = q.f(me, q.L.f.waterlevel);
  if (level == 3) return;
  if (level == 2) delta = delta * 0.25f;
  if (level == 1) delta = delta * 0.5f;
  if (delta <= 30) return;
  q.sound(me, kChanVoice, q.s(s_land2_wav), 1, kAttnNorm);
  q.set_i(me, f_deathtype, q.s(s_falling));
  const float points = q.floor((delta - 30) / 2);
  damage(q, me, q.world(), q.world(), points < 1 ? 1 : points);
}

// void() PlayerPostThink: a hard fall's harm; a weapon select waits out the refire; the weapon
// fired; Quake II's footsteps where they are on; the powers.
void PlayerPostThink(A& q) {
  const int32_t me = q.self();
  if ((q.f(me, q.L.f.deadflag) != kDeadNo) | (q.g(g_match_over) != 0)) return;
  if (flag_soft_landing(q)) q.set_f(me, f_fall_speed, 0);
  if (quake_rules(q) & (q.cvar(q.s(s_sv_falldamage)) == 0)) {
    quake_land(q);
  } else {
    player_fall(q);
  }
  if (q.f(me, q.L.f.deadflag) != kDeadNo) return;
  if ((q.f(me, q.L.f.impulse) != 0) & (q.time() >= q.f(me, f_attack_finished))) weapon_impulse(q);
  weapon_frame(q);
  q2_footsteps(q);  // classic remix's `cr_sounds q2`: Quake II's footsteps
  power_frame(q);
  if (quake_rules(q)) quake_power_frame(q);
  flag_after(q);
  q.set_f(q.self(), q.L.f.dmg_take, 0);
}

// void() ClientKill: the kill command, a second after a spawn at the earliest.
void ClientKill(A& q) {
  if (quake_rules(q)) {
    if (q.g(g_match_over) == 0) quake_kill(q);
    return;
  }
  const int32_t me = q.self();
  if ((q.f(me, q.L.f.deadflag) != kDeadNo) | (q.g(g_match_over) != 0)) return;
  if (q.time() < q.f(me, f_spawn_time) + 1) return;
  q.set_i(me, f_deathtype, q.s(s_suicides));
  q.set_f(me, q.L.f.armorvalue, 0);
  damage(q, me, me, me, 1000);
}

// void() ClientDisconnect: told in the loaded game's words (`left`) when it has them, and then
// only in the match.
void ClientDisconnect(A& q) {
  const int32_t me = q.self();
  const int32_t frags = q.ftos(q.f(me, q.L.f.frags));
  const int32_t told = game_words(q, q.s(s_left), q.i(me, q.L.f.netname), frags, 0, 0);
  if (q.is(told, "")) {
    say_all(q, kPrintHigh,
            {q.i(me, q.L.f.netname), q.s(s_left_the_game_with), q.ftos(q.f(me, q.L.f.frags)),
             q.s(s_frags_nl)});
    q.sound(me, kChanBody, q.s(s_tornoff2_wav), 1, kAttnNone);
  } else if (!game_quiet(q)) {
    say_all(q, kPrintHigh, {told});
    q.sound(me, kChanBody, q.s(s_tornoff2_wav), 1, kAttnNone);
  }
  flag_dies(q, me);
  q.set_i(me, q.L.f.classname, q.s(s_disconnected));
  q.set_f(me, q.L.f.takedamage, kDamageNo);
  q.set_f(me, q.L.f.solid, kSolidNot);
}

void player_precache(A& q) {
  q.precache_model(q.s(s_player_mdl));
  for (St s : {s_pain1_wav, s_drown1_wav, s_death1_wav, s_udeath_wav, s_tornoff2_wav,
               s_plyrjmp8_wav, s_water1_wav, s_water2_wav, s_r_item1_wav})
    q.precache_sound(q.s(s));
  if (kCampaignWater)
    for (St s : {s_gasp1_wav, s_gasp2_wav, s_inh2o_wav, s_inlava_wav, s_lburn1_wav, s_lburn2_wav,
                 s_outwater_wav, s_slimbrn2_wav})
      q.precache_sound(q.s(s));
  if (q.cvar(q.s(s_sv_falldamage)) != 0) q.precache_sound(q.s(s_land2_wav));  // player_fall
  gib_precache(q);
  flag_precache(q);
  if (quake_rules(q)) quake_precache(q);
}

}  // namespace shooters_edge::server::rules::SE_RULES_NS
