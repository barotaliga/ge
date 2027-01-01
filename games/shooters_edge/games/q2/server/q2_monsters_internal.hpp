// Quake II's monsters, the calls their files make into one another (q2_monster_ai.hpp has
// the ones other files use). Not part of the public API (q2_monsters.hpp).
//
// ge:summary Quake II's monsters: the cross-file calls of q2_monsters*.cpp
// ge:keywords q2 monsters monster-ai-helpers
// ge:skill shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#pragma once

#include "shooters_edge/games/q2/server/q2_monsters.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>

#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/games/q2/server/q2_actor.hpp"
#include "shooters_edge/games/q2/server/q2_event.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/games/q2/server/q2_flash.hpp"
#include "shooters_edge/games/q2/server/q2_gz.hpp"
#include "shooters_edge/games/q2/server/q2_lines.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_monster_ai.hpp"
#include "shooters_edge/games/q2/server/q2_monster_pain.hpp"
#include "shooters_edge/games/q2/server/q2_monster_steps.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_targets.hpp"

#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_monster_mind.hpp"
#else
// A build without Quake: none of its kinds is in the roster, so none runs by Quake's mind.
namespace shooters_edge::server::q1_mind {
constexpr bool runs(std::string_view) { return false; }
}  // namespace shooters_edge::server::q1_mind
#endif

namespace shooters_edge::server {
namespace gc = ge::classic;

namespace monster_ai {
using gc::q2_mind::kDuckDrop;
using gc::roster::Duck;
using gc::roster::kDucks;
using gc::roster::kDuckShoot;
using gc::roster::kDuckShootLoop;

int kind_of(const Q2Server& s, std::string_view classname);
bool deathmatch(const Q2Server& s);
int skill(const Q2Server& s);
double random01(Q2Server& s);
float crandom(Q2Server& s);
sh::Vec3f unpack(const int32_t v[3]);
void sound(Q2Server& s, int e, const char* sample, float reach);
sh::Vec3f eye(const Q2Entity& e, const Kind& k);
sh::Vec3f player_eye(const Q2Player& p);
bool hunted(const Q2Server& s, int slot);
bool targetable(const Q2Server& s, int slot);
int foe_of_entity(int e);
int foe_entity(int foe);
const Q2Monster* foe_monster(const Q2Server& s, int foe);
bool foe_alive(const Q2Server& s, int foe);
sh::Vec3f foe_at(const Q2Server& s, int foe);
sh::Vec3f foe_velocity(const Q2Server& s, int foe);
sh::Vec3f foe_eye(const Q2Server& s, int foe);
void foe_box(const Q2Server& s, int foe, sh::Vec3f& mins, sh::Vec3f& maxs);
Range range_to(sh::Vec3f a, sh::Vec3f b);
sh::Vec3f forward_of(float yaw);
bool in_front(const Q2Entity& e, sh::Vec3f at);
float yaw_to(sh::Vec3f d);
const Kind& kind(const Q2Monster& m);
bool named(const Q2Monster& m, std::string_view classname);
Q2Entity& body(Q2Server& s, const Q2Monster& m);
void gib_monster(Q2Server& s, const Q2Monster& m, int damage);
bool afloat(const Kind& k);
bool wet(const Q2Server& s, sh::Vec3f p);
sh::Vec3f foot(const Q2Entity& e, sh::Vec3f origin);
void liquids_level(const Q2Server& s, Q2Monster& m);
ge::classic::Q2Trace sweep(const Q2Server& s, const Q2Monster& m, sh::Vec3f start, sh::Vec3f end);
bool reaches(const Q2Server& s, const Q2Monster& m, int foe, int32_t mask);
bool on_floor(const Q2Server& s, const Q2Monster& m);
bool step(Q2Server& s, Q2Monster& m, sh::Vec3f move);
void fall(Q2Server& s, Q2Monster& m);
void turn(Q2Entity& e, const Kind& k, float ideal);
void go_to(Q2Server& s, Q2Monster& m, sh::Vec3f goal, float speed);
void found(Q2Server& s, Q2Monster& m, int foe, bool saw);
bool in_dark(const Q2Server& s, int slot);
bool sees(const Q2Server& s, const Q2Monster& m, int foe);
void notice(Q2Server& s, Q2Monster& m);
int frames(float seconds);
void begin_attack(Q2Server& s, Q2Monster& m, int i);
void attacking(Q2Server& s, Q2Monster& m);
// Quake's kinds' (q2_quake_monsters.cpp): `i` 0 the blow, 2 the shot or the leap, 3 the charge.
inline constexpr int kQuakeCharge = 3;
void quake_begins(Q2Server& s, Q2Monster& m, int i);
void quake_attacks(Q2Server& s, Q2Monster& m);
void quake_lands_on(Q2Server& s, Q2Monster& m,
                    int slot);                      // a leap's end on a player, too slow or not
void quake_landed(Q2Server& s, Q2Monster& m);       // and on the ground again
bool quake_apart(Q2Server& s, const Q2Monster& m);  // its own pieces; false: not Quake's
bool quake_torn(int kind, int health, bool& torn);  // told for Quake's kinds alone
void quake_falls(Q2Server& s, const Q2Monster& m);
// The zombie's knockdown: a blow it lived through (told whether it went down), and its step.
bool quake_knocked(Q2Server& s, Q2Monster& m, int damage);
// What a blow of `damage` does to one that has only so much given back (`mends_left`): its end when
// that is spent.
int quake_worn(const Q2Server& s, Q2Monster& m, int damage);
bool quake_down(Q2Server& s, Q2Monster& m);  // false: up
int ranged_count(const Kind& k);
int pick_ranged(Q2Server& s, const Q2Monster& m, float dist);
bool leap_test(Q2Server& s, Q2Monster& m);
void quake_choose(Q2Server& s, Q2Monster& m);
void choose(Q2Server& s, Q2Monster& m);
const Duck* duck_of(const Q2Monster& m);
bool soldier(const Q2Monster& m);
bool stamps(const Q2Monster& m);
void ducking(Q2Server& s, Q2Monster& m);
float arrive(Q2Server& s, int e);
void arrive_corner(Q2Server& s, Q2Monster& m);
const char* insane_pain(Q2Server& s, int health);
void dying_shot(Q2Server& s, Q2Monster& m);
void run_and_shoot(Q2Server& s, Q2Monster& m);
bool fidgets_on_call(const Kind& k);
void flies(Q2Server& s, Q2Monster& m);
void voice(Q2Server& s, Q2Monster& m);
bool sees_point(const Q2Server& s, const Q2Monster& m, sh::Vec3f p);
int next_mark(const Q2Server& s, const Q2Monster& m, bool first);
void correct(Q2Server& s, Q2Monster& m);
void pursue(Q2Server& s, Q2Monster& m);
void trail_frame(Q2Server& s);
void to_combat_point(Q2Server& s, Q2Monster& m);
void think(Q2Server& s, Q2Monster& m);
void blow_up(Q2Server& s, Q2Monster& m);
void bring_out(Q2Server& s, const Q2Monster& m);
void lie(Q2Server& s, Q2Monster& m);
bool tears(const Q2Monster& m, int health);
void die(Q2Server& s, Q2Monster& m, int attacker, int damage);

}  // namespace monster_ai

// Hurt by `attacker` (a foe's number), it turns on him or not (q2_monsters_hurt.cpp).
void react(Q2Server& s, Q2Monster& m, int attacker);

}  // namespace shooters_edge::server
