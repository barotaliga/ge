// WHAT IS IN THE SLIME: a game's drawn things told to the acid (engine/water/contacts.hpp), frame
// after frame, whatever game or recording they come from. The engine's slime boils, foams, spits
// and hisses at what is in its list; this is what fills the list.
//
//   figures (figure_box.hpp) + strikes -> watch_acid -> contacts, and what goes through the surface
//
// - EVERY THING HAS A NUMBER the acid knows it by (`acid_id`): a player's is the number the wading
//   gives him (render/liquid_wade.hpp), so he is one contact, any other thing's is its own.
// - WHAT GOES IN hits the surface as hard as it moves and is big (`AcidEntry`: a crater and a
//   crown of drops); what lies in it goes on being eaten.
// - A RESIDENT is a thing first seen already in it: an item the map lies in a pool, a body in a
//   room just come into view, everything after a jump in a recording. It never went in, so it
//   makes no splash. A thing that turns up in it right before the eye did (a pack dropped by a
//   player killed there), unless it lies where another lay the frame before (a body handed to
//   another entity), which it then goes on from.
// - A STRIKE is a shot or a blast: a line that goes in where it crosses the surface, a bolt held
//   on it, a blast near it.
//
// ge:summary Corpses, gibs, items, shots and blasts in a slime told to the acid, by number
// ge:keywords acid slime contact corpse gib item weapon shot blast rocket rail lightning strike
// ge:keywords watch_acid acid_id liquid_strike acid_entry resident matter_of_model limp-body
// ge:skill shooter water
// ge:test tests/shooters_edge_acid_things_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "shooters_edge/client/figures/figure_box.hpp"
#include "water/contacts.hpp"

namespace shooters_edge::client {

// How far from the eye a thing in a slime is still told, m (the acid's field is 19 m across).
inline constexpr double kAcidReachM = 15;

// What the model of file `path` is made of, by its name in the classic packs: weapons, ammunition,
// armour, keys and shells metal, rubble stone, bolts energy, bodies and their pieces flesh. None:
// a picture of something that touches nothing (smoke, a flash).
std::optional<ge::water::Matter> matter_of_model(std::string_view path);

// A body of slime drawn this frame (world m).
struct AcidPool {
  int body = -1;                  // its index in the renderer's liquids
  float box[4] = {0, 0, 0, 0};    // x0, z0, x1, z1
  double level = 0, floor = -10;  // its surface, its lowest
  // A pool the map raises or drains: the map's cells do not hold it, its box is all of it.
  bool moves = false;
};

// The map as the watch asks it (world m).
struct AcidMap {
  const void* ctx = nullptr;
  // Whether `at` is in the slime or in what holds it (not in the air).
  bool (*wet)(const void* ctx, const double at[3]) = nullptr;
  // Whether nothing solid is between `from` and `to` (null: never asked).
  bool (*clear)(const void* ctx, const double from[3], const double to[3]) = nullptr;
};

// A shot or a blast (world m).
struct LiquidStrike {
  double from[3] = {0, 0, 0}, to[3] = {0, 0, 0};  // its line; a blast's middle in `to`
  ge::water::Matter matter = ge::water::Matter::metal;
  double push = 0.1;     // how hard it hits the surface, 1 a body jumping in
  double radius = 0.05;  // m: where it goes in; a blast's boil
  bool blast = false;
  uint64_t held = 0;  // a bolt held on: its shooter's number, the same every frame (0: a shot)
  uint64_t key = 0;   // a shot's own (`strike_key`): the same one told again counts once
};
// A strike's key off when it was fired and where (never 0).
uint64_t strike_key(double t, const double at[3], uint64_t salt = 0);

// A thing through the surface: a crater (`out`: a heave) and a crown of drops as hard as it hit.
struct AcidEntry {
  int body = -1;
  double at[3] = {0, 0, 0};
  double strength = 0;  // 1 a body jumping in
  bool out = false;
  bool wades = false;  // a player: the wading marks the surface under him
  ge::water::Matter matter = ge::water::Matter::flesh;
  uint64_t id = 0;  // the thing's (acid_id); 0 a shot's
  uint32_t seed = 0;
};

struct AcidWatch {
  struct Track {
    uint64_t id = 0;
    double at[3] = {0, 0, 0};  // its lowest point
    double v[3] = {0, 0, 0};
    double soaked = 0;
    int body = -1;
    ge::water::Matter matter = ge::water::Matter::flesh;
  };
  struct Told {
    uint64_t key = 0;
    double t = 0;
  };
  double t = -1e300;
  std::vector<Track> tracks;
  std::vector<Told> told;  // the strikes of the last moments
  // This frame's, filled by watch_acid.
  std::vector<ge::water::Contact> contacts;
  std::vector<AcidEntry> entries;
};

// The number of piece `part` of the thing drawn as `entity`.
uint64_t acid_id(int entity, int part);

// One frame at `t_s`: `figures` (those by a slime, by figure_box.hpp) and `strikes` against
// `pools`, seen from `eye`, into `w.contacts` and `w.entries`. The same `t_s` again (a paused game)
// leaves both empty.
void watch_acid(AcidWatch& w, std::span<const AcidPool> pools, const AcidMap& map,
                std::span<const FigureBox> figures, std::span<const LiquidStrike> strikes,
                const double eye[3], double t_s);

}  // namespace shooters_edge::client
