// THE BOT LIBRARY'S VIEW OF THE WORLD: the entities the game hands it every frame
// and the map's own brush models, as this generation's bot library keeps them.
//
// - **Brush models**: every inline model's bounds, and what the map's entity text makes it: a plat,
//   a bobbing platform, a door or a static model (anything else, other). A turned model's box is
//   the cube its farthest corner sweeps.
// - **Entities**: each frame the game hands over every entity the bots should know (its kind,
//   place, box, model, ground, frame, event, powerups, weapon, animations); an entity handed
//   nothing is shut out of the areas. A frame begins by shutting out every entity not handed over
//   in the frame before, then marking all as not yet seen. An entity of a box keeps the box handed
//   over; one of a brush model takes the model's box. Its box is linked into the bot map's areas
//   (grown by a standing body) when it moves, its box changes or a brush model turns, and on the
//   first frame; the world itself is never linked.
// - **Asked**: the next entity seen this frame, where the mover of a model stands, the entity of a
//   model nearest a point (within 40 units across), and the area an entity is best reached in (the
//   first of its areas that is grounded or swum in, else its first area).
//
// ge:summary The bot library's world: the game's entities each frame, brush models
// ge:keywords botlib bot-entities entity-update brush-models plat bobbing mover-origin
// ge:keywords bot_world_update bot_models nearest-entity entity-area start-frame
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "brush/map.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_detours.hpp"
#include "gen3/aas_move.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/aas_sample.hpp"
#include "shooter/vec.hpp"

namespace ge::gen3 {

enum class BotModelKind : uint8_t { other = 0, plat = 1, bob = 2, door = 3, still = 4 };
struct BotModel {
  sh::Vec3f mins, maxs;  // the model's own bounds
  BotModelKind kind = BotModelKind::other;
};

// The brush models of `map`: bounds and kinds, by inline model number.
std::vector<BotModel> bot_models(const ge::brush::Map& map);
// The box of model `n` turned by `angles` (a turned model: the cube of its farthest corner).
void bot_model_box(const std::vector<BotModel>& models, int32_t n, sh::Vec3f angles,
                   sh::Vec3f& mins, sh::Vec3f& maxs);

// How an entity is solid to the bots: not, a trigger, its box, its brush model.
namespace botsolid {
inline constexpr int32_t kNot = 0, kTrigger = 1, kBox = 2, kModel = 3;
}  // namespace botsolid
// The entity kind of a mover.
inline constexpr int32_t kBotMoverKind = 4;

// What the game hands over for one entity.
struct BotEntityState {
  int32_t kind = 0, flags = 0;
  sh::Vec3f origin, angles, old_origin, mins, maxs;
  int32_t ground = 0, solid = 0, model = 0, model2 = 0, frame = 0, event = 0, event_parm = 0;
  int32_t powerups = 0, weapon = 0, legs = 0, torso = 0;
};
// What the library keeps of it.
struct BotEntity {
  BotEntityState state;
  bool seen = false;        // handed over this frame
  int32_t number = 0;       // its entity number
  float since = 0, at = 0;  // seconds between its last two hand-overs; the clock at the last
  sh::Vec3f before;         // where it stood before the last hand-over
};

struct BotEntities {
  std::vector<BotModel> models;     // by inline model number
  std::vector<BotEntity> entities;  // by entity number
  int32_t frames = 0;               // frames begun
};

// The entities over `models`, `count` of them, none seen yet.
BotEntities bot_entities(std::vector<BotModel> models, int32_t count);
// Begins a frame: those not handed over in the frame before leave the areas, then none is seen.
void bot_world_frame(BotEntities& w, AasLinks& links);
// Hands over entity `n` at clock `time` (`state` null: it leaves the areas). False when `n` is
// not an entity.
bool bot_world_update(BotEntities& w, const Aas& aas, AasLinks& links, int32_t n,
                      const BotEntityState* state, float time);

// The next entity seen this frame after `n` (-1 to start), 0 when there is none.
int32_t bot_next_entity(const BotEntities& w, int32_t n);
// Where the mover drawn with model `model` stands: false when no mover has it.
bool bot_mover_origin(const BotEntities& w, int32_t model, sh::Vec3f& origin);
// The model entity `n` is drawn with (0: none).
int32_t bot_entity_model(const BotEntities& w, int32_t n);
// The entity drawn with `model` nearest `point`, within 40 units on x and on y (0: none).
int32_t bot_nearest_entity(const BotEntities& w, sh::Vec3f point, int32_t model);
// The area entity `n` is best reached in (0: none).
int32_t bot_entity_area(const Aas& aas, const AasLinks& links, int32_t n);

}  // namespace ge::gen3
