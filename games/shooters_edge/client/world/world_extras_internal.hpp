// The extras' own state (world_extras.hpp), shared by the files that step it.
//
// ge:summary WorldExtras: the modern look's passes and what they keep from frame to frame
// ge:keywords world-extras internal state splashes swims thrown acid
// ge:skill render shooter
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "bsp/app/bsp_flames.hpp"
#include "bsp/app/bsp_liquids.hpp"
#include "bsp/app/bsp_pools_living.hpp"
#include "bsp/app/bsp_views.hpp"
#include "bsp/app/water_figures.hpp"
#include "bsp/floor.hpp"
#include "render/flame.hpp"
#include "render/liquid.hpp"
#include "render/liquid_wade.hpp"
#include "render/underwater.hpp"
#include "render/water.hpp"
#include "shooter/footfalls.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/sound/acid_ear.hpp"
#include "shooters_edge/client/sound/lava_ear.hpp"
#include "shooters_edge/client/world/acid_things.hpp"
#include "shooters_edge/client/world/passing_flames.hpp"
#include "shooters_edge/client/world/world_extras.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "water/entry.hpp"
#include "water/wake.hpp"

namespace shooters_edge::client {

struct WorldExtras {
  const ge::bsp::app::Scene* scene = nullptr;
  const ge::classic::Switches* on = nullptr;
  const ge::bsp::app::AirCvars* air = nullptr;
  const shooters_edge::look::Stops* stops = nullptr;
  bool flames_drawn = true;    // r_drawflame
  int mirrors = 1;             // r_mirrors: 2 the level alone
  int clear = 1;               // r_water_clear: 0 no water seen through, 2 those a map paints so
  bool window = true;          // r_water_under: the room over the water seen from under it
  double room_until = -1e300;  // extras_want_room: the cube kept until then (s)
  ge::bsp::app::LiquidRows rows;
  double water_lit = 1;  // the game's (GameProfile::water_lit)
  ge::bsp::app::LiquidWorld world;
  ge::bsp::app::LivingPools living;  // the living light on them (r_living)
  // Each water body's top and underside as the map has them (surface_of), made when first asked.
  std::vector<std::array<std::optional<ge::bsp::app::PoolSurface>, 2>> surfaces;
  ge::render::Water water;
  ge::render::Underwater under;  // the view from under the water's level
  double motes = 0;              // the pool look's own specks, before r_water_specks
  double warp = 0;               // the pool look's own wobble, before r_waterwarp
  double waterline = 0;          // its lens plate at the surface (m)
  // The map drawn again for the water, a set for each level of it with pictures of its own
  // (render/water_views.hpp): its mirror, the view up; and what the water was last handed of them.
  std::array<ge::bsp::app::BspViews, ge::render::kWaterViewSets> views;
  std::array<ge::render::WaterViews, ge::render::kWaterViewSets> handed;
  // The models and the fires in those mirrors (world_extras_mirror.cpp).
  ge::bsp::app::WaterFigures figures;
  std::array<ge::render::Flames, ge::render::kWaterViewSets> mirror_flames;
  std::array<WGPUTextureView, ge::render::kWaterViewSets> mirror_flames_over{};  // their depth
  const ge::bsp::app::BspDraw* bsp = nullptr;  // this frame's (prepare_extras), for the views' pass
  double wind = -1, from = 0;                  // the air the waves were last laid under (m/s, rad)
  double pace = ge::bsp::app::kPoolPace;  // the pace the pools were last staged at (r_water_speed)
  uint32_t height = 1;                    // the targets' rows
  ge::render::Liquids liquids;
  ge::render::LiquidWading wading;  // the players' tracks through the lava and the slime (r_wade)
  std::vector<ge::render::LiquidWader> waders;  // this frame's
  std::vector<ge::render::LiquidWader> waded;   // the frame before's, at `waded_t`
  double waded_t = -1e300;
  struct Splash {
    int body = 0;
    double at[3] = {0, 0, 0};
    uint32_t seed = 0;
    double strength = 1;
  };
  std::vector<Splash> splashes;  // this frame's, thrown by extras_births
  // The figures last seen by the water (swim_extras): where, whether their feet were in it, and
  // the trail of rings their strokes leave.
  struct Swim {
    int entity = 0;
    double c[3] = {0, 0, 0};  // the box's centre, m
    double t = 0;             // s: when
    bool wet = false;         // its lowest point under a water body's level
    bool seen = false;
    double still = -1e300;    // s: the last ring treading water set off
    double through = -1e300;  // s: when it last fell through the surface, or leapt out
    ge::water::Strokes strokes;
  };
  std::vector<Swim> swims;
  // Everyone's feet by the water, and which came down this frame (step_extras).
  ge::shooter::Footfalls steps;
  std::optional<ge::bsp::FloorFinder> floor;  // under their soles; made when first asked
  std::vector<ge::shooter::Footfall> landed;
  // The water bodies a round set a ring off on this frame (slot, world index): their rings sent
  // to the draw as the frame is prepared.
  std::vector<std::pair<int, int>> rung;
  std::vector<ge::bsp::app::Kind> liquid_kinds;  // each liquid slot's: kLava or kSlime
  std::vector<uint8_t> liquid_moves;             // 1 for a slot's pool that a map raises or drains
  // Each liquid slot's surface and the air over it, whose rooms the eye must see for the slot to be
  // drawn (hide_unseen_liquids); no leaves for a pool that moves, which is always drawn.
  std::vector<ge::bsp::app::PoolSurface> liquid_airs;
  std::vector<uint8_t> liquids_hidden;  // the slots hidden before that, 1 or 0
  double own_light = 1;  // the gain the liquids' own light stands staged at (own_light_gain)
  ge::render::Flames flames;
  std::vector<ge::render::Flame> fires;
  std::vector<ge::render::Flame> mark_fires;  // this frame's hot marks' (burn_extras)
  ge::bsp::app::FireLook fire_look;           // this frame's: bonfires or not, the wind
  PassingFlames passing;                      // what goes by the map's fires (bend_extras)
  bool bends = false;                         // and whether they bend by it
  double sparks_t = -1;  // the time the last sparks were thrown to (< 0: none yet)
  std::vector<ge::render::LiquidStir> stirs;  // this frame's (stir_extras)
  // The things in the slime (acid_extras) and its sound (hear_extras).
  double eye[3] = {0, 0, 0};    // this frame's (dress_extras)
  std::vector<AcidPool> pools;  // this frame's slimes
  AcidWatch acid;
  AcidEars ears;
  std::vector<AcidPool> lavas;  // this frame's lavas, what is in them, their sound (hear_extras)
  AcidWatch molten;
  LavaEars lava_ears;
  double heard_t = -1e300;  // the frame acid_extras last ran for
};

// `ring` on its body and on every water body of the same surface near it (the world's index for its
// rings, the slot for its draw), so it runs on across the pool's seams (world_extras.cpp).
void ring_across(WorldExtras& x, const ge::water::Ring& ring);
// The drawn water body (world index) whose box holds (`px`, `pz`) and whose level lies between `lo`
// and `hi` (m, a figure's feet and head, a little past both), the nearest the middle; -1 none.
int water_round(const WorldExtras& x, double px, double pz, double lo, double hi);
// This frame's slimes and lavas as the renderer draws them, into `x.pools` and `x.lavas`
// (world_extras_acid.cpp).
void find_pools(WorldExtras& x);
// The mirrors' passes and buffers, after the flames' own; then each frame's, after the views and
// the fires; then drawn, after the views (world_extras_mirror.cpp).
void create_mirrored(ge::gpu::Device& d, ge::gpu::PipelineSet& pipelines, WorldExtras& x,
                     const wgpu::BindGroupLayout& frame, const ge::render::Sky& sky);
void prepare_mirrored(ge::gpu::Device& d, WorldExtras& x, const ge::render::FrameView& view,
                      const ge::render::FrameUniforms& uniforms);
void encode_mirrored(const WorldExtras& x, const WorldModels& models,
                     const ge::gpu::PipelineSet& pipelines, ge::render::FrameRecorder& rec,
                     wgpu::CommandEncoder& encoder);

}  // namespace shooters_edge::client
