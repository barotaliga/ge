// The bot library's view of the world (bot_world.hpp): the brush models off the
// map, and the entities the game hands over each frame, linked into the bot map's areas.
//
// ge:summary The bot library's world: brush models, entities handed over, links
// ge:keywords botlib bot-entities brush-models entity-links mover-origin
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "gen3/bot_world.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

namespace ge::gen3 {
namespace {

bool same(sh::Vec3f a, sh::Vec3f b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

BotModelKind kind_named(const std::string& classname) {
  struct Row {
    const char* name;
    BotModelKind kind;
  };
  static constexpr Row kRows[] = {{"func_bobbing", BotModelKind::bob},
                                  {"func_plat", BotModelKind::plat},
                                  {"func_train", BotModelKind::bob},
                                  {"func_door", BotModelKind::door},
                                  {"func_static", BotModelKind::still}};
  for (const Row& r : kRows) {
    const std::string_view name = r.name;
    if (name.size() != classname.size()) continue;
    bool match = true;
    for (size_t i = 0; match && i < name.size(); ++i) {
      const char c = classname[i];
      match = (c >= 'A' && c <= 'Z' ? static_cast<char>(c | 0x20) : c) == name[i];
    }
    if (match) return r.kind;
  }
  return BotModelKind::other;
}

BotEntity* entity_at(BotEntities& w, int32_t n) {
  return n >= 0 && static_cast<size_t>(n) < w.entities.size() ? &w.entities[static_cast<size_t>(n)]
                                                              : nullptr;
}

}  // namespace

std::vector<BotModel> bot_models(const ge::brush::Map& map) {
  std::vector<BotModel> models(map.models.size());
  for (size_t i = 0; i < map.models.size(); ++i) {
    const ge::brush::Model& m = map.models[i];
    models[i].mins = {m.mins[0], m.mins[1], m.mins[2]};
    models[i].maxs = {m.maxs[0], m.maxs[1], m.maxs[2]};
  }
  for (const ge::brush::Entity& e : map.entities) {
    const std::string& model = e.get("model");
    if (model.size() < 2 || model[0] != '*') continue;
    const long n = std::strtol(model.c_str() + 1, nullptr, 10);
    if (n < 0 || static_cast<size_t>(n) >= models.size()) continue;
    models[static_cast<size_t>(n)].kind = kind_named(e.get("classname"));
  }
  return models;
}

void bot_model_box(const std::vector<BotModel>& models, int32_t n, sh::Vec3f angles,
                   sh::Vec3f& mins, sh::Vec3f& maxs) {
  mins = maxs = {};
  if (n < 0 || static_cast<size_t>(n) >= models.size()) return;
  const BotModel& m = models[static_cast<size_t>(n)];
  mins = m.mins;
  maxs = m.maxs;
  if (angles.x == 0 && angles.y == 0 && angles.z == 0) return;
  sh::Vec3f far;
  for (int i = 0; i < 3; ++i) far[i] = std::max(std::fabs(m.mins[i]), std::fabs(m.maxs[i]));
  const float r = std::sqrt(far.x * far.x + far.y * far.y + far.z * far.z);
  mins = {-r, -r, -r};
  maxs = {r, r, r};
}

BotEntities bot_entities(std::vector<BotModel> models, int32_t count) {
  BotEntities w;
  w.models = std::move(models);
  w.entities.resize(static_cast<size_t>(std::max(count, 0)));
  for (size_t i = 0; i < w.entities.size(); ++i) w.entities[i].number = static_cast<int32_t>(i);
  return w;
}

void bot_world_frame(BotEntities& w, AasLinks& links) {
  for (BotEntity& e : w.entities) {
    if (!e.seen) aas_unlink(links, e.number);
    e.seen = false;
  }
  ++w.frames;
}

bool bot_world_update(BotEntities& w, const Aas& aas, AasLinks& links, int32_t n,
                      const BotEntityState* state, float time) {
  BotEntity* e = entity_at(w, n);
  if (e == nullptr) return false;
  if (state == nullptr) {
    aas_unlink(links, n);
    return true;
  }
  BotEntityState& was = e->state;
  // What moves it in the areas, judged against what it was.
  bool moved = w.frames == 1 || !same(state->origin, was.origin);
  if (state->solid == botsolid::kModel) moved = moved || !same(state->angles, was.angles);
  if (state->solid == botsolid::kBox)
    moved = moved || !same(state->mins, was.mins) || !same(state->maxs, was.maxs);
  e->since = time - e->at;
  e->at = time;
  e->before = was.origin;
  const sh::Vec3f box_mins = was.mins, box_maxs = was.maxs;
  was = *state;
  if (state->solid == botsolid::kModel) {
    bot_model_box(w.models, state->model, state->angles, was.mins, was.maxs);
  } else if (state->solid != botsolid::kBox) {
    was.mins = box_mins;
    was.maxs = box_maxs;
  }
  e->seen = true;
  if (moved && n != kAasWorldEntity)
    aas_link_body(aas, links, n, was.origin + was.mins, was.origin + was.maxs, kAasPresenceStand);
  return true;
}

int32_t bot_next_entity(const BotEntities& w, int32_t n) {
  for (size_t i = static_cast<size_t>(std::max(n + 1, 0)); i < w.entities.size(); ++i)
    if (w.entities[i].seen) return static_cast<int32_t>(i);
  return 0;
}

bool bot_mover_origin(const BotEntities& w, int32_t model, sh::Vec3f& origin) {
  const auto mover = std::find_if(w.entities.begin(), w.entities.end(), [&](const BotEntity& e) {
    return e.state.kind == kBotMoverKind && e.state.model == model;
  });
  if (mover == w.entities.end()) return false;
  origin = mover->state.origin;
  return true;
}

int32_t bot_entity_model(const BotEntities& w, int32_t n) {
  return n >= 0 && static_cast<size_t>(n) < w.entities.size()
             ? w.entities[static_cast<size_t>(n)].state.model
             : 0;
}

int32_t bot_nearest_entity(const BotEntities& w, sh::Vec3f point, int32_t model) {
  int32_t best = 0;
  float best_d2 = 99999.0f * 99999.0f;
  for (const BotEntity& e : w.entities) {
    if (e.state.model != model) continue;
    const sh::Vec3f d = e.state.origin - point;
    if (std::fabs(d.x) >= 40 || std::fabs(d.y) >= 40) continue;
    const float d2 = d.x * d.x + d.y * d.y + d.z * d.z;
    if (d2 < best_d2) {
      best_d2 = d2;
      best = e.number;
    }
  }
  return best;
}

int32_t bot_entity_area(const Aas& aas, const AasLinks& links, int32_t n) {
  if (n < 0 || static_cast<size_t>(n) >= links.of_entity.size()) return 0;
  const std::vector<int32_t>& areas = links.of_entity[static_cast<size_t>(n)];
  const auto reached = std::find_if(areas.begin(), areas.end(), [&](int32_t a) {
    const size_t i = static_cast<size_t>(a);
    return i < aas.settings.size() && (aas.settings[i].flags & (kAasGrounded | kAasLiquid)) != 0;
  });
  if (reached != areas.end()) return *reached;
  return areas.empty() ? 0 : areas.front();
}

}  // namespace ge::gen3
