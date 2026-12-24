// THE GUNS' SPENT SHELLS (r_shells, the modern look): each classic game's guns that throw out a
// case as they fire, and when and how, as the game's own data; the cases' kinds and sounds are
// classic enhance's (shooters_edge/classic/enhance/shells.hpp), their flight and their look the
// engine's (render/casing.hpp): solved whole the moment a case leaves its gun, so none is stepped.
//
// - WHO THROWS. (A nail has no case: the nail guns throw none.) The player's own gun (the hand's
// shot: `held_cases`, by the held weapon's model or,
//   for Shooter's Edge's own set, its weapon); another player in Quake (his gun's flash on a
//   shotgun's firing frame, `shotatt*`) and a monster with a shotgun (its flash; Quake's soldier);
//   in Quake II every gun's flash value, a player's or a monster's (its shotguns throw hulls, its
//   machine guns brass, the big guns of its tanks and bosses heavy brass).
// - WHEN. A pump or a break throws its hulls a moment after the shot (`Ejection::delay_s`); a
//   machine gun at once. The chain gun's flash value says how many rounds left it.
// - WHERE. From the gun's port, a little back from its muzzle and to its right, out to the right
//   and up with the shooter's own speed; each case on its own seed, so a burst sprays. They bounce
//   off the map's faces (the marks' receivers), clatter by what they land on (the face's texture's
//   class), sink slowly under water and lie for kCaseLieS.
//
// ge:summary The guns' spent shells: each game's ejecting guns, thrown, drawn and heard
// ge:keywords shells spent-case casing eject ejection r_shells shotgun machinegun chaingun
// ge:keywords held_cases step_cases case-sound flown-case angles_of_turn
// ge:skill shooter classicenhance
// ge:test tests/shooters_edge_shells_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/quat.hpp"
#include "detail/surfaces.hpp"
#include "render/casing.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/enhance/shells.hpp"

namespace ge::brush {
struct Map;
}

