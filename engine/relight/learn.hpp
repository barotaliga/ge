// WHAT A MAP'S OWN LIGHTMAP SAYS ITS LAMPS GIVE. A map names its lamps, but how bright each one is
// was the map compiler's to say: by its falling-off, its panels' areas, its sky. The lightmap holds
// the answer summed. Taken apart over every tile a lamp reaches, it gives back each lamp's own
// colour and strength and how far it carries (a long panel named by one lamp falls off slower than
// a bulb), and the sky's light; from then on the lamps decide.
//
// LAMPS THAT ARE ONE. A glowing thing of many small faces, as a lampshade or an oil lamp, is named
// as a lamp a face: two dozen in one spot, that light the same walls. No lightmap tells them apart:
// the fit would give one of them everything, or one the blue and its neighbour the yellow. They are
// kin: learnt as one lamp, with one colour and one falling-off, each giving its said share of it.
//
// ge:summary Each lamp's colour and reach and the sky's light, worked out of a map's lightmap
// ge:keywords relight learn lamps lightmap inverse least-squares calibrate strength colour sky
// ge:keywords falling-off
// ge:skill render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <span>
#include <vector>

#include "bake/scene.hpp"

namespace ge::relight {

struct LearnTile {
  struct Lit {
    uint32_t lamp;
    float light;  // the mean light it gives here, per unit of its colour
    float dist;   // m
  };
  std::vector<Lit> lamps;       // the lamps it sees
  float sky = 0;                // the share of its view that is open sky
  float area = 0;               // cells
  std::array<float, 3> want{};  // the lightmap's light, mean
  std::array<float, 3> rest{};  // what neither lamps nor the open sky gives
};

struct LearntLamp {
  std::array<double, 3> colour{};
  double core = 0, reach = 0;
};

// The lamps that are learnt as one.
struct Kin {
  std::vector<uint32_t> of;   // each lamp's kin
  std::vector<double> share;  // what each gives of its kin's colour: as it was said to, 1 the most
  size_t count = 0;
};

// Lamps of one kind and one said hue, none farther than a lampshade's width from the first of them.
// A sun is its own.
Kin find_kin(std::span<const bake::Light> lights);

struct Learnt {
  std::vector<LearntLamp> lamps;
  std::array<double, 3> sky{};
};

// Lamp `i` as it was learnt, put on `l`; one past the learnt ones is let be.
void learnt_lamp(const Learnt& learnt, size_t i, bake::Light& l);

// Moves the colours of `at` to those that come nearest `want` over all tiles, no light below zero;
// an error counts for more in the dark, as the eye weighs it, but not so much that no lamp dares to
// shine. `hold`: how hard a lamp keeps to `from`, 0..1: what one that few tiles see, or that always
// shines beside another, is decided by. `stop` set: it leaves off halfway (relight/crew.hpp).
void learn_lamps(const std::vector<LearnTile>& tiles, const Kin& kin, const Learnt& from,
                 double hold, Learnt& at, const std::atomic<bool>* stop = nullptr);

// Gives each lamp of `at` the near limit and the reach that, with the colour that suits them, come
// nearest what the other lamps leave over. The tiles hold its light as `lights` has it.
void learn_falling(const std::vector<LearnTile>& tiles, const Kin& kin,
                   std::span<const bake::Light> lights, double hold, Learnt& at,
                   const std::atomic<bool>* stop = nullptr);

// Puts lamps that no tile the lightmap covers sees, nor any of their kin, back to what `said` has
// them give. Their shape was learnt from a tile they no longer reach, or that they reached at the
// very end of their light, where any colour however great explains what little is there.
void forget_unseen(const std::vector<LearnTile>& tiles, const Kin& kin, const Learnt& said,
                   Learnt& at);

// Widens each lamp's near limit until it lights even its nearest tile not much brighter than the
// brightest it reaches: a lightmap stops at white, and what it cut off right under a lamp is not to
// come back. A tile the lightmap does not cover (a lamp's own post) may be 8 times as bright
// at its middle: enough for a lamp's glass, and no white glare off a strength learnt from a wall
// far away. A lamp that hangs far from everything keeps its own.
void dim_near(const std::vector<LearnTile>& tiles, Learnt& at);

}  // namespace ge::relight
