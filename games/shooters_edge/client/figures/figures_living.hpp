// THE FIGURES IN THE LIVING LIGHT (r_living): every player, monster, item and gib lit by the lamps
// it sees and shading the walls, the others and itself from them (render/morph_living.hpp). Each
// keeps its light between the frames: worked out again when it has moved, while a moving light
// reaches it, and now and then besides; carried smoothly toward what was worked out.
//
// ge:summary The window's figures in the living light: each one's lamps kept, carried and handed on
// ge:keywords r_living living-light figures body-light living_figure guests moving-lights blast
// ge:keywords rocket muzzle guest-slot held-weapon living_held living_at smoke-light
// ge:skill shooter bsp
// ge:test tests/shooters_edge_living_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include "bake/scene.hpp"
#include "bsp/app/bsp_draw.hpp"
#include "bsp/app/bsp_living.hpp"
#include "relight/body.hpp"
#include "render/morph.hpp"
#include "render/relight.hpp"
#include "viewmodel/light.hpp"

namespace shooters_edge::client {

// A light of the moment as the living light's guest: the same fall-off and brightness the modern
// look gives it (bsp.wgsl's modern_dynamic_light), its shadows as soft as a flame's size. Its
// colour is told in the display's values and turned into light: deeper than told, and a pure one
// eased (no flame is without blue). `as_grey`: the map's game shows a coloured light as bright as
// its brightest channel (Options::software_brightest).
ge::bake::Light guest_of(const ge::bsp::app::DynamicLight& light, double strength, bool as_grey);

// THE GUESTS IN THEIR SEATS: the brightest of the moment's lights at the eye, each kept at the
// number it had the frame before (the entity it rides on, or the nearest place), so what is lit by
// guest 3 stays lit by the same rocket. An empty seat is a light of no brightness.
struct GuestSeats {
  std::vector<ge::bake::Light> lights;
  std::vector<int> entity;  // whom each rides on, 0 none
};
void seat_guests(GuestSeats& seats, std::span<const ge::bsp::app::DynamicLight> lights,
                 double strength, bool as_grey, const double eye[3]);

struct FiguresLiving {
  struct Kept {
    ge::relight::BodyLight now, shown;
    // `shown` held to least_living_light, where it was asked for, and with the moment's lights
    // where they throw no shadow on it (`shadows` off)
    ge::relight::BodyLight lifted;
    float radius = 0;                // how far it reaches as a carrier of lights, m; 0: no figure
    ge::relight::BodyMemory memory;  // what `now` is made of, read anew a part at a time
    double at[3] = {0, 0, 0};
    double asked_s = -1;  // the clock when it was last asked for; under 0: never
    uint32_t frame = 0;   // the last frame that asked for it
    int32_t figure = -1;  // its number that frame
  };
  std::unordered_map<int, Kept> kept;  // by entity
  std::vector<ge::render::RelightFigure> figures;
  std::vector<float> feet;  // each one's lowest point, m (ground_shades.hpp)
  GuestSeats guests;
  uint32_t frame = 0;
  // This frame's, by begin_living_figures; null: the figures keep the old light.
  const ge::bsp::app::BspLiving* world = nullptr;
  double time_s = 0;
  // The figures throw shadows and stand in them. Off, none throws one, and what a moving light
  // gives a figure is given whole, whatever stands between them: a rocket behind a corner draws no
  // edge across a player, nor an item one on the floor (r_shadows_live 0). The map's own lamps
  // still leave them dark where a wall is in the way.
  bool shadows = true;
};

// A frame's figures begun in `world`'s light (null: none are lit by it), with their shadows or
// without (FiguresLiving::shadows).
void begin_living_figures(FiguresLiving& f, const ge::bsp::app::BspLiving* world, double time_s,
                          bool shadows = true);
// The figure that stands in the box `lo`..`hi` (engine metres): the number its draws carry
// (MorphDraw::figure), or -1 past the most a frame lights. An entity asked for twice in a frame is
// one figure. Its light is taken at `lit_at`, or in the middle of the box (null). `round_m`: how
// far from that middle it reaches, where the caller knows it (0: to the box's corners). `casts`
// false: it is lit and throws no shadow of its own, on itself neither. `shaded` false: no figure's
// shadow falls on it (render/relight.hpp's `shaded`), as on the gun before the viewer's own eyes.
int32_t living_figure(FiguresLiving& f, int entity, const float lo[3], const float hi[3],
                      const double* lit_at = nullptr, float round_m = 0, bool casts = true,
                      bool shaded = true);
// THE LEAST LIGHT OF A FIGURE asked for this frame (living_figure): what a side turned to
// +x -x +y -y +z -z shows by its game's own rule, in the frame's whites. Where the map's lamps
// leave it less on the whole, their light and the room's are raised alike, so it keeps its lit
// side, its colour and its shadows; what a side then still lacks comes from the room. The moment's
// lights come on top as they are.
void least_living_light(FiguresLiving& f, int entity, const float least[6][3]);
// THE MAP'S LIGHT AT A POINT (engine metres), as its faces show it there: what a face turned to
// `normal` takes, or (null) what smoke hanging there takes from all sides. In the frame's whites: a
// thing of colour c shows c times it. The moment's lights are the caller's.
void living_at(const ge::bsp::app::BspLiving& world, const double at[3], const double* normal,
               float light[3]);
// HOW BRIGHT THE MAP LOOKS from `eye` toward `dir` (a unit): what the wall met there shows, its
// colour in it, and the sky's own where that is met; 0 past `far` m. The moment's lights are left
// out. One ray and a few sums.
double living_seen(const ge::bsp::app::BspLiving& world, const double eye[3], const double dir[3],
                   double far);
// THE MOMENT'S LIGHTS ON SMOKE: adds to `light` (living_at's) what each of `guests` in sight gives
// a ball of smoke `ball_m` through at `at` (engine metres), so a gun's flash or a second blast
// lights what already hangs there. One nearer than `own_m` may be the smoke's own fire, which
// its shader has: it counts by `own_share`, 0 (left out) to 1.
void guests_on_smoke(const ge::bsp::app::BspLiving& world, std::span<const ge::bake::Light> guests,
                     const double at[3], double ball_m, double own_m, double own_share,
                     float light[3]);
// THE HELD WEAPON at `gun` (engine metres): the light all round it into `probe`, and the lamps it
// sees most of into `lamps`, each giving the gun what it gives a figure there. The moment's lights
// are the caller's. `kept` carries it between the frames; it stands for one world's.
void living_held(FiguresLiving::Kept& kept, const ge::bsp::app::BspLiving& world,
                 const double gun[3], double time_s, ge::viewmodel::Probe& probe,
                 std::vector<ge::viewmodel::PointLight>& lamps);
// The box of `pose` in `shape` (its frame nearest shown).
void pose_box(const ge::render::MorphModel& shape, const ge::render::MorphPose& pose, float lo[3],
              float hi[3]);

}  // namespace shooters_edge::client
