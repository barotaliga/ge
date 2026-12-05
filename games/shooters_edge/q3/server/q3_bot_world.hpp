// QUAKE III ARENA'S BOT LIBRARY'S VIEW OF THE WORLD: the entities the game hands it every frame
// and the map's own brush models, as the original bot library keeps them.
//
// - **Brush models**: every inline model's bounds, and what the map's entity text makes it: a plat,
//   a bobbing platform, a door or a static model (anything else, other). A turned model's box is
//   the cube its farthest corner sweeps.
// - **Entities**: each frame the game hands over every entity the bots should know (its kind,
//   place, box, model, ground, frame, event, powerups, weapon, animations); an entity handed nothing
//   is shut out of the areas. A frame begins by shutting out every entity not handed over in the
//   frame before, then marking all as not yet seen. An entity of a box keeps the box handed over;
//   one of a brush model takes the model's box. Its box is linked into the bot map's areas (grown
//   by a standing body) when it moves, its box changes or a brush model turns, and on the first
//   frame; the world itself is never linked.
// - **Asked**: the next entity seen this frame, where the mover of a model stands, the entity of a
//   model nearest a point (within 40 units across), and the area an entity is best reached in (the
//   first of its areas that is grounded or swum in, else its first area).
//
// ge:summary Quake III Arena's bot library's world: the game's entities each frame, brush models
// ge:keywords q3 botlib bot-entities entity-update brush-models plat bobbing mover-origin
// ge:keywords q3_bot_world_update q3_bot_models nearest-entity entity-area start-frame
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "brush/map.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_aas_move.hpp"
#include "shooters_edge/q3/server/q3_aas_sample.hpp"

namespace shooters_edge::server {

enum class Q3BotModelKind : uint8_t { other = 0, plat = 1, bob = 2, door = 3, still = 4 };
struct Q3BotModel {
  sh::Vec3f mins, maxs;  // the model's own bounds
  Q3BotModelKind kind = Q3BotModelKind::other;
};

// The brush models of `map`: bounds and kinds, by inline model number.
std::vector<Q3BotModel> q3_bot_models(const ge::brush::Map& map);
// The box of model `n` turned by `angles` (a turned model: the cube of its farthest corner).
void q3_bot_model_box(const std::vector<Q3BotModel>& models, int32_t n, sh::Vec3f angles,
                      sh::Vec3f& mins, sh::Vec3f& maxs);

// How an entity is solid to the bots: not, a trigger, its box, its brush model.
namespace q3bsolid {
inline constexpr int32_t kNot = 0, kTrigger = 1, kBox = 2, kModel = 3;
}  // namespace q3bsolid
// The entity kind of a mover.
inline constexpr int32_t kQ3BotMoverKind = 4;

// What the game hands over for one entity.
struct Q3BotEntityState {
  int32_t kind = 0, flags = 0;
  sh::Vec3f origin, angles, old_origin, mins, maxs;
  int32_t ground = 0, solid = 0, model = 0, model2 = 0, frame = 0, event = 0, event_parm = 0;
  int32_t powerups = 0, weapon = 0, legs = 0, torso = 0;
};
// What the library keeps of it.
struct Q3BotEntity {
  Q3BotEntityState state;
  bool seen = false;               // handed over this frame
  int32_t number = 0;              // its entity number
  float since = 0, at = 0;         // seconds between its last two hand-overs; the clock at the last
  sh::Vec3f before;                // where it stood before the last hand-over
};

struct Q3BotEntities {
  std::vector<Q3BotModel> models;     // by inline model number
  std::vector<Q3BotEntity> entities;  // by entity number
  int32_t frames = 0;                 // frames begun
};

// The entities over `models`, `count` of them, none seen yet.
Q3BotEntities q3_bot_entities(std::vector<Q3BotModel> models, int32_t count);
// Begins a frame: those not handed over in the frame before leave the areas, then none is seen.
void q3_bot_world_frame(Q3BotEntities& w, Q3AasLinks& links);
// Hands over entity `n` at clock `time` (`state` null: it leaves the areas). False when `n` is
// not an entity.
bool q3_bot_world_update(Q3BotEntities& w, const Q3Aas& aas, Q3AasLinks& links, int32_t n,
                         const Q3BotEntityState* state, float time);

// The next entity seen this frame after `n` (-1 to start), 0 when there is none.
int32_t q3_bot_next_entity(const Q3BotEntities& w, int32_t n);
// Where the mover drawn with model `model` stands: false when no mover has it.
bool q3_bot_mover_origin(const Q3BotEntities& w, int32_t model, sh::Vec3f& origin);
// The model entity `n` is drawn with (0: none).
int32_t q3_bot_entity_model(const Q3BotEntities& w, int32_t n);
// The entity drawn with `model` nearest `point`, within 40 units on x and on y (0: none).
int32_t q3_bot_nearest_entity(const Q3BotEntities& w, sh::Vec3f point, int32_t model);
// The area entity `n` is best reached in (0: none).
int32_t q3_bot_entity_area(const Q3Aas& aas, const Q3AasLinks& links, int32_t n);

}  // namespace shooters_edge::server
