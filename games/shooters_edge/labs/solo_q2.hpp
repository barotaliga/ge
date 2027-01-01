// QUAKE II'S SINGLE-PLAYER GAME AS THE SOLO PLAYER'S HOST (kits/shooterbots/solo_run.hpp), for the
// `campaign-play` lab: its rules run as the window runs them, read each turn into what the player
// is told, and his keys sent back as a client's commands.
//
// What it says differently from Quake's (solo_q1.hpp):
//
// - A door opens by a field of its own; the first of its team has it. One that begins open is open
//   at rest, and the level says so by where it stands.
// - A lock is a trigger that wants an item: what sets such a trigger off is given the item as what
//   it `needs`, so the player fetches it before he goes to the switch.
// - A level ends by whatever sets off its `target_changelevel`: that is the exit.
// - The levels of a unit are gone back and forth between. He leaves by the exit his steps name, and
//   a level come back to is played by the steps of its later visit (solo_plans.hpp).
//
// Header-only, beside the labs (a lab's helper never goes into a library: the labs skill).
//
// ge:summary Quake II's campaign rules as host of the solo player: doors, buttons, lifts, monsters
// ge:keywords lab campaign-play solo-host quake2 campaign door button plat train trigger
// ge:keywords monster key
// ge:skill shooterbots labs shooter
// ge:test tests/shooters_edge_solo_q2_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"
#include "shooters_edge/games/q2/bots/q2_arsenal.hpp"
#include "shooters_edge/games/q2/defs/q2_step.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_save.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/labs/solo_bodies.hpp"
#include "shooters_edge/labs/solo_guests.hpp"
#include "shooters_edge/server/messages.hpp"
#include "vfs/pak.hpp"

namespace shooters_edge::labs {

class SoloQ2 {
 public:
  using Vec3f = sh::Vec3f;

  std::string error;
  SoloHurt hurt;      // what the levels took off him so far
  SoloGuests guests;  // whose monsters stand in the levels: set before `begin`

  int swapped() const { return guests.swapped; }

  // A new game on `map` of the pack `bytes` (kept), single player, at `skill`.
  bool begin(std::vector<uint8_t> bytes, const std::string& map, int skill) {
    content_ = std::move(bytes);
    if (!ge::vfs::read_pak(content_, &pak_, &error)) return false;
    server::Q2ServerOptions so;
    so.clients_take_view = true;
    rules_ = server::q2_runner(server::make_q2_server(so));
    for (const std::string& line :
         {std::string("deathmatch 0"), std::string("coop 0"), "skill " + std::to_string(skill)})
      rules_.console(line);
    if (!enter(map)) return false;
    rules_.connect(0, "solo", false, false);
    return true;
  }

  bool next_level() {
    for (int frame = 0; frame < 72 * 30 && rules_->pending_map.empty(); frame++) {
      sh::MoveCmd cmd;
      cmd.msec = kMsec;
      cmd.buttons = (frame & 8) != 0 ? sh::kButtonAttack : 0;
      send(cmd);
    }
    // Asked as `*map$start`: a mark for a new unit, and the place he comes in at.
    std::string to = rules_->pending_map;
    if (!to.empty() && to[0] == '*') to.erase(0, 1);
    if (const size_t at = to.find('$'); at != std::string::npos) to.resize(at);
    if (to.empty()) {
      error = "the level's end does not lead on";
      return false;
    }
    return enter(to);
  }

  sb::SoloHost host() {
    return {this,
            [](void* c, sb::SoloView& v) { return self(c).look(v); },
            [](void* c, const sb::SoloKeys& k, int msec) { return self(c).play(k, msec); },
            [](void* c, std::vector<uint8_t>& out) {
              SoloQ2& g = self(c);
              const server::Q2Server& q = g.rules();
              return server::q2_save_problem(q).empty() && server::q2_save(q, out, g.error);
            },
            [](void* c, const std::vector<uint8_t>& from) {
              SoloQ2& g = self(c);
              const std::string map = server::q2_save_map(from, "solo", g.error);
              sh::MapSpec spec;
              return !map.empty() && g.read(map, spec) &&
                     server::q2_load(g.rules_, spec, from, "solo", g.error);
            },
            [](void* c) {
              const server::Q2Server& q = self(c).rules();
              return q.intermission_at > 0 || q.game_over || !q.pending_map.empty()
                         ? sb::SoloEnd::out
                         : sb::SoloEnd::plays_on;
            },
            [](void* c) { return self(c).error; },
            [](void* c, Vec3f at) { return self(c).stand(at); }};
  }

