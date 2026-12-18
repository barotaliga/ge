// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE ENTITY SLOTS OF QUAKE III ARENA'S RULES, and what every other part of them calls: an event
// on an entity or as one, the numbered names of models and sounds, a command for a client's
// console, entities found by name and used through their targets.
//
// - **Slots.** A new entity takes the lowest slot past the players' that is free, but one freed
//   within the last second, once the match is two seconds old, so a client never sees one thing
//   turn into another; when none is free a new slot is opened. Freeing clears the whole entity.
// - **Events.** An entity's event carries a two-bit count so the same event twice in a row is
//   two; a player's goes in his player state (`external_event`), with its time.
// - **Targets.** `q3_use_targets` uses every entity whose target name is the user's target, in
//   slot order, and stops when a use removed the user.
//
// ge:summary Quake III Arena's rules' entity slots, events, numbered names, commands and targets
// ge:keywords q3 q3-pool spawn-entity free-entity temp-entity add-event predictable-event sound
// ge:keywords model-index sound-index config-string server-command find-target pick-target
// ge:keywords use-targets shader-remap move-dir kill-box random
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <span>

#include "gen3/text.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

std::string_view q3_keep(Q3Game& g, std::string_view s) {
  g.texts.emplace_back(s);
  return g.texts.back();
}

float q3_random(Q3Game& g) { return g.rand.unit(); }
float q3_crandom(Q3Game& g) { return g.rand.spread(); }

void q3_print(Q3Game& g, const std::string& line) { g.printed += line; }

void q3_log(Q3Game& g, std::string_view line) {
  const int32_t seconds = g.level.time / 1000;
  std::string stamp = std::to_string(seconds / 60);
  stamp.insert(0, stamp.size() < 3 ? 3 - stamp.size() : 0, ' ');
  g.log += stamp + ':' + std::to_string(seconds % 60 / 10) + std::to_string(seconds % 10) + ' ';
  g.log += line;
  g.log += '\n';
}

namespace {

Q3Ent& take_slot(Q3Game& g, int32_t n) {
  Q3Ent& e = g.ents[n];
  e.in_use = true;
  e.class_name = "noclass";
  e.s.number = n;
  e.r.owner = gc::kQ3EntityNone;
  return e;
}

}  // namespace

Q3Ent& q3_spawn(Q3Game& g) {
  constexpr int32_t kSettlingMs = 2000, kRestMs = 1000;
  const int32_t opened = g.level.entity_count;
  // A slot freed within the last second is left to rest (clients may still be shown what was in
  // it), but in a match's first two seconds, when much is freed and taken at once.
  const auto rested = [&](const Q3Ent& e) {
    const bool settled = e.free_time > g.level.start_time + kSettlingMs;
    return !(settled && g.level.time - e.free_time < kRestMs);
  };
  const auto free_slot = [&](bool resting_too) {
    int32_t i = gc::kQ3MaxClients;
    while (i < opened && (g.ents[i].in_use || !(resting_too || rested(g.ents[i])))) ++i;
    return i;
  };
  int32_t slot = free_slot(false);
  // With every slot there is already opened, rest is not waited for.
  if (slot == opened && opened == gc::kQ3MaxEntities) slot = free_slot(true);
  if (slot < opened) return take_slot(g, slot);
  if (opened == gc::kQ3EntityWorld) {
    if (g.fault.empty())
      g.fault =
          "Quake III Arena's rules ran out of entity slots (1022 in use): the map or the "
          "match makes more entities than a match can hold";
    return take_slot(g, gc::kQ3EntityWorld - 1);
  }
  ++g.level.entity_count;
  return take_slot(g, opened);
}

void q3_free(Q3Game& g, Q3Ent& e) {
  q3_unlink(g.space, e);
  if (e.never_free) return;
  e = Q3Ent{};
  e.class_name = "freed";
  e.free_time = g.level.time;
}

void q3_set_origin(Q3Ent& e, sh::Vec3f origin) {
  gc::q3_put(e.s.pos.base, origin);
  e.s.pos.kind = gc::kQ3TrStationary;
  e.s.pos.time = 0;
  e.s.pos.duration = 0;
  gc::q3_put(e.s.pos.delta, {});
  e.r.origin = origin;
}

