// THE CAMPAIGN'S DECLARATION: the single-player game's own globals, fields and functions after the
// shared ones (common_decl.hpp), the enums the rules index by, the campaign's view of the server's
// calls (`A`) over the single-player form, its constants, and the rules one campaign file calls in
// another. Internal to games/shooters_edge/rules.
//
// ge:summary The campaign's declaration: its own lists, enums, the rules' view and helpers
// ge:keywords campaign native-campaign declaration x-list globals fields functions monsters
// ge:keywords single-player-form
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "shooters_edge/games/q1/defs/q1_monster_kinds.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_mind.hpp"
#include "shooters_edge/games/q1/server/rules_common_decl.hpp"

namespace shooters_edge::server::rules::campaign {

// THE CAMPAIGN'S OWN GLOBALS (the server, the bots and the labs find `intermission_running` and
// `finale_words` by name).
#define SE_CAMPAIGN_GLOBALS(X)        \
  X(sight_entity, kTypeEntity)        \
  X(sight_entity_time, kTypeFloat)    \
  X(intermission_running, kTypeFloat) \
  X(intermission_exit, kTypeFloat)    \
  X(next_map, kTypeString)            \
  X(finale_words, kTypeString)        \
  X(lava_boss, kTypeEntity)           \
  X(sq_trail, kTypeEntity)            \
  X(sq_trail_head, kTypeFloat)

// THE CAMPAIGN'S OWN FIELDS: a monster's mind and frames, then the map's keys (`map`, `count`,
// `mangle`, `t_length`, `t_width`).
#define SE_CAMPAIGN_FIELDS(X)   \
  X(th_stand, kTypeFunction)    \
  X(th_walk, kTypeFunction)     \
  X(th_run, kTypeFunction)      \
  X(th_melee, kTypeFunction)    \
  X(th_missile, kTypeFunction)  \
  X(th_pain, kTypeFunction)     \
  X(th_check, kTypeFunction)    \
  X(movetarget, kTypeEntity)    \
  X(oldenemy, kTypeEntity)      \
  X(pausetime, kTypeFloat)      \
  X(search_time, kTypeFloat)    \
  X(attack_state, kTypeFloat)   \
  X(walk_step, kTypeFloat)      \
  X(roster_row, kTypeFloat)     \
  X(run_step, kTypeFloat)       \
  X(anim_step, kTypeFloat)      \
  X(fr_stand, kTypeVector)      \
  X(fr_walk, kTypeVector)       \
  X(fr_run, kTypeVector)        \
  X(fr_melee, kTypeVector)      \
  X(fr_missile, kTypeVector)    \
  X(fr_leap, kTypeVector)       \
  X(fr_pain, kTypeVector)       \
  X(fr_death, kTypeVector)      \
  X(fr_now, kTypeVector)        \
  X(fr_death2, kTypeVector)     \
  X(death_solid, kTypeFloat)    \
  X(drop_ammo, kTypeFloat)      \
  X(stagger_until, kTypeFloat)  \
  X(gib_health, kTypeFloat)     \
  X(head_model, kTypeString)    \
  X(gib_model, kTypeString)     \
  X(gib_first, kTypeFloat)      \
  X(gib_noise, kTypeString)     \
  X(claw_factor, kTypeFloat)    \
  X(map, kTypeString)           \
  X(count, kTypeFloat)          \
  X(mangle, kTypeVector)        \
  X(sq_kind, kTypeFloat)        \
  X(sq_slot, kTypeFloat)        \
  X(sq_next, kTypeFloat)        \
  X(sq_marks, kTypeFloat)       \
  X(sq_aim, kTypeVector)        \
  X(sq_end, kTypeFloat)         \
  X(sq_loops, kTypeFloat)       \
  X(sq_rest, kTypeFloat)        \
  X(sq_shot, kTypeFloat)        \
  X(sq_lost, kTypeFloat)        \
  X(sq_on_trail, kTypeFloat)    \
  X(sq_search, kTypeFloat)      \
  X(sq_trail_time, kTypeFloat)  \
  X(sq_last_sight, kTypeVector) \
  X(sq_goal, kTypeEntity)       \
  X(sq_side_step, kTypeFloat)   \
  X(sq_real_goal, kTypeVector)  \
  X(sq_trail_last, kTypeVector) \
  X(sq_sound, kTypeFloat)       \
  X(sq_sound_at, kTypeVector)   \
  X(sq_duck_frame, kTypeFloat)  \
  X(sq_duck_hold, kTypeFloat)   \
  X(sq_duck_shoot, kTypeFloat)  \
  X(sq_ducked, kTypeFloat)      \
  X(sq_duck_still, kTypeFloat)  \
  X(sq_run_step, kTypeFloat)    \
  X(sq_impact, kTypeFloat)      \
  X(sq_impact_at, kTypeVector)  \
  X(sq_health, kTypeFloat)      \
  X(sq_falls_until, kTypeFloat) \
  X(lent, kTypeString)          \
  X(was, kTypeString)           \
  X(lent_kind, kTypeFloat)      \
  X(lent_health, kTypeFloat)    \
  X(lent_busy, kTypeFloat)      \
  X(lent_up, kTypeFloat)        \
  X(lent_spot, kTypeVector)     \
  X(lent_life0, kTypeVector)    \
  X(lent_life1, kTypeVector)    \
  X(lent_life2, kTypeVector)    \
  X(lent_life3, kTypeVector)    \
  X(lent_life4, kTypeVector)    \
  X(lent_life5, kTypeVector)    \
  X(lent_life6, kTypeVector)    \
  X(lent_life7, kTypeVector)    \
  X(lent_life8, kTypeVector)    \
  X(lefty, kTypeFloat)          \
  X(last_health, kTypeFloat)    \
  X(coop_taken, kTypeFloat)     \
  X(match_health, kTypeFloat)

// QUAKE II'S MONSTERS the campaign runs (classic remix, campaign_q2.hpp): each kind's
// spawn by its class name, then the rules they share (campaign_q2_kinds.cpp). None in a build
// without Quake II (SE_BUILT_Q2): its monsters are never spawned there.
#if !SE_BUILT_Q2
#define SE_CAMPAIGN_Q2_FUNCTIONS(X)
#else
#define SE_CAMPAIGN_Q2_FUNCTIONS(X)                   \
  X(monster_soldier_light, "monster_soldier_light")   \
  X(monster_soldier, "monster_soldier")               \
  X(monster_soldier_ss, "monster_soldier_ss")         \
  X(monster_infantry, "monster_infantry")             \
  X(monster_gunner, "monster_gunner")                 \
  X(monster_berserk, "monster_berserk")               \
  X(monster_gladiator, "monster_gladiator")           \
  X(monster_flyer, "monster_flyer")                   \
  X(monster_parasite, "monster_parasite")             \
  X(monster_mutant, "monster_mutant")                 \
  X(monster_chick, "monster_chick")                   \
  X(monster_tank, "monster_tank")                     \
  X(monster_flipper, "monster_flipper")               \
  X(monster_floater, "monster_floater")               \
  X(monster_medic, "monster_medic")                   \
  X(monster_brain, "monster_brain")                   \
  X(monster_hover, "monster_hover")                   \
  X(monster_tank_commander, "monster_tank_commander") \
  X(sq_melee, "sq_melee")                             \
  X(sq_missile, "sq_missile")                         \
  X(sq_attack_step, "sq_attack_step")                 \
  X(sq_pain, "sq_pain")                               \
  X(sq_flinch, "sq_flinch")                           \
  X(sq_blast, "sq_blast")                             \
  X(sq_grenade_touch, "sq_grenade_touch")             \
  X(sq_rocket_touch, "sq_rocket_touch")               \
  X(sq_leap_touch, "sq_leap_touch")                   \
  X(sq_medic_check, "sq_medic_check")                 \
  X(sq_check, "sq_check")                             \
  X(sq_duck, "sq_duck")                               \
  X(sq_run_shoot, "sq_run_shoot")
#endif

// THE CAMPAIGN'S OWN FUNCTIONS by name: the hooks, the map's things, every think, touch, use and
// `th_` a rule stores (the C++ `main_hook` is the program's `main`). `use_targets` is shared but
// stored here as a relay's use.
#define SE_CAMPAIGN_FUNCTIONS(X)                      \
  X(main_hook, "main")                                \
  X(StartFrame, "StartFrame")                         \
  X(SetNewParms, "SetNewParms")                       \
  X(SetChangeParms, "SetChangeParms")                 \
  X(worldspawn, "worldspawn")                         \
  X(use_targets, "use_targets")                       \
  X(info_player_start, "info_player_start")           \
  X(info_player_start2, "info_player_start2")         \
  X(info_player_coop, "info_player_coop")             \
  X(info_player_deathmatch, "info_player_deathmatch") \
  X(info_intermission, "info_intermission")           \
  X(info_null, "info_null")                           \
  X(info_notnull, "info_notnull")                     \
  X(intermission_start, "intermission_start")         \
  X(changelevel_touch, "changelevel_touch")           \
  X(trigger_changelevel, "trigger_changelevel")       \
  X(secret_touch, "secret_touch")                     \
  X(trigger_secret, "trigger_secret")                 \
  X(counter_use, "counter_use")                       \
  X(trigger_counter, "trigger_counter")               \
  X(trigger_relay, "trigger_relay")                   \
  X(setskill_touch, "setskill_touch")                 \
  X(trigger_setskill, "trigger_setskill")             \
  X(trigger_monsterjump, "trigger_monsterjump")       \
  X(sigil_touch, "sigil_touch")                       \
  X(item_sigil, "item_sigil")                         \
  X(key_touch, "key_touch")                           \
  X(item_key1, "item_key1")                           \
  X(item_key2, "item_key2")                           \
  X(monster_stand, "monster_stand")                   \
  X(monster_walk, "monster_walk")                     \
  X(monster_run, "monster_run")                       \
  X(monster_hurt, "monster_hurt")                     \
  X(monster_use, "monster_use")                       \
  X(corpse_fall, "corpse_fall")                       \
  X(monster_die, "monster_die")                       \
  X(monster_begin, "monster_begin")                   \
  X(monster_missile_touch, "monster_missile_touch")   \
  X(corner_touch, "corner_touch")                     \
  X(path_corner, "path_corner")                       \
  X(army_attack, "army_attack")                       \
  X(army_missile, "army_missile")                     \
  X(army_flinch, "army_flinch")                       \
  X(army_pain, "army_pain")                           \
  X(monster_army, "monster_army")                     \
  X(dog_bite_step, "dog_bite_step")                   \
  X(dog_melee, "dog_melee")                           \
  X(dog_leap_touch, "dog_leap_touch")                 \
  X(dog_leap_step, "dog_leap_step")                   \
  X(dog_check, "dog_check")                           \
  X(dog_flinch, "dog_flinch")                         \
  X(dog_pain, "dog_pain")                             \
  X(monster_dog, "monster_dog")                       \
  X(knight_swing, "knight_swing")                     \
  X(knight_melee, "knight_melee")                     \
  X(knight_check, "knight_check")                     \
  X(knight_flinch, "knight_flinch")                   \
  X(knight_pain, "knight_pain")                       \
  X(monster_knight, "monster_knight")                 \
  X(ogre_grenade_blast, "ogre_grenade_blast")         \
  X(ogre_grenade_touch, "ogre_grenade_touch")         \
  X(ogre_throw, "ogre_throw")                         \
  X(ogre_missile, "ogre_missile")                     \
  X(ogre_saw, "ogre_saw")                             \
  X(ogre_melee, "ogre_melee")                         \
  X(ogre_flinch, "ogre_flinch")                       \
  X(ogre_pain, "ogre_pain")                           \
  X(monster_ogre, "monster_ogre")                     \
  X(monster_ogre_marksman, "monster_ogre_marksman")   \
  X(ghoul_throw, "ghoul_throw")                       \
  X(ghoul_missile, "ghoul_missile")                   \
  X(ghoul_down, "ghoul_down")                         \
  X(ghoul_hurt, "ghoul_hurt")                         \
  X(ghoul_pain, "ghoul_pain")                         \
  X(ghoul_die, "ghoul_die")                           \
  X(ghoul_hangs, "ghoul_hangs")                       \
  X(monster_zombie, "monster_zombie")                 \
  X(wizard_spit, "wizard_spit")                       \
  X(wizard_missile, "wizard_missile")                 \
  X(wizard_check, "wizard_check")                     \
  X(wizard_flinch, "wizard_flinch")                   \
  X(wizard_pain, "wizard_pain")                       \
  X(wizard_die, "wizard_die")                         \
  X(monster_wizard, "monster_wizard")                 \
  X(fish_bite_step, "fish_bite_step")                 \
  X(fish_melee, "fish_melee")                         \
  X(fish_pain, "fish_pain")                           \
  X(monster_fish, "monster_fish")                     \
  X(demon_claw, "demon_claw")                         \
  X(demon_melee, "demon_melee")                       \
  X(demon_leap_touch, "demon_leap_touch")             \
  X(demon_leap_step, "demon_leap_step")               \
  X(demon_check, "demon_check")                       \
  X(demon_flinch, "demon_flinch")                     \
  X(demon_pain, "demon_pain")                         \
  X(monster_demon1, "monster_demon1")                 \
  X(shambler_claw, "shambler_claw")                   \
  X(shambler_melee, "shambler_melee")                 \
  X(shambler_bolt, "shambler_bolt")                   \
  X(shambler_missile, "shambler_missile")             \
  X(shambler_flinch, "shambler_flinch")               \
  X(shambler_pain, "shambler_pain")                   \
  X(monster_shambler, "monster_shambler")             \
  X(caster_ball_touch, "caster_ball_touch")           \
  X(caster_ball_home, "caster_ball_home")             \
  X(caster_cast, "caster_cast")                       \
  X(caster_missile, "caster_missile")                 \
  X(caster_flinch, "caster_flinch")                   \
  X(caster_pain, "caster_pain")                       \
  X(monster_shalrath, "monster_shalrath")             \
  X(enforcer_fire, "enforcer_fire")                   \
  X(enforcer_missile, "enforcer_missile")             \
  X(enforcer_flinch, "enforcer_flinch")               \
  X(enforcer_pain, "enforcer_pain")                   \
  X(monster_enforcer, "monster_enforcer")             \
  X(tarbaby_touch, "tarbaby_touch")                   \
  X(tarbaby_bounce, "tarbaby_bounce")                 \
  X(tarbaby_check, "tarbaby_check")                   \
  X(tarbaby_die, "tarbaby_die")                       \
  X(monster_tarbaby, "monster_tarbaby")               \
  X(hknight_swing, "hknight_swing")                   \
  X(hknight_melee, "hknight_melee")                   \
  X(hknight_charge, "hknight_charge")                 \
  X(hknight_cast, "hknight_cast")                     \
  X(hknight_missile, "hknight_missile")               \
  X(hknight_check, "hknight_check")                   \
  X(hknight_flinch, "hknight_flinch")                 \
  X(hknight_pain, "hknight_pain")                     \
  X(monster_hell_knight, "monster_hell_knight")       \
  X(boss_ball_touch, "boss_ball_touch")               \
  X(arrival_touch, "arrival_touch")                   \
  X(boss_think, "boss_think")                         \
  X(boss_use, "boss_use")                             \
  X(boss_sink, "boss_sink")                           \
  X(boss_struck, "boss_struck")                       \
  X(monster_boss, "monster_boss")                     \
  X(lightning_use, "lightning_use")                   \
  X(event_lightning, "event_lightning")               \
  X(oldone_flash, "oldone_flash")                     \
  X(oldone_wake, "oldone_wake")                       \
  X(oldone_thrash, "oldone_thrash")                   \
  X(oldone_die, "oldone_die")                         \
  X(oldone_sway, "oldone_sway")                       \
  X(monster_oldone, "monster_oldone")                 \
  SE_CAMPAIGN_Q2_FUNCTIONS(X)                         \
  X(monster_lent, "monster_lent")                     \
  X(lent_run, "lent_run")                             \
  X(lent_hurt, "lent_hurt")                           \
  X(lent_die, "lent_die")                             \
  X(lent_lies, "lent_lies")                           \
  X(lent_leap_touch, "lent_leap_touch")               \
  X(lent_shot_touch, "lent_shot_touch")               \
  X(lent_shot_bursts, "lent_shot_bursts")             \
  X(lent_spirit_turns, "lent_spirit_turns")           \
  X(corpse_hit, "corpse_hit")                         \
  X(coop_plat_rise, "coop_plat_rise")

// THE RULES called by name WITH ARGUMENTS (the tests' and the tools' blows), after the list above:
// each reads its parameters as the bytecode passes them.
#define SE_CAMPAIGN_CALLS(X)             \
  X(damage_call, "damage")               \
  X(radius_damage_call, "radius_damage") \
  X(teleport_arrived_call, "teleport_arrived")

#define SE_X(name, ...) g_##name,
enum Gl : uint8_t { SE_COMMON_GLOBALS(SE_X) SE_CAMPAIGN_GLOBALS(SE_X) kGlobalCount };
#undef SE_X
#define SE_X(name, ...) f_##name,
enum Fd : uint8_t { SE_COMMON_FIELDS(SE_X) SE_CAMPAIGN_FIELDS(SE_X) kFieldCount };
#undef SE_X
#define SE_X(name, ...) s_##name,
enum St : uint16_t { SE_RULES_STRINGS(SE_X) kStringCount };
#undef SE_X
#define SE_X(name, text) std::string_view{text},
// Every entry is its own literal (the list is long and alike, which the comma check misreads).
// NOLINTNEXTLINE(bugprone-suspicious-missing-comma)
inline constexpr std::string_view kStText[] = {SE_RULES_STRINGS(SE_X)};
#undef SE_X
// A string by its text (a table's model or sound); kStringCount when the rules have none such.
constexpr St st_of(std::string_view text) {
  for (size_t k = 0; k < std::size(kStText); k++)
    if (kStText[k] == text) return static_cast<St>(k);
  return kStringCount;
}
#define SE_X(name, ...) fn_##name,
enum Fn : uint16_t {
  SE_COMMON_FUNCTIONS(SE_X) SE_CAMPAIGN_FUNCTIONS(SE_X) SE_CAMPAIGN_CALLS(SE_X) kFunctionCount
};
#undef SE_X

// Where an effect's bytes go: the broadcast, already in it when written.
constexpr float kMsgEffect = 0;

// THE RULES' VIEW of the server's calls: the program's view (server/rules_calls.hpp's `Own`) over
// the campaign's enums, plus the single-player form's own globals.
struct A : Own<Gl, Fd, St, Fn> {
  explicit A(const se_rules_call_v1& c) : Own(c) {}
  // The single-player form's own.
  float deathmatch() const { return gf(L.g.deathmatch); }
  float coop() const { return gf(L.g.coop); }
  float serverflags() const { return gf(L.g.serverflags); }
  // The form's counters, kept for the status bar.
  void add_to(int g, float n) { set_gf(g, gf(g) + n); }
};

#include "shooters_edge/games/q1/server/rules_common.inc"

// THE CAMPAIGN'S CONSTANTS.
constexpr float kMovetypeStep = 4, kMovetypeFly = 5;
constexpr int kFlFly = 1, kFlSwim = 2, kFlMonster = 32, kFlNotarget = 128, kFlWaterjump = 2048;
constexpr float kSvcKilledmonster = 27, kSvcFinale = 31;
constexpr float kDropShells = 1, kDropCells = 2, kDropRockets = 3;
constexpr float kAsStraight = 1, kAsSlide = 2, kAsMelee = 3, kAsMissile = 4;
constexpr float kRangeMelee = 0, kRangeNear = 1, kRangeMid = 2, kRangeFar = 3;
constexpr int kSpawnAmbush = 1;
constexpr float kForever = 100000000;

// A rule stored in a field, run as the bytecode's call of it (a float one's answer read after).
inline void run_field(A& q, int32_t e, Fd k) { q.call(q.i(e, k)); }

// A step of an attack, a leap or a pain: the think again in 0.1 s.
inline void think_again(A& q, Fn fn) {
  q.set_i(q.self(), q.L.f.think, q.fn(fn));
  q.set_f(q.self(), q.L.f.nextthink, q.time() + 0.1f);
}
inline float anim_step(A& q) { return q.f(q.self(), f_anim_step); }
// The next pain no sooner than `secs` from now.
inline void hold_pain(A& q, float secs) {
  if (q.f(q.self(), f_pain_finished) < q.time() + secs)
    q.set_f(q.self(), f_pain_finished, q.time() + secs);
}
// A kind's frames for a state: `first` to `last`, the model has them.
inline void set_frames(A& q, Fd k, float first, float last) {
  q.set_v(q.self(), k, {first, last, 1});
}
inline Vec3 enemy_origin(A& q) { return q.v(q.i(q.self(), q.L.f.enemy), q.L.f.origin); }
inline float enemy_distance(A& q) { return q.vlen(enemy_origin(q) - q.v(q.self(), q.L.f.origin)); }

// THE RULES one campaign file calls in another.
// campaign_world
void intermission_start(A& q);
// campaign_ai
float range_to(A& q, int32_t targ);
bool can_see(A& q, int32_t targ);
bool in_front(A& q, int32_t targ);
bool face_enemy(A& q);
void found_target(A& q);
bool look_for_target(A& q);
q1_mind::Choice monster_chooses(A& q, q1_mind::Test test);
bool check_attack(A& q);
void melee_blow_n(A& q, float n, float factor);
void melee_blow(A& q, float factor);
void ai_charge(A& q, float dist);
void frame_loop(A& q, Vec3 r);
void anim_begin(A& q, Vec3 r);
void anim_tick(A& q);
void throw_gib_at(A& q, int32_t mdl, Vec3 org, float dm);
void monster_start(A& q, int32_t mdl, float hp, Vec3 lo, Vec3 hi);
void walkmonster_start(A& q, int32_t mdl, float hp, Vec3 lo, Vec3 hi);
void flymonster_start(A& q, int32_t mdl, float hp, Vec3 lo, Vec3 hi);
void swimmonster_start(A& q, int32_t mdl, float hp, Vec3 lo, Vec3 hi);
bool no_monsters_here(A& q);
void aim_along(A& q, Vec3 dir);
int32_t monster_missile(A& q, int32_t mdl, float spd, float points, float lob);
int32_t monster_missile_from(A& q, Vec3 from, int32_t mdl, float spd, float points, float lob);
// The same along v_forward.
int32_t monster_missile_along(A& q, Vec3 from, int32_t mdl, float spd, float points, float lob);
Vec3 weapon_at(A& q, float ahead, float right, float up);
Vec3 q1_weapon_at(A& q, std::string_view kind, int n = 0);
void flinch(A& q, Fn again, float steps);
void monster_kind(A& q, St sight, St death, St head, float gib_health, float walk, float run);
// A kind of Quake's by its row (games/q1/defs/q1_monster_kinds.hpp): `begin` precaches what it uses
// and sets its calls, its death and its frames; `start` puts it in the world by its body.
void q1_kind_begin(A& q, const ge::classic::Q1MonsterKind& k);
void q1_kind_start(A& q, const ge::classic::Q1MonsterKind& k);
void lands_no_flag(A& q, int32_t e);
// The foe gone: back to the one before him, its path or its post.
void lost_enemy(A& q);
// A monster of another game's moved to the nearest place its box fits (campaign_ai).
void fit_where_placed(A& q, int32_t me, bool walker);
// campaign_q2_kinds: Quake II's monsters decide by Quake II's mind
// (games/shooters_edge/games/q2/defs/q2_monster_mind.hpp)
bool sq_runs(A& q, int32_t e);
bool sq_choose(A& q);
bool sq_sees(A& q, int32_t foe);
bool sq_hurt_by_monster(A& q, int32_t attacker);
void sq_take_pain(A& q);
void sq_found(A& q);
void sq_chase(A& q);
void sq_trail_frame(A& q);
bool sq_hear(A& q);
bool sq_to_sound(A& q);
void sq_offer_dodge(A& q, int32_t missile);
void sq_note_impact(A& q, int32_t by, Vec3 at);
bool sq_busy(A& q);
void sq_dying_shot(A& q);
void sq_dies(A& q);
void sq_lies(A& q);
bool sq_crashes(A& q);
void sq_tear_apart(A& q);
void corpse_fall(A& q);
void corpse_hit(A& q);
void tear_apart(A& q);
// campaign_lent: a monster another game's module lends (classic/lent_monsters.hpp), run by the
// shared think over Quake's world
bool lent_runs(A& q, int32_t e);
bool lent_sees(A& q, int32_t foe);
void lent_found(A& q);
void lent_idles(A& q);
bool lent_fights(A& q, int32_t attacker);
// campaign_program: a function's number by its name, or -1
int function_named(std::string_view name);
// campaign_monsters
void leap_off(A& q, float fwd, float up, Fn touch);
void ai_precache(A& q);

#define SE_X(name, ...) void name(A& q);
SE_CAMPAIGN_FUNCTIONS(SE_X)
SE_CAMPAIGN_CALLS(SE_X)
#undef SE_X

}  // namespace shooters_edge::server::rules::campaign