  bool look(sb::SoloView& v) {
    server::Q2Server& q = rules();
    sh::MoveSettings set;
    ge::classic::q2_plays(set);
    set.gravity = static_cast<float>(q.players[0].move.gravity);
    bodies_.clear(q.sv.edicts[1].origin);
    bodies_.body = sb::way_walker(set);
    bodies_.body.fall_harm = [](float height) {
      const float hit = height * 0.16f;
      return hit <= 30 ? 0.f : (hit - 30) * 0.5f;
    };
    bodies_.solid(q.world_solid, false);
    for (int e = 0; e < static_cast<int>(q.entities.size()); e++)
      if (!q.entities[static_cast<size_t>(e)].gone) read(q, e);

    v.now = q.level_time;
    v.way = bodies_.level();
    v.body = bodies_.body;
    for (sb::SoloThing& t : bodies_.things)
      if (t.work == Work::shot) t.mark = sb::solo_open_side(v.way, t.lo, t.hi);
    v.things = bodies_.things;
    sb::Stats carried;
    const sb::BotArsenal& arsenal = bots::q2_arsenal();
    carried.arsenal = &arsenal;
    arsenal.read(q.world.clients[0].numbers, carried);
    v.guns = {guns_, sb::solo_guns(carried, guns_)};
    v.ctx = &q;
    v.meets = [](const void* ctx, Vec3f from, Vec3f to) {
      const auto& s = *static_cast<const server::Q2Server*>(ctx);
      const ge::classic::Q2Trace t =
          server::map_trace(s, from, {}, {}, to, sh::kSqSolid | sh::kSqWindow | sh::kSqMonster, -1);
      if (t.fraction >= 1 && !t.start_solid) return sb::kSoloNobody;
      const int e = server::map_entity_of_row(s, t.entity);
      return e >= 0 ? e : sb::kSoloWalls;
    };

    const server::Q2Player& p = q.players[0];
    const sh::Edict& d = q.sv.edicts[1];
    sb::SoloSelf& me = v.me;
    me = {};
    me.at = d.origin;
    me.velocity = d.velocity;
    me.eyes = p.view_height;
    const Vec3f view = p.forced ? d.v_angle : p.view_angles;
    me.yaw = view.y;
    me.pitch = view.x;
    me.health = p.health;
    me.most_health = static_cast<float>(p.body.max_health);
    me.armour = static_cast<float>(p.body.armour_count);
    me.most_armour = 100;
    me.ground = p.on_ground;
    me.water = p.water_level >= 2;
    me.under = p.water_level >= 3;
    me.dead = !p.alive || p.health <= 0;
    me.gun = carried.weapon;
    if (me.ground) me.on = under(q, d.origin);
    hurt.see(v, p.struck_by);
    return true;
  }

  bool stand(Vec3f at) {
    server::Q2Server& q = rules();
    for (int k = 0; k < 3; k++) {
      q.players[0].move.origin[k] = static_cast<int32_t>(at[k] * 8);
      q.players[0].move.velocity[k] = 0;
    }
    q.sv.edicts[1].origin = at;
    return true;
  }

  [[nodiscard]] const std::string& map() const { return map_; }
  [[nodiscard]] const std::vector<uint8_t>& content() const { return content_; }
  [[nodiscard]] const ge::vfs::Pak& pak() const { return pak_; }

 private:
  using Kind = sb::SoloKind;
  using Work = sb::SoloWork;
  using State = sb::SoloState;
  using Give = sb::SoloGive;
  static constexpr int kMsec = 14;
  enum Mover : uint8_t { kAtFirst = 0, kGoing, kAtSecond, kComing };  // the rules' `state`

  static SoloQ2& self(void* c) { return *static_cast<SoloQ2*>(c); }
  server::Q2Server& rules() { return *server::q2_of(rules_); }