Q3Ent& q3_temp_entity(Q3Game& g, sh::Vec3f origin, int32_t event) {
  Q3Ent& e = q3_spawn(g);
  e.s.type = gc::kQ3KindEvents + event;
  e.class_name = "tempEntity";
  e.event_time = g.level.time;
  e.free_after_event = true;
  q3_set_origin(e, gc::q3_whole(origin));
  q3_link(g.space, e);
  return e;
}

void q3_add_predictable_event(Q3Game& g, Q3Ent& e, int32_t event, int32_t parm) {
  if (!e.is_client) return;
  gc::q3_add_event(g.client_of(e).ps, event, parm);
}

void q3_add_event(Q3Game& g, Q3Ent& e, int32_t event, int32_t parm) {
  if (!event) return;
  if (e.is_client) {
    gc::Q3PlayerState& ps = g.clients[q3_num(g, e)].ps;
    const int32_t bits =
        ((ps.external_event & gc::kQ3EventBits) + gc::kQ3EventBit1) & gc::kQ3EventBits;
    ps.external_event = event | bits;
    ps.external_event_parm = parm;
    ps.external_event_time = g.level.time;
  } else {
    const int32_t bits = ((e.s.event & gc::kQ3EventBits) + gc::kQ3EventBit1) & gc::kQ3EventBits;
    e.s.event = event | bits;
    e.s.event_parm = parm;
  }
  e.event_time = g.level.time;
}

void q3_sound(Q3Game& g, Q3Ent& e, int32_t sound) {
  // The place is read first: the new entity may take a slot and `e` stays where it is, but
  // nothing else of it is used after.
  Q3Ent& te = q3_temp_entity(g, e.r.origin, gc::kQ3EvGeneralSound);
  te.s.event_parm = sound;
}

void q3_set_config(Q3Game& g, int index, std::string text) {
  if (index < 0 || index >= kQ3CsCount) return;
  if (g.config[index] == text) return;
  g.config[index] = std::move(text);
  g.config_changed.push_back(index);
}

namespace {

int32_t name_index(Q3Game& g, std::string_view name, int start, int max, const char* what) {
  if (name.empty()) return 0;
  int i = 1;
  for (; i < max; ++i) {
    const std::string& s = g.config[start + i];
    if (s.empty()) break;
    if (s == name) return i;
  }
  if (i == max) {
    if (g.fault.empty())
      g.fault = std::string("Quake III Arena's rules ran out of numbered ") + what +
                " (255): the map names more than a match can hold";
    return 0;
  }
  q3_set_config(g, start + i, std::string(name));
  return i;
}

}  // namespace

int32_t q3_model_index(Q3Game& g, std::string_view name) {
  return name_index(g, name, kQ3CsModels, kQ3MaxModels, "models");
}

int32_t q3_sound_index(Q3Game& g, std::string_view name) {
  return name_index(g, name, kQ3CsSounds, kQ3MaxSounds, "sounds");
}

void q3_send(Q3Game& g, int32_t client, std::string text) {
  g.out.push_back({client, std::move(text)});
}

void q3_team_send(Q3Game& g, int32_t team, const std::string& text) {
  for (int32_t i = 0; i < g.level.max_clients; ++i) {
    const Q3Client& c = g.clients[i];
    if (c.pers.connected == Q3Connected::yes && c.sess.team == team) q3_send(g, i, text);
  }
}

int32_t q3_find_target_name(const Q3Game& g, int32_t from, std::string_view match) {
  for (int32_t i = from + 1; i < g.level.entity_count; ++i) {
    const Q3Ent& e = g.ents[i];
    if (e.in_use && q3_has(e.target_name) && ge::gen3::same_text(e.target_name, match)) return i;
  }
  return -1;
}

int32_t q3_find_class(const Q3Game& g, int32_t from, std::string_view match) {
  for (int32_t i = from + 1; i < g.level.entity_count; ++i) {
    const Q3Ent& e = g.ents[i];
    if (e.in_use && q3_has(e.class_name) && ge::gen3::same_text(e.class_name, match)) return i;
  }
  return -1;
}

int32_t q3_pick_target(Q3Game& g, std::string_view target_name) {
  constexpr int kChoices = 32;
  if (!q3_has(target_name)) {
    q3_print(g, "An entity asked for a target without naming one.\n");
    return -1;
  }
  int32_t choice[kChoices];
  int count = 0;
  for (int32_t at = -1; (at = q3_find_target_name(g, at, target_name)) >= 0;) {
    choice[count++] = at;
    if (count == kChoices) break;
  }
  if (!count) {
    q3_print(g, "No entity is named " + std::string(target_name) + ".\n");
    return -1;
  }
  return choice[g.rand.next() % count];
}

