// WHAT A FIRE BURNS ON THROWS ITS SHADOW: the stick of a torch, the bracket on the wall, the bowl
// of a brazier. Each is a figure of the living light (bsp_living.hpp) that stands before its own
// flame's lamp and no other, so its shadow falls from the flame as it stands this frame
// (`fire_sway`): it stirs with the flame and stands still where the flame does.
//
// A holder is the map's own small faces round a flame, found once a map, and the model a game
// stands under its flame, handed over when it is first drawn (`hold_fire`). It never moves. It is
// part of the level, not of what moves about in it: it throws its shadow where the figures may not.
//
// THE CONES. A figure casts through one cone from the lamp to the round about it. A stick hangs
// under its flame and one cone holds it; a bowl spreads out under its own, wider than a cone may
// be, so it is thrown through a few side by side, all of it through each.
//
// ge:summary A torch's stick and a brazier's bowl as casters before their own flame (r_living)
// ge:keywords fire-holder torch-stick bracket bowl brazier flame-shadow sway fire_holders
// ge:keywords find_fire_holders hold_fire stand_fire_holders shadow-cone r_living
// ge:skill bsp render
// ge:test tests/bsp_fire_holders_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "bsp/app/bsp_living.hpp"
#include "bsp/app/draw_data.hpp"
#include "bsp/app/living_shades.hpp"
#include "bsp/living.hpp"
#include "relight/body.hpp"
#include "render/relight.hpp"

namespace ge::bsp::app {

// One cone of a holder's shadow: the round it reaches to, m, and the holder's triangles.
struct HolderCone {
  uint32_t lamp = 0;
  float centre[3] = {0, 0, 0};
  float radius = 0;
  uint32_t first = 0, count = 0;  // corners, into FireHolders::corners
};

struct FireHolders {
  std::shared_ptr<const LivingLight> of;    // the light they were found in
  std::vector<std::array<float, 3>> stand;  // and BspLiving::stand as it was then
  std::vector<HolderCone> cones;            // a lamp's one after another
  std::vector<float> corners;               // engine metres, nine floats a triangle
  std::vector<uint8_t> model;               // by lamp: a game's model was handed over for it
  // This frame's.
  std::vector<relight::BodyLight> lights;  // each figure's: its own lamp alone
  std::vector<uint32_t> near;              // scratch: the cones in order from the eye
};

// How far from its flame a holder's faces lie at most, m: to a side, below and above it, and above
// it where they are a model's (a lantern's cage) and not a wall's brick.
inline constexpr double kHolderSide = 1.0, kHolderBelow = 1.3, kHolderAbove = 0.25,
                        kCageAbove = 1.0;
// The most cones a holder is thrown through, and the most a frame throws, the nearest first.
inline constexpr size_t kHolderCones = 7, kHoldersCast = 20;
// Past this from the eye a holder throws none, m: the still shadow of the map's light is left.
inline constexpr double kHolderFar = 30;

// The cones from a lamp at `lamp` whose flame strays `stray` m that hold `corners` (nine floats a
// triangle), appended to `out` with `first` and `count` theirs. None for one with nothing clear of
// the flame.
void holder_cones(uint32_t number, const double lamp[3], double stray,
                  std::span<const float> corners, uint32_t first, std::vector<HolderCone>& out);

// The map's own holders: the small faces round each flame, found once for each light `living` is
// given, and again when its flames stand elsewhere (r_bonfires), with no model handed over yet.
void find_fire_holders(FireHolders& h, const BspLiving& living, const Scene& scene);
// The lamp the flame of a model at `at` (engine metres) burns with, whose model has not been
// handed over: none, -1.
int32_t fire_without_model(const FireHolders& h, const BspLiving& living, const double at[3]);
// The model under lamp `lamp`'s flame, as triangles in the world.
void hold_fire(FireHolders& h, const BspLiving& living, const Scene& scene, uint32_t lamp,
               std::span<const float> corners);

// The holders near `eye` stood before their flames: their figures appended to `figures`, whose
// first is the light's figure `number`, and what each throws to `bodies`, with its triangles in
// `casters`. `h` stands until the frame's figures are read.
void stand_fire_holders(FireHolders& h, const BspLiving& living, const double eye[3],
                        uint32_t number, std::vector<render::RelightFigure>& figures,
                        std::vector<ShadeBody>& bodies, std::vector<float>& casters);

}  // namespace ge::bsp::app