  bool read(const std::string& map, sh::MapSpec& out) {
    const ge::vfs::PakEntry* e = ge::vfs::pak_find(pak_, ("maps/" + map + ".bsp").c_str());
    if (e == nullptr) {
      error = "no maps/" + map + ".bsp in the packs; next: --first=<a map they hold>";
      return false;
    }
    auto read = std::make_shared<ge::bsp::Map>();
    if (!ge::bsp::read_bsp(ge::vfs::pak_file(content_, *e), read.get(), &error)) return false;
    if (std::string text = read->entity_text; !guests.game.empty()) {
      if (!guests.dress(text, "q2", error)) return false;
      if (!ge::bsp::parse_entities(text, &read->entities, &error)) return false;
      read->entity_text = std::move(text);
    }
    out.name = map;
    out.brushes = std::move(read);
    map_ = map;
    return true;
  }
  bool enter(const std::string& map) {
    sh::MapSpec spec;
    return read(map, spec) && rules_.start(spec, error);
  }

  static bool starts(std::string_view s, std::string_view with) { return s.starts_with(with); }
  static bool still(Vec3f v) { return v.x == 0 && v.y == 0 && v.z == 0; }

  // The brush model of entity `e` where it stands, or its box.
  static sh::Solid solid_of(const server::Q2Server& q, const server::Q2Entity& e) {
    const std::string& m = q.models[static_cast<size_t>(e.modelindex)];
    if (m.size() > 1 && m[0] == '*')
      return sh::brushes_solid(*q.tracer, static_cast<uint32_t>(std::atoi(m.c_str() + 1)), e.origin,
                               e.mins, e.maxs);
    sh::Solid box;
    box.kind = sh::SolidKind::box;
    box.origin = e.origin;
    box.mins = e.mins;
    box.maxs = e.maxs;
    return box;
  }

  static int32_t under(const server::Q2Server& q, Vec3f at) {
    const ge::classic::Q2Trace t =
        server::map_trace(q, at, {-16, -16, -24}, {16, 16, 32}, at - Vec3f{0, 0, 2},
                          sh::kSqSolid | sh::kSqWindow, -1);
    const int e = t.fraction < 1 ? server::map_entity_of_row(q, t.entity) : -1;
    return e >= 0 ? e : sb::kSoloNobody;
  }

  static sb::SoloThing row(const server::Q2Server& q, int i, Kind kind) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    sb::SoloThing t;
    t.id = i;
    t.kind = kind;
    t.lo = e.origin + e.mins;
    t.hi = e.origin + e.maxs;
    t.mark = (t.lo + t.hi) * 0.5f;
    t.velocity = e.velocity;
    t.health = static_cast<float>(e.health);
    t.name = e.targetname;
    t.target = e.target;
    t.also = e.killtarget;
    t.sort = e.classname;
    return t;
  }

