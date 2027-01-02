// A demo's temporary entities and missiles kept for the effects (demo_fx.hpp).
//
// ge:summary demo_fx's gather: each frame's temporary entities appended, missiles by model or bits
// ge:keywords demo-fx demo_fx_frame effect_of missile_model
// ge:skill shooter render
// ge:test tests/shooters_edge_demo_test.cpp
#include "shooters_edge/client/demos/demo_fx.hpp"

#include <cstddef>
#include <limits>

#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/client/effects/hook_cable.hpp"
#include "shooters_edge/client/held/own_missiles.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

Effect effect_of(const DemoEffect& d) {
  Effect e;
  e.code = d.code;
  e.entity = d.entity;
  e.count = d.count;
  e.colour = d.colour;
  e.at = d.at;
  e.end = d.end;
  e.q2_specks = d.q2_specks;
  e.flash = d.flash;
  e.flash_monster = d.flash_monster;
  e.told = told_word(d.told, d.way);
  e.round = e.told.round;
  if (d.q2_specks > 0) e.way = d.way;  // the face's normal the puff leaves
  switch (d.kind) {
    case DemoEffectKind::spike:
      e.kind = EffectKind::spike;
      break;
    case DemoEffectKind::gunshot:
      e.kind = EffectKind::impact;
      break;
    case DemoEffectKind::explosion:
      e.kind = EffectKind::explosion;
      break;
    case DemoEffectKind::beam:
      e.kind = EffectKind::beam;
      break;
    case DemoEffectKind::lava:
      e.kind = EffectKind::lava;
      break;
    case DemoEffectKind::teleport:
      e.kind = EffectKind::teleport;
      break;
    case DemoEffectKind::named:
      e.kind = EffectKind::named;
      e.way = d.way;
      e.name = d.name;
      break;
    case DemoEffectKind::named_trail:
      e.kind = EffectKind::named_trail;
      e.name = d.name;
      if (e.name == kHookCable) e.way = d.way;  // the hand off its holder
      break;
    case DemoEffectKind::burst:
      e.kind = EffectKind::burst;
      e.way = d.way;
      break;
    case DemoEffectKind::blood:
      e.kind = EffectKind::blood;
      e.way = d.way;  // a program's burst's way (code -1)
      break;
  }
  return e;
}

bool missile_model(std::string_view name, Missile& kind) {
  kind.rocket = kind.grenade = false;
  if (name == "progs/missile.mdl" || name == "models/ammo/rocket/rocket.md3") {
    kind.rocket = true;
  } else if (name == "progs/grenade.mdl" || name == "models/ammo/grenade1.md3") {
    kind.rocket = kind.grenade = true;
  } else if (name != "progs/spike.mdl" && name != "progs/s_spike.mdl") {
    return false;
  }
  return true;
}

void demo_fx_frame(const DemoState& s, DemoFx& fx) {
  if (s.levels != fx.levels) {  // a new level: the effects start again
    fx.levels = s.levels;
    fx.explosions.clear();
    fx.explosion_codes.clear();
    fx.explosion_told.clear();
    fx.effects.clear();
    fx.game_taken_ms = std::numeric_limits<int32_t>::min();
    fx.game_shots.clear();
  }
  for (const DemoEffect& e : s.effects) {
    // Quake's explosion2 (12) is drawn in its own colours, with the other effects.
    const bool q2 = s.format == DemoFormat::q2 || s.format == DemoFormat::q2_multiview;
    if (e.kind == DemoEffectKind::explosion && (q2 || e.code != 12)) {
      fx.explosions.push_back(e.at);
      // Quake II's kind byte: its model, light and specks (q2_model_fx.hpp), and which of
      // cl_disable_explosions' bits reach it. Of Quake's, a spawn's burst alone.
      const bool spawn = !q2 && e.code == kSpawnBlast;
      if ((q2 && e.code > 0 && e.code < 256) || spawn) {
        fx.explosion_codes.resize(fx.explosions.size());
        fx.explosion_codes.back() = static_cast<uint8_t>(e.code);
      }
      if (e.told.end != ge::classic::ShotEnd::none) {
        fx.explosion_told.resize(fx.explosions.size());
        fx.explosion_told.back() = told_word(e.told, e.way);
      }
      if (spawn) fx.effects.push_back(effect_of(e));  // and what it leaves round it
    } else
      fx.effects.push_back(effect_of(e));
  }
  const int listener =
      s.format == DemoFormat::single ? s.view_entity : s.player + 1;  // whose own sounds these are
  for (const DemoSound& d : s.started) {
    const auto name = d.sound >= 0 && size_t(d.sound) < s.sounds.size()
                          ? std::string_view(s.sounds[size_t(d.sound)])
                          : std::string_view();
    if (d.entity == listener && (d.step || is_footstep(name))) ++fx.own_steps;
  }
  fx.missiles.clear();
  const std::size_t players = s.format == DemoFormat::single ? 0 : s.players.size();
  for (std::size_t n = players + 1; n < s.entities.size(); n++) {
    const DemoEntity& d = s.entities[n];
    if (!d.present || d.model <= 0 || static_cast<std::size_t>(d.model) >= s.models.size())
      continue;
    Missile m;
    const ClientModule* const from = d.guest.empty() ? s.module : client_module(d.guest);
    if (from != nullptr && from->effects_missile != nullptr) {  // a module's, by its bits
      if (!from->effects_missile(d.effects, m)) continue;
    } else if (!missile_model(s.models[static_cast<std::size_t>(d.model)], m)) {
      continue;
    }
    m.entity = static_cast<int>(n);
    m.origin = d.origin;
    m.yaw = d.angles.y;
    fx.missiles.push_back(m);
  }
  // The player's own missiles thrown ahead of the server (own_missiles.hpp), by their own numbers.
  for (std::size_t k = 0; k < s.own_missiles.size() && k < s.own_missile_ids.size(); k++) {
    const DemoEntity& d = s.own_missiles[k];
    Missile m;
    if (d.model <= 0 || static_cast<std::size_t>(d.model) >= s.models.size()) continue;
    if (s.module != nullptr && s.module->effects_missile != nullptr  // a module's, by its bits
            ? !s.module->effects_missile(d.effects, m)
            : !missile_model(s.models[static_cast<std::size_t>(d.model)], m))
      continue;
    m.entity = kOwnMissileEntity + s.own_missile_ids[k];
    m.origin = d.origin;
    m.yaw = d.angles.y;
    fx.missiles.push_back(m);
  }
  // A game whose frame is its own scene adds its shots and blasts.
  if (s.module != nullptr && s.module->effects_frame != nullptr) s.module->effects_frame(s, fx);
}

void demo_missiles_at(const DemoState& drawn, DemoFx& fx) {
  if (drawn.module != nullptr && drawn.module->effects_frame != nullptr) {
    if (drawn.module->missiles_at != nullptr) drawn.module->missiles_at(drawn, fx.missiles);
    return;
  }
  for (Missile& m : fx.missiles) {
    if (m.entity <= 0 || static_cast<std::size_t>(m.entity) >= drawn.entities.size()) continue;
    const DemoEntity& d = drawn.entities[static_cast<std::size_t>(m.entity)];
    if (!d.present) continue;
    m.origin = d.origin;
    m.yaw = d.angles.y;
  }
}

}  // namespace shooters_edge::client
