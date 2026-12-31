// A MONSTER ANOTHER GAME'S MODULE LENDS, IN QUAKE II'S RULES (classic remix's `cr_monsters rtcw`):
// the row says what it is (classic/lent_monsters.hpp), the shared think what it does next
// (classic/lent_monsters_play.hpp), and these files are its body in Quake II's world: what it
// sees, how it steps, falls, gets up again and dies (q2_lent_monsters.cpp) and what its attacks do
// (q2_lent_monster_strikes.cpp).
//
// - **Its kind.** A lent row has no place in the roster (defs/q2_monster_kinds.hpp): its kind
//   number is `kLentKinds` and on, and `monster_kind` answers for both, so a lent one is found,
//   counted, hurt, saved and drawn as the game's own are. `kind(m).classname` is its own name,
//   `lent/rtcw/ai_soldier`, which is its model's in the list too.
// - **As the map is read** (`lent_monsters_named`), a `monster_lent` with the keys `lent` and `was`
//   (client/remix/remix_entities.cpp) takes that class, or the one it stood for when no module
//   lends it or one that walks has no floor under a place one hung in.
// - **Until it finds a foe** it stands, walks its path and hears others' calls as the game's do,
//   and notices a player by its own game's rule. Then the shared mind thinks for it, ten times a
//   second; it goes for him, by his trail when he is out of sight, as the game's own do.
// - **What it keeps** is the shared `LentLife` and where it hides, in its `Q2Monster`.
//
// ge:summary Another game's lent monsters in Quake II's rules: kinds, think, pain, rising, strikes
// ge:keywords q2 lent-monsters cr_monsters monster_lent monster_kind lent_row lent_missile rtcw
// ge:skill shooter bots
// ge:test tests/shooters_edge_q2_lent_monsters_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooter/vec.hpp"
#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kind.hpp"

namespace ge::shooter {
struct WorldEntity;
}

namespace shooters_edge::server {

struct Q2Entity;
struct Q2Missile;
struct Q2Monster;
struct Q2Server;

inline constexpr int kLentKinds = 1000;  // a kind's number from here on: a lent row's
constexpr bool lent_kind(int kind) { return kind >= kLentKinds; }

// The roster's row of kind `kind`, or a lent row told as one.
const ge::classic::roster::Kind& monster_kind(int kind);
// The lent row of kind `kind`; null for one of the roster's.
const ge::classic::LentMonster* lent_row(int kind);
// The kind of class `lent/<game>/<name>`, its game's rows told on the first ask; else -1.
int lent_kind_named(std::string_view classname);

// The map's `monster_lent` entities given their classes, once its brushes can be traced.
void lent_monsters_named(Q2Server& s);
// What kind `kind` needs loaded with the map: its sounds, and the models it throws.
void lent_precache(Q2Server& s, int kind);
// And of one of Quake's kinds: what it throws, its sounds (q2_quake_monsters.cpp).
void quake_precache(Q2Server& s, int kind);
// Its health by the skill and its first frame, as it is spawned or raised.
void lent_spawned(Q2Server& s, Q2Monster& m);

// One read from a save: its kind by its class, and a think that fits its row.
void lent_restored(const Q2Server& s, Q2Monster& m);

// The parts of a monster's frame that are its own (each only for a lent one).
void lent_wakes(Q2Server& s, Q2Monster& m, bool saw);
bool lent_notices(Q2Server& s, const Q2Monster& m, int slot);
void lent_voice(Q2Server& s, Q2Monster& m, bool walking);
bool lent_down(Q2Server& s, Q2Monster& m);  // lying or getting up: true when that was the frame
void lent_thinks(Q2Server& s, Q2Monster& m);
void lent_pose(Q2Server& s, Q2Monster& m, bool moved);
void lent_lands(Q2Server& s, Q2Monster& m, int slot);  // its leap, on a player
// A blow of `damage` on a living one; it may lie down to get up again, or die.
void lent_hurt(Q2Server& s, Q2Monster& m, int attacker, int damage, ge::shooter::Vec3f dir,
               bool splash);
void lent_dies(Q2Server& s, Q2Monster& m);

// Attack `a` of `m` strikes once (`spread` and `harm` as its mind chose them).
void lent_strikes(Q2Server& s, Q2Monster& m, const ge::classic::LentAttack& a, float spread,
                  float harm);
// What one threw, a step on; false when it is no lent one's.
bool lent_missile(Q2Server& s, Q2Missile& m);
// Its world row: its model, its trail and its light.
void lent_missile_row(const Q2Server& s, const Q2Missile& m, ge::shooter::WorldEntity& r);
// The fire they throw, a frame on.
void lent_monsters_frame(Q2Server& s);
// How a death by a lent attack reads after the victim's name; empty for any other cause.
std::string_view lent_obituary(int cause);

}  // namespace shooters_edge::server