  void read(const server::Q2Server& q, int i) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    const std::string_view name = e.classname;
    if (e.item >= 0)
      prize(q, i);
    else if (starts(name, "monster_"))
      return;  // below, by the monsters' own rows
    else if (starts(name, "func_door"))
      door(q, i);
    else if (name == "func_button")
      button(q, i);
    else if (name == "func_plat")
      lift(q, i);
    else if (name == "func_train")
      train(q, i);
    else if (name == "func_explosive")
      breaks(q, i);
    else if (starts(name, "trigger_") || starts(name, "misc_teleporter") ||
             starts(name, "func_timer") || starts(name, "target_"))
      trigger(q, i);
    else if (!e.hidden && ((name != "func_water" && e.solid) ||
                           (e.box && !e.corpse && monster_of(q, i) == nullptr)))
      bodies_.floor(row(q, i, Kind::wall), solid_of(q, e));
    if (i + 1 == static_cast<int>(q.entities.size())) monsters(q);
  }

  static const server::Q2Monster* monster_of(const server::Q2Server& q, int i) {
    for (const server::Q2Monster& m : q.monsters)
      if (m.entity == i) return &m;
    return nullptr;
  }

  void monsters(const server::Q2Server& q) {
    const sb::BotArsenal& arsenal = bots::q2_arsenal();
    for (const server::Q2Monster& m : q.monsters) {
      if (m.entity < 0 || m.dead || m.waiting || m.spare) continue;
      const server::Q2Entity& e = q.entities[static_cast<size_t>(m.entity)];
      if (e.gone || e.hidden || !e.box || e.health <= 0) continue;
      const std::string& model = q.models[static_cast<size_t>(e.modelindex)];
      sb::SoloThing t = row(q, m.entity, Kind::foe);
      const bool known = arsenal.monster != nullptr && arsenal.monster(model) != 0;
      const bool guest = guests.swapped > 0 && !e.classname.starts_with("misc_");
      if (!known && !guest) continue;
      const sb::BotArsenal& other = bots::first_arsenal();  // Quake's zombie: only a blast
      t.blast_only = !known && other.blast_only != nullptr && other.blast_only(model);
      t.keep_off = arsenal.keep_off != nullptr ? arsenal.keep_off(model) : 0;
      if (!known && other.keep_off != nullptr) t.keep_off = other.keep_off(model);
      t.awake = m.enemy != -1;
      bodies_.things.push_back(t);
    }
  }

  void door(const server::Q2Server& q, int i) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    if (!e.solid || e.hidden) return;
    sb::SoloThing t = row(q, i, Kind::door);
    const int first = e.team_master >= 0 ? int(e.team_master) : i;
    const server::Q2Entity& lead = q.entities[static_cast<size_t>(first)];
    const bool moves = e.state == kGoing || e.state == kComing;
    const bool begins_open = e.classname != "func_door_secret" && (e.spawnflags & 1) != 0;
    const bool open = (e.state == kAtSecond) != begins_open;
    t.state = moves ? State::going : e.state == kAtFirst ? State::ready : State::done;
    if (e.classname == "func_door_secret" ? e.on : lead.max_health > 0)
      t.work = Work::shot;
    else if (fields_.size() > static_cast<size_t>(first) && fields_[static_cast<size_t>(first)])
      t.work = Work::touch;
    if (t.name.empty()) t.name = lead.targetname;
    // A turned one has swung out of the way: it is told as moved, and stands nowhere.
    if (moves)
      bodies_.moving(t, e.closed + e.mins, e.closed + e.maxs, e.state == kGoing);
    else if (open && e.turns)
      swung(q, i, t);
    else if (open)
      bodies_.floor(t, solid_of(q, e));
    else if (t.work != Work::none)
      bodies_.opens(t, t.work == Work::shot ? 2.f : 0.6f);
    else
      bodies_.shut(t, solid_of(q, e));
    bodies_.things.push_back(t);
  }

  // A leaf that has turned by quarters is told as the box it fills now.
  void swung(const server::Q2Server& q, int i, sb::SoloThing& t) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    for (int k = 0; k < 3; k++) {
      const float quarters = e.angles[k] / 90;
      if (std::fabs(quarters - std::round(quarters)) > 0.01f) {
        bodies_.away(i);
        return;
      }
    }
    const sh::ViewAxes to = sh::angle_vectors(e.angles);
    const auto turn = [&](Vec3f p) { return to.forward * p.x - to.right * p.y + to.up * p.z; };
    const Vec3f a = turn(e.mins), b = turn(e.maxs);
    sh::Solid leaf;
    leaf.kind = sh::SolidKind::box;
    leaf.origin = e.origin;
    for (int k = 0; k < 3; k++) {
      leaf.mins[k] = std::min(a[k], b[k]);
      leaf.maxs[k] = std::max(a[k], b[k]);
    }
    t.lo = e.origin + leaf.mins;
    t.hi = e.origin + leaf.maxs;
    bodies_.floor(t, leaf);
  }

  static bool lacks(const server::Q2Server& q, int item) {
    return q.players[0].body.counts[item] <= 0;
  }

  // What a use of `target` wants him to carry: a lock on the way to what it opens.
  static std::string_view lock(const server::Q2Server& q, std::string_view target) {
    if (target.empty()) return {};
    for (const server::Q2Entity& e : q.entities)
      if (!e.gone && e.needs >= 0 && e.targetname == target && lacks(q, e.needs))
        return server::kSqItems[e.needs].classname;
    return {};
  }

  void button(const server::Q2Server& q, int i) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    sb::SoloThing t = row(q, i, Kind::lever);
    t.work = e.max_health > 0 ? Work::shot : e.targetname.empty() ? Work::touch : Work::none;
    t.state = e.state == kAtFirst                  ? State::ready
              : e.state == kAtSecond && e.wait < 0 ? State::done
                                                   : State::going;
    t.needs = lock(q, e.target);
    if (ends(q, e.target)) t.kind = Kind::exit;
    bodies_.floor(t, solid_of(q, e));
    bodies_.things.push_back(t);
  }

  void lift(const server::Q2Server& q, int i) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    sb::SoloThing t = row(q, i, Kind::lift);
    const bool foot = std::fabs(e.origin.z - e.open.z) < 1;
    const bool top = std::fabs(e.origin.z - e.closed.z) < 1;
    // A named one waits at its top until it is set going for the first time.
    const bool waits = top && !e.targetname.empty() && !e.moved;
    t.work = waits ? Work::none : Work::touch;
    t.state = waits || foot ? State::ready : top ? State::done : State::going;
    if (foot || top)
      bodies_.floor(t, solid_of(q, e));
    else
      bodies_.away(i);
    const float speed = std::max(e.speed * 10, 1.f);
    if (!waits) {
      const Vec3f lo = e.origin + e.mins, hi = e.origin + e.maxs;
      const float stands = bodies_.stands_in(solid_of(q, e), lo, hi) - e.origin.z;
      bodies_.carry(i, e.open + e.mins,
                    {e.open.x + e.maxs.x, e.open.y + e.maxs.y, e.open.z + stands},
                    e.closed.z + stands, (e.closed.z - e.open.z) / speed + 1);
    }
    bodies_.things.push_back(t);
  }

  void train(const server::Q2Server& q, int i) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    if (!e.solid || e.hidden) return;
    sb::SoloThing t = row(q, i, Kind::lift);
    t.state = still(e.velocity) ? State::ready : State::going;
    if (t.state == State::going)
      bodies_.away(i);
    else
      bodies_.floor(t, solid_of(q, e));
    bodies_.things.push_back(t);
  }

  // A pane, a grille, a wall that goes in a blast: by a shot, unless it is only to be set off.
  void breaks(const server::Q2Server& q, int i) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    if (!e.solid || e.hidden) return;
    sb::SoloThing t = row(q, i, Kind::wall);
    const bool named_only = (e.spawnflags & 1) == 0 && !e.targetname.empty();
    t.work = e.health > 0 && !named_only ? Work::shot : Work::none;
    if (t.work == Work::shot) {
      bodies_.zone(t, sb::WayZoneKind::open, 2);
      bodies_.moved.push_back({i, t.lo, t.hi, 1});
    } else {
      bodies_.shut(t, solid_of(q, e));
    }
    bodies_.things.push_back(t);
  }

  // The level's end, by a use of `target` or of what that uses in turn: the map it leads to.
  static const server::Q2Entity* ends(const server::Q2Server& q, std::string_view target,
                                      int deep = 0) {
    if (target.empty() || deep > 3) return nullptr;
    for (const server::Q2Entity& e : q.entities) {
      if (e.gone || e.targetname != target) continue;
      if (e.classname == "target_changelevel") return &e;
      if (e.classname == "trigger_relay")
        if (const server::Q2Entity* end = ends(q, e.target, deep + 1)) return end;
    }
    return nullptr;
  }

  void trigger(const server::Q2Server& q, int i) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    const std::string_view name = e.classname;
    sb::SoloThing t = row(q, i, Kind::zone);
    const float past = server::field_past(e);  // it feels him this far off its brush
    t.lo = t.lo - Vec3f{past, past, past};
    t.hi = t.hi + Vec3f{past, past, past};
    if (name == "trigger_hurt") {
      if (e.trigger)
        bodies_.zone(t, sb::WayZoneKind::risk,
                     e.dmg >= 40 ? sb::kWayNever : 1 + static_cast<float>(e.dmg) * 2);
      return;
    }
    if (name == "trigger_push" || name == "trigger_gravity" || name == "trigger_monsterjump")
      return;
    if (name == "misc_teleporter" || name == "trigger_teleport") {
      for (const server::Q2Entity& to : q.entities)
        if (!to.gone && !e.target.empty() && to.targetname == e.target) {
          bodies_.carries.push_back({t.lo, t.hi, to.origin + Vec3f{0, 0, 10}, 0.2f, -1});
          break;
        }
      return;
    }
    const bool lies = name == "trigger_once" || name == "trigger_multiple";
    if (lies) t.work = Work::touch;
    if (lies && !e.trigger) t.state = State::off;
    if (e.needs >= 0 && lacks(q, e.needs)) t.needs = server::kSqItems[e.needs].classname;
    if (lies && t.needs.empty()) t.needs = lock(q, e.target);
    if (const server::Q2Entity* end = lies ? ends(q, e.target) : nullptr; end != nullptr) {
      t.kind = Kind::exit;
      t.also = end->map;
    }
    bodies_.things.push_back(t);
  }

  void prize(const server::Q2Server& q, int i) {
    const server::Q2Entity& e = q.entities[static_cast<size_t>(i)];
    const server::SqItem& item = server::kSqItems[e.item];
    sb::SoloThing t = row(q, i, Kind::prize);
    t.work = Work::touch;
    t.state = e.hidden ? State::off : State::ready;
    t.give = Give::other;
    t.amount = static_cast<float>(item.amount);
    const auto fed = [&](server::SqAmmo ammo) {
      int32_t bits = 0;
      for (const sb::SoloGun& g : guns_)
        if (g.row != nullptr && ammo != server::SqAmmo::none &&
            g.row->ammo == static_cast<int>(ammo) - 1)
          bits |= g.row->bit;
      return bits;
    };
    switch (item.kind) {
      case server::SqKind::armour:
        t.give = Give::armour;
        t.amount = item.amount == 0 ? 2 : static_cast<float>(server::kSqArmours[item.amount].base);
        break;
      case server::SqKind::health:
        t.give = Give::health;
        break;
      case server::SqKind::ammo:
        t.give = Give::rounds;
        t.gun = fed(item.ammo);
        break;
      case server::SqKind::weapon:
        t.give = Give::gun;
        if (const int w = server::sq_weapon_of_item(e.item); w >= 0) t.gun = 1 << w;
        break;
      case server::SqKind::key:
        t.give = Give::key;
        t.name = item.classname;  // what a lock asks for it by
        break;
      default:
        break;
    }
    bodies_.things.push_back(t);
  }

  bool play(const sb::SoloKeys& keys, int msec) {
    const server::Q2Server& q = rules();
    sh::MoveCmd cmd = sb::way_command(keys, bodies_.body, msec);
    if (keys.fire) cmd.buttons |= sh::kButtonAttack;
    if (keys.gun > 0 && q.world.clients[0].numbers.held != 1 << (keys.gun - 1))
      cmd.impulse = static_cast<uint8_t>(keys.gun);
    // A view the rules turned is his to start from.
    if (q.players[0].forced) cmd.angles = q.sv.edicts[1].v_angle;
    send(cmd);
    return true;
  }

  void send(const sh::MoveCmd& cmd) {
    sh::Packet p;
    p.client = 0;
    p.sequence = ++sequence_;
    sent_[0] = sent_[1];
    sent_[1] = sent_[2];
    sent_[2] = cmd;
    for (int i = 0; i < 3; i++) p.cmds[i] = sent_[i];
    rules_.frame(&p, 1);
    server::clear_frame(rules_->out);
    // Which doors a field opens, read once a frame.
    const server::Q2Server& q = rules();
    fields_.assign(q.entities.size(), false);
    for (const server::Q2Entity& e : q.entities)
      if (!e.gone && e.classname == "door_field" && e.trigger && e.owner >= 0)
        fields_[static_cast<size_t>(e.owner)] = true;
  }

  std::vector<uint8_t> content_;
  ge::vfs::Pak pak_;
  server::RulesRunner rules_;
  std::string map_;
  uint32_t sequence_ = 0;
  sh::MoveCmd sent_[3];
  std::vector<bool> fields_;
  SoloBodies bodies_;
  sb::SoloGun guns_[12];
};

}  // namespace shooters_edge::labs
