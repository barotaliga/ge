// QUAKE III ARENA'S BOT MOVES FORESEEN (q3_aas.hpp, q3_aas_sample.hpp): how the original bots
// guess where a body ends up a few frames ahead, and the small tests their moving asks.
//
// - **The foresight**: a body moved frame by frame at a fixed frame time, with the bots' own
//   simple physics (gravity at the start of a frame, friction, acceleration towards the wished
//   move, a crouch when it asks down hard, a jump when it asks up, steps up to the step height,
//   slides along what it hits) through the bot map's areas, stopped early by any event asked for:
//   ground hit or left, a liquid entered, a hard landing, a gap ahead, a jump pad, teleporter or
//   cluster portal touched, an area entered, a box hit. The physics are the bots' own numbers
//   (`Q3AasPhysics`), not the game's player move; the original's quirks are kept where they shape
//   choices (on the ground the water friction is used, in water the ground friction).
// - **The small tests**: on the ground, against a ladder, swimming, where a jump's run-up starts,
//   the upward speed a rocket jump gives, the run speed a jump needs, a point dropped to the floor.
//
// ge:summary Quake III Arena's bot moves foreseen: the frame-by-frame foresight and its stop events
// ge:keywords q3 aas bot-move predict-movement stop-events on-ground against-ladder rocket-jump
// ge:keywords q3_aas_predict q3_aas_on_ground jump-speed bot-physics
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/q3/defs/q3_state.hpp"
#include "shooters_edge/q3/server/q3_aas_sample.hpp"
#include "shooters_edge/q3/server/q3_bot_settings.hpp"

namespace shooters_edge::server {

// The bots' own movement numbers, each one of the bot library's settings
// (`q3_aas_physics_from`).
struct Q3AasPhysics {
  float friction = 0, stop_speed = 0, gravity = 0, water_friction = 0, water_gravity = 0;
  float max_velocity = 0, max_walk = 0, max_crouch = 0, max_swim = 0;
  float walk_accel = 0, air_accel = 0, swim_accel = 0;
  float max_step = 0, max_steepness = 0, max_water_jump = 0, max_barrier = 0;
  float jump_speed = 0;
};
// The movement numbers the settings hold (`phys_` names).
Q3AasPhysics q3_aas_physics_from(const Q3BotSettings& settings);

// The entity number of the world itself, and of no entity at all.
inline constexpr int32_t kQ3AasWorldEntity = ge::classic::kQ3EntityWorld,
                         kQ3AasNoEntity = ge::classic::kQ3EntityNone;
// What the world answers the bots: a point's contents, and a box's line through its solids.
struct Q3AasWorldHit {
  bool start_solid = false, all_solid = false;
  float fraction = 1;
  sh::Vec3f end;
  int32_t entity = kQ3AasNoEntity;  // the entity hit, the world, or none
};
struct Q3AasWorld {
  void* context = nullptr;
  int32_t (*contents)(void* context, sh::Vec3f point) = nullptr;
  // `mins`/`maxs` both zero: a point's line. `pass`: the entity the line ignores.
  void (*trace)(void* context, sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f to,
                int32_t pass, int32_t mask, Q3AasWorldHit& hit) = nullptr;
};

// The events that stop a foresight (bits).
namespace q3se {
inline constexpr int32_t kHitGround = 1, kLeaveGround = 2, kEnterWater = 4, kEnterSlime = 8,
                         kEnterLava = 16, kHardLanding = 32, kGap = 64, kJumpPad = 128,
                         kTeleporter = 256, kEnterArea = 512, kGroundInArea = 1024, kHitBox = 2048,
                         kClusterPortal = 4096;
}  // namespace q3se

// What a foresight asks.
struct Q3AasMoveAsk {
  int32_t entity = -1;  // the body's own entity, which the lines pass through
  sh::Vec3f origin, velocity;
  int32_t presence = kQ3AasPresenceStand;
  bool on_ground = true;
  sh::Vec3f wish;           // the move asked: x, y a direction and speed, z up (jump) or down
  int32_t wish_frames = 1;  // frames the move is asked for
  int32_t frames = 1;       // frames foreseen at most
  float frame_time = 0.1f;
  int32_t stop = 0;              // q3se bits
  int32_t stop_area = 0;         // for kEnterArea and kGroundInArea
  sh::Vec3f box_mins, box_maxs;  // for kHitBox
};

struct Q3AasMove {
  sh::Vec3f end, velocity;
  int32_t end_area = 0, end_contents = 0;
  int32_t stopped_by = 0;  // the q3se bits that stopped it, 0 when it ran its frames
  int32_t presence = 0;
  float time = 0;
  int32_t frames = 0;
  Q3AasHit hit;  // the last line's stop
};

// Foresees a body's move; false when it got stuck sliding (more than 20 slides in a frame).
bool q3_aas_predict(const Q3Aas& aas, const Q3AasLinks* links, const Q3AasWorld& world,
                    const Q3AasPhysics& physics, const Q3AasMoveAsk& ask, Q3AasMove& out);

bool q3_aas_on_ground(const Q3Aas& aas, const Q3AasLinks* links, const Q3AasPhysics& physics,
                      sh::Vec3f origin, int32_t presence, int32_t pass);
bool q3_aas_against_ladder(const Q3Aas& aas, sh::Vec3f origin);
bool q3_aas_swimming(const Q3AasWorld& world, sh::Vec3f origin);
// Where the run-up of a jumping way starts: up to 0.2 s back from its start, not into a liquid.
sh::Vec3f q3_aas_jump_run_start(const Q3Aas& aas, const Q3AasWorld& world,
                                const Q3AasPhysics& physics, const Q3AasWay& way);
// The upward speed a weapon jump at `origin` gives with a blast of `radius_damage`.
float q3_aas_weapon_jump_speed(const Q3AasWorld& world, const Q3AasPhysics& physics,
                               sh::Vec3f origin, float radius_damage);
// The run speed a jump at upward speed `up` needs from `from` to land at `to`; false (and the
// most speed) when it is too high or too far.
bool q3_aas_jump_run_speed(const Q3AasPhysics& physics, float up, sh::Vec3f from, sh::Vec3f to,
                           float& speed);
// Drops `origin` (with the box) up to 100 units to the floor; false when it starts in solid.
bool q3_aas_drop_to_floor(const Q3AasWorld& world, sh::Vec3f& origin, sh::Vec3f mins,
                          sh::Vec3f maxs);

}  // namespace shooters_edge::server