namespace {

// The texture swaps as the one text clients read: "from=to:time@" each, the time in seconds
// with two digits cut.
std::string remap_text(const Q3Game& g) {
  std::string out;
  for (const Q3Game::Remap& r : g.remaps) {
    out += r.from;
    out += '=';
    out += r.to;
    out += ':';
    out += ge::gen3::write_float(r.offset, 5, 2);
    out += '@';
  }
  return out;
}

void add_remap(Q3Game& g, std::string_view from, std::string_view to, float offset) {
  constexpr size_t kRemaps = 128;
  for (Q3Game::Remap& r : g.remaps)
    if (ge::gen3::same_text(r.from, from)) {
      r.to = to;
      r.offset = offset;
      return;
    }
  if (g.remaps.size() < kRemaps) g.remaps.push_back({std::string(from), std::string(to), offset});
}

}  // namespace

void q3_swap_team_textures(Q3Game& g) {
  if (!g.set.team_arena) return;
  const float now = static_cast<float>(g.level.time) * 0.001f;
  const std::string red = "team_icon/" + g.set.red_team + "_red";
  const std::string blue = "team_icon/" + g.set.blue_team + "_blue";
  for (const std::string_view side : {"redteam01", "redteam02"})
    add_remap(g, std::string("textures/ctf2/").append(side), red, now);
  for (const std::string_view side : {"blueteam01", "blueteam02"})
    add_remap(g, std::string("textures/ctf2/").append(side), blue, now);
  q3_set_config(g, kQ3CsShaderState, remap_text(g));
}

void q3_use_targets(Q3Game& g, Q3Ent& e, int32_t activator) {
  if (q3_has(e.shader_name) && q3_has(e.shader_new_name)) {
    add_remap(g, e.shader_name, e.shader_new_name, static_cast<float>(g.level.time) * 0.001f);
    q3_set_config(g, kQ3CsShaderState, remap_text(g));
  }
  if (!q3_has(e.target)) return;
  const int32_t self = q3_num(g, e);
  // The target's text is the level's own, so it outlives `e` being cleared by a use.
  const std::string_view target = e.target;
  for (int32_t at = -1; (at = q3_find_target_name(g, at, target)) >= 0;) {
    if (at == self) {
      q3_print(g, "An entity targets itself.\n");
    } else if (g.ents[at].use != Q3Use::none) {
      q3_use(g, g.ents[at], activator);
    }
    if (!e.in_use) {
      q3_print(g, "An entity was removed while it used its targets.\n");
      return;
    }
  }
}

void q3_set_move_dir(sh::Vec3f& angles, sh::Vec3f& move_dir) {
  if (angles.x == 0 && angles.y == -1 && angles.z == 0) {
    move_dir = {0, 0, 1};
  } else if (angles.x == 0 && angles.y == -2 && angles.z == 0) {
    move_dir = {0, 0, -1};
  } else {
    const float a[3] = {angles.x, angles.y, angles.z};
    move_dir = gc::q3_view_axes(a).forward;
  }
  angles = {};
}

void q3_wear_inline_model(Q3Game& g, Q3Ent& e) {
  if (e.model.empty() || e.model.front() != '*')
    return q3_fault(g, "a map entity of class " + std::string(e.class_name) +
                           " needs brushes of its own and has none: the map is damaged");
  q3_set_brush_model(g.space, e, ge::gen3::read_int(e.model.substr(1)));
}

void q3_kill_box(Q3Game& g, Q3Ent& e) {
  const sh::Vec3f at = gc::q3_vec(g.client_of(e).ps.origin);
  int32_t inside[gc::kQ3MaxEntities];
  const int count =
      q3_entities_in_box(g.space, g.ents, at + e.r.mins, at + e.r.maxs, inside, gc::kQ3MaxEntities);
  const int32_t self = q3_num(g, e);
  const Q3Strike telefrag{.damage = 100000,
                          .means = gc::kQ3MeansTelefrag,
                          .flags = kQ3DamageNoProtection,
                          .inflictor = self,
                          .attacker = self};
  for (const int32_t slot : std::span(inside, static_cast<size_t>(count)))
    if (g.ents[slot].is_client) q3_damage(g, g.ents[slot], telefrag);
}

}  // namespace shooters_edge::server