namespace shooters_edge::client {

using ge::classic::Casing;

// How a gun throws its spent cases.
struct Ejection {
  Casing casing = Casing::hull;
  int count = 1;        // cases a shot
  float delay_s = 0;    // after the shot (a pump's stroke, a break's opening)
  float gap_s = 0.03f;  // between one shot's cases
  // Its port from the muzzle (the held gun) or the gun's point (another's), map units: back along
  // the gun, to its right, below it.
  float back_u = 8, right_u = 2, down_u = 1;
  // The way a case leaves, m/s: to the gun's right, up, back.
  float right_mps = 1.6f, up_mps = 1.6f, back_mps = 0.3f;
};

// The guns' ejections, by kind. A pump throws its hull as the slide comes back; a break drops both
// as it opens, down and back.
inline constexpr Ejection kPump{Casing::hull, 1, 0.3f, 0.03f, 8, 2, 1, 1.4f, 1.6f, 0.3f};
inline constexpr Ejection kBreak{Casing::hull, 2, 0.5f, 0.04f, 4, 1, 3, 0.8f, 0.6f, 1.6f};
inline constexpr Ejection kQ2Pump{Casing::hull, 1, 0.35f, 0.03f, 8, 2, 1, 1.4f, 1.6f, 0.3f};
inline constexpr Ejection kQ2Break{Casing::hull, 2, 0.55f, 0.04f, 4, 1, 3, 0.8f, 0.6f, 1.6f};
// A machine gun throws its brass at once, out to the right.
inline constexpr Ejection kBrass{Casing::brass, 1, 0, 0.03f, 8, 2, 1, 1.8f, 1.6f, 0.3f};
inline constexpr Ejection kBrass2{Casing::brass, 2, 0, 0.03f, 8, 2, 1, 1.8f, 1.6f, 0.3f};
inline constexpr Ejection kBrass3{Casing::brass, 3, 0, 0.025f, 8, 2, 1, 1.8f, 1.6f, 0.3f};
// Our pistol's slide throws its short case up and out; our minigun its heavy ones, down past the
// hand.
inline constexpr Ejection kPistolBrass{Casing::pistol, 1, 0.03f, 0.03f, 5, 1, 0, 1.5f, 1.9f, 0.4f};
inline constexpr Ejection kMinigunBrass{Casing::heavy, 1, 0, 0.03f, 12, 2, 2, 2.0f, 0.8f, 0.3f};
inline constexpr Ejection kHeavy{Casing::heavy, 1, 0, 0.03f, 16, 4, 2, 1.8f, 1.6f, 0.3f};
// A monster's shotgun: its pump a moment after.
inline constexpr Ejection kMonsterPump{Casing::hull, 1, 0.25f, 0.03f, 4, 2, 2, 1.4f, 1.6f, 0.3f};

// A held weapon's model's ejection (Quake's and Quake II's own held weapons by their files); null
// for a gun that throws none.
const Ejection* held_ejection(std::string_view model);
// One of our own held weapons', by its name (view/weapons.hpp); null for none.
const Ejection* own_ejection(std::string_view name);
// Quake: another player's gun by his figure's frame's name as it flashes (a shotgun's firing
// frames); a monster's by its model's file.
const Ejection* q1_player_ejection(std::string_view frame);
const Ejection* q1_monster_ejection(std::string_view model);
// A gun's flash value's (a player's or, `monster`, a monster's), answered by the game module whose
// effects carry flash values (client_module.hpp); null for none.
const Ejection* flash_ejection(int value, bool monster);

// How long a case lies once it is still, and the landings heard in one frame at most.
inline constexpr double kCaseLieS = 9;
inline constexpr int kCaseSoundsAFrame = 6;
// The shots' cases waiting at most.
inline constexpr uint32_t kCasesOwed = 96;

// A shot's cases waiting for their moment (a pump's) where the gun was.
struct DueCase {
  double due = 0;
  const Ejection* e = nullptr;
  double port[3] = {0, 0, 0};  // engine m
  double fwd[3] = {1, 0, 0}, up[3] = {0, 1, 0};
  bool held = false;  // the player's own: thrown from the hand's gun as it is then
};

// A case on its way out of a gun: what the engine flies (world_fx_shells.cpp's `fly_cases`).
struct ThrownCase {
  Casing casing = Casing::hull;
  ge::render::CasingThrow flight;
};
// A case flown this frame, for the cases' pass, which lights it where it comes to lie.
struct FlownCase {
  ge::render::CasingFlight flight;
  double born_s = 0;
};
// A landing whose moment is to come.
struct DueClink {
  double due = 0;
  double at[3] = {0, 0, 0};  // engine m
  float volume = 0;
  const char* name = nullptr;
};

// Everything the shells keep between frames.
struct Cases {
  std::vector<ThrownCase> thrown;  // since the last were flown
  std::vector<DueClink> clinks;
  std::vector<FlownCase> about;  // the cases still flying or lying, for the labs' counts and views
  std::vector<DueCase> due;
  std::unordered_map<int, double> fired;  // each shooter's last throw (a flash held for frames)
  std::size_t effects_seen = 0;           // of FxScene::effects (Quake II's flashes)
  const ge::brush::Map* map = nullptr;    // the map they fly in, its textures' classes below
  std::vector<uint8_t> texture_class;     // each texture's surface class (detail/surfaces.hpp)
  double carry[3] = {0, 0, 0};            // the player's own speed, engine m/s
  uint32_t seed = 0x5be11u;
};

// A case thrown now from `port` (engine m) of a gun pointing `fwd` with its top `up` (unit), at
// `carry` m/s more (the shooter's own speed): into `thrown`, flown by this frame's step.
void throw_case(Cases& c, const Ejection& e, const double port[3], const double fwd[3],
                const double up[3], const double carry[3], double now_s);

// A shot's cases owed: each at its moment (`e.delay_s`, then `e.gap_s` apart).
void owe_cases(Cases& c, const Ejection& e, const double port[3], const double fwd[3],
               const double up[3], bool held, double now_s);

// Where a gun at `at` (engine m) pointing `fwd` with its top `up` throws its cases from (its
// ejection port).
void case_port(const Ejection& e, const double at[3], const double fwd[3], const double up[3],
               double out[3]);

// The model angles (degrees: pitch, yaw, roll, as a vertex-animated model's) that turn its body
// axes as `turn` does in the engine's frame (models::rotation_of's inverse).
ge::shooter::Vec3f angles_of_turn(const ge::core::Quat& turn);

// The name the sounds are asked for one by (classicenhance's `casing_sound_name`), kept for the
// program's life as DemoSound::name asks.
const char* case_sound_name(Casing c, ge::detail::SurfaceClass on, int variant);

}  // namespace shooters_edge::client
