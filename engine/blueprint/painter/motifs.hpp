// THE MOTIFS: the things the painter knows how to put on a surface, from a rivet to a wall.
//
// ge:summary The painter's things: rivets, plates, vents, pipes, masonry, planks, carvings, signs
// ge:keywords motif rivet plate vent pipe panel masonry brick plank nugget carving rune cable
// ge:keywords machinery electronics painter synthetic
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#pragma once

#include "blueprint/painter/coats.hpp"

namespace ge::blueprint::painter {

struct Scene {
  Dice d;
  Mood mood;
  Easel e;
  bool on_grid = false;  // drawn by hand a texel at a time: edges lie on the texels

  explicit Scene(uint32_t seed);
  float snap(float v) const;
  Rect snap(Rect r) const;
};

inline constexpr Rect kTile{0, 0, kTexels, kTexels};

void rivet(Scene& s, float x, float y, float r, const Coat* coat);
void rivet_frame(Scene& s, const Rect& r);
void plate(Scene& s, const Rect& r, const Coat* coat);
void vent(Scene& s, const Rect& r);
void grille(Scene& s, const Rect& r);
void pipes(Scene& s, const Rect& r);
void screen(Scene& s, const Rect& r);
void lamp(Scene& s, const Rect& r);
void disc(Scene& s, const Rect& r);
void letters(Scene& s, const Rect& r, bool carved);
void emblem(Scene& s, const Rect& r, bool carved);
void stripes(Scene& s, const Rect& r);
void cables(Scene& s, int count, float thick);
// The same, their numbers drawn from the scene's dice in the order written.
void some_letters(Scene& s, const Rect& r, float most_high, float carved);
void some_cables(Scene& s, int fewest, int most, float thin, float thick);
void clutter(Scene& s, const Rect& r, int count);
void panels(Scene& s, const Rect& r, int depth);
void masonry(Scene& s);
void planks(Scene& s);
void nuggets(Scene& s);
void rock(Scene& s);
void carving(Scene& s, const Rect& r, const Coat& c);
void scales(Scene& s);
void crosshatch(Scene& s);
void dents(Scene& s, int count);
void cracks(Scene& s);
void machine(Scene& s);
void electronics(Scene& s, const Rect& r);
void stains(Scene& s);

}  // namespace ge::blueprint::painter
