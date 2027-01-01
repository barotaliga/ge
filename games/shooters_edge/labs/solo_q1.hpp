// QUAKE'S SINGLE-PLAYER GAME AS THE SOLO PLAYER'S HOST (kits/shooterbots/solo_run.hpp), for the
// `campaign-play` lab: our campaign's rules run as the window runs them, read each turn into what
// the player is told, and his keys sent back as a client's commands. Nothing is asked of the rules
// that a client's own server could not tell.
//
// What the level's movers are to him: a door that opens to a touch or a shot is left out of the
// search's walls and is a zone he goes through; one that does not is a wall and a bar; a door that
// stands open, a lift at its top and a train at rest are floors and walls where they are. A lift is
// a carry from its foot, wherever it is at the moment.
//
// Header-only, beside the labs (a lab's helper never goes into a library: the labs skill).
//
// ge:summary Quake's campaign rules as host of the solo player: doors, buttons, lifts, monsters
// ge:keywords lab campaign-play solo-host quake campaign door button plat train trigger monster
// ge:skill shooterbots labs shooter
// ge:test tests/shooters_edge_solo_q1_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bot/q1/runs/q1_coop_run.hpp"
#include "quakec/file.hpp"
#include "quakec/vm.hpp"
#include "shooter/client.hpp"
#include "shooter/trace.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/solo_run.hpp"
#include "shooterbots/way_world.hpp"
#include "shooters_edge/enhance/source.hpp"
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"
#include "shooters_edge/games/q1/server/campaign_save.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q2/bots/q2_arsenal.hpp"
#include "shooters_edge/labs/solo_bodies.hpp"
#include "shooters_edge/labs/solo_guests.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/bsp_map.hpp"
#include "vfs/pak.hpp"

namespace shooters_edge::labs {

// The player's own packs as the campaign's maps: the file read into the spec, its bytes kept until
// the next one.
struct Q1Packs {
  std::vector<uint8_t> content;
  ge::vfs::Pak pak;
  std::unique_ptr<server::BspMap> bsp;
  SoloGuests guests;  // whose monsters stand in the levels

  bool open(const std::string& path, std::string& error) {
    ge::enhance::Source src;
    if (!ge::enhance::open_source(path, &src, &error)) return false;
    content = src.content();
    return ge::vfs::read_pak(content, &pak, &error);
  }
  [[nodiscard]] bool registered() const { return ge::vfs::pak_find(pak, "gfx/pop.lmp") != nullptr; }
  static bool map(void* ctx, const std::string& name, server::MapSpec& out, std::string& error) {
    auto& m = *static_cast<Q1Packs*>(ctx);
    const ge::vfs::PakEntry* e = ge::vfs::pak_find(m.pak, ("maps/" + name + ".bsp").c_str());
    if (e == nullptr) {
      error = "no maps/" + name + ".bsp in the packs; next: --first=<a map they hold>";
      return false;
    }
    m.bsp = std::make_unique<server::BspMap>();
    return server::read_bsp_map(ge::vfs::pak_file(m.content, *e), name, m.bsp.get(), &out, error) &&
           m.guests.dress(out.entities, "q1", error);
  }
};

class SoloQ1 {
 public:
  using Vec3f = sh::Vec3f;

  ge::quakec::Progs progs;
  server::Campaign game;
  server::CampaignOptions options;
  std::string error;
  SoloHurt hurt;                       // what the levels took off him so far
  const SoloGuests* guests = nullptr;  // the packs' own, when another game's monsters stand in

  int swapped() const { return guests != nullptr ? guests->swapped : 0; }

  // A new game of ours on `map`, single player, at `skill`.
  bool begin(const std::string& map, int skill, uint32_t seed, server::MapLoader load, void* ctx,
             bool registered) {
    if (!server::campaign_mod(progs, error)) return false;
    options.server.seed = seed;
    options.server.loop.max_edicts = 1024;
    options.load = load;
    options.load_ctx = ctx;
    options.wide_models = true;
    options.registered = registered;
    options.settings = {"deathmatch 0", "coop 0", "teamplay 0", "skill " + std::to_string(skill)};
    for (const char* name :
         {"target", "targetname", "enemy", "takedamage", "spawnflags", "state", "pos1", "pos2",
          "dmg", "map", "speed", "items", "owner", "classname", "model", "touch", "max_health"})
      if (ge::quakec::find_field(progs, name) == nullptr) {
        error = std::string("the campaign has no field ") + name;
        return false;
      }
    if (!server::campaign_new_game(game, progs, options, map, error)) return false;
    server::campaign_join(game, 0, "solo");
    entered_ = game.history.size();
    return true;
  }

  // The level he has left gone on from: through its last picture into the next map.
  bool next_level() {
    for (int frame = 0; frame < 72 * 30; frame++) {
      sh::MoveCmd cmd;
      cmd.msec = kMsec;
      cmd.buttons = frame % 2 == 1 ? sh::kButtonAttack : 0;
      if (!send(cmd)) return false;
      if (game.history.size() == entered_) continue;
      entered_ = game.history.size();
      return true;
    }
    error = "the level's end does not lead on";
    return false;
  }

  sb::SoloHost host() {
    return {this,
            [](void* c, sb::SoloView& v) { return self(c).look(v); },
            [](void* c, const sb::SoloKeys& k, int msec) { return self(c).play(k, msec); },
            [](void* c, std::vector<uint8_t>& out) {
              SoloQ1& q = self(c);
              return server::campaign_save_problem(q.game).empty() &&
                     server::campaign_save(q.game, out, q.error);
            },
            [](void* c, const std::vector<uint8_t>& from) {
              SoloQ1& q = self(c);
              if (!server::campaign_load(q.game, q.progs, q.options, from, "solo", q.error))
                return false;
              q.entered_ = q.game.history.size();
              return true;
            },
            [](void* c) { return self(c).end(); },
            [](void* c) { return self(c).error; },
            [](void* c, Vec3f at) { return self(c).stand(at); }};
  }

  bool look(sb::SoloView& v) {
    server::QcServer* s = server::qc_of(game.server);
    if (s == nullptr) return false;
    if (s != read_for_) {  // a level entered or loaded: its map's own places read once
      read_for_ = s;
      strings_.clear();
      server::apply_settings(*s);  // a level may set its own gravity as it begins
      bodies_.body = sb::way_walker(s->sv.set.move);
      bodies_.body.deepest = 2048;  // a level may end down a shaft deeper than most floors lie
    }
    bodies_.clear(s->sv.edicts[1].origin);
    sb::map_world(s->sv.models[1], bodies_.world);
    bodies_.unbarred = bodies_.world;
    const sh::Edict& p = s->sv.edicts[1];
    for (int e = s->sv.set.maxclients + 1; e < s->sv.num_edicts; e++)
      if (!s->sv.edicts[static_cast<size_t>(e)].free) read(*s, e);

    v.now = s->sv.time;
    v.way = bodies_.level();
    v.body = bodies_.body;
    for (sb::SoloThing& t : bodies_.things)
      if (t.work == sb::SoloWork::shot) t.mark = sb::solo_open_side(v.way, t.lo, t.hi);
    v.things = bodies_.things;
    sb::Stats carried;
    const sb::BotArsenal& arsenal = bots::first_arsenal();
    carried.arsenal = &arsenal;
    arsenal.read(s->world.clients[0].numbers, carried);
    v.guns = {guns_, sb::solo_guns(carried, guns_)};
    v.ctx = s;
    v.meets = [](const void* ctx, Vec3f from, Vec3f to) {
      const auto& sv = static_cast<const server::QcServer*>(ctx)->sv;
      const sh::HullTrace t = sh::trace_move(sv, from, {}, {}, to, sh::kTraceNormal, 1);
      if (t.fraction >= 1 && !t.startsolid) return sb::kSoloNobody;
      return t.ent > 0 ? static_cast<int32_t>(t.ent) : sb::kSoloWalls;
    };

    sb::SoloSelf& me = v.me;
    me = {};
    me.at = p.origin;
    me.velocity = p.velocity;
    me.eyes = p.view_ofs.z != 0 ? p.view_ofs.z : 22;
    const Vec3f view = p.fixangle ? p.angles : p.v_angle;
    me.yaw = view.y;
    me.pitch = view.x;
    me.health = p.health;
    me.armour = s->world.clients[0].numbers.armour;
    me.most_armour = 200;
    me.ground = (p.flags & sh::kFlagOnGround) != 0;
    me.water = p.waterlevel >= 2;
    me.under = p.waterlevel >= 3;
    me.dead = p.health <= 0;
    me.held = p.movetype == sh::kMovetypeNone;
    me.gun = carried.weapon;
    if (me.ground && p.groundentity > 0) me.on = p.groundentity;
    hurt.see(v, struck_by(*s));
    return true;
  }

  // Him somewhere else, for a look at what can be got to from there, or a run begun there.
  bool stand(Vec3f at) {
    server::QcServer* s = server::qc_of(game.server);
    if (s == nullptr) return false;
    sh::Edict& p = s->sv.edicts[1];
    p.origin = at;
    p.velocity = {};
    sh::link_edict(s->sv, 1, false);
    return true;
  }

  // The map's name, and what the level's rules count.
  [[nodiscard]] const std::string& map() const { return game.map.name; }
  [[nodiscard]] server::CampaignStats stats() const {
    const server::QcServer* s = server::qc_of(game.server);
    return s != nullptr ? server::campaign_stats(*s) : server::CampaignStats{};
  }

 private:
  using Kind = sb::SoloKind;
  using Work = sb::SoloWork;
  using State = sb::SoloState;
  using Give = sb::SoloGive;
  static constexpr int kMsec = 14;
  static constexpr int kSilver = 131072, kGold = 262144;             // the keys' bits of `items`
  enum Mover : uint8_t { kTop = 0, kBottom, kUp, kDown, kWaiting };  // the rules' `state`

  static SoloQ1& self(void* c) { return *static_cast<SoloQ1*>(c); }

  [[nodiscard]] float number(server::QcServer& s, int e, const char* field) const {
    return ge::quakec::as_float(*word(s, e, field));
  }
  [[nodiscard]] int entity(server::QcServer& s, int e, const char* field) const {
    return ge::quakec::entity_number(s.q.vm, static_cast<int32_t>(*word(s, e, field)));
  }
  [[nodiscard]] Vec3f place(server::QcServer& s, int e, const char* field) const {
    const uint32_t* w = word(s, e, field);
    return {ge::quakec::as_float(w[0]), ge::quakec::as_float(w[1]), ge::quakec::as_float(w[2])};
  }
  [[nodiscard]] uint32_t* word(server::QcServer& s, int e, const char* field) const {
    return ge::quakec::entity_field(s.q.vm, e, ge::quakec::find_field(progs, field)->offset);
  }
  [[nodiscard]] std::string_view text(server::QcServer& s, int e, const char* field) const {
    const char* t = ge::quakec::vm_string(s.q.vm, static_cast<int32_t>(*word(s, e, field)));
    return t != nullptr ? t : "";
  }
  static bool starts(std::string_view s, std::string_view with) { return s.starts_with(with); }

  // Entity `e` as a solid of the search's: where it stands now.
  static sh::Solid solid_of(const server::QcServer& s, int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    sh::Solid out;
    out.origin = d.origin;
    out.mins = d.mins;
    out.maxs = d.maxs;
    out.kind = sh::SolidKind::box;
    if (d.solid == sh::kSolidBsp) {
      const sh::BrushModel& m = s.sv.models[static_cast<size_t>(d.modelindex)];
      out.kind = sh::SolidKind::brush;
      out.point_hull = m.hulls[0];
      out.clip_hull = m.hulls[1];
    }
    return out;
  }

  // A row begun with what every entity has.
  sb::SoloThing row(server::QcServer& s, int e, Kind kind) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    sb::SoloThing t;
    t.id = e;
    t.kind = kind;
    t.lo = d.origin + d.mins;
    t.hi = d.origin + d.maxs;
    t.mark = (t.lo + t.hi) * 0.5f;
    t.velocity = d.velocity;
    t.health = d.health;
    t.name = text(s, e, "targetname");
    t.target = text(s, e, "target");
    t.sort = text(s, e, "classname");
    return t;
  }

  void read(server::QcServer& s, int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    const std::string_view name = text(s, e, "classname");
    if ((d.flags & sh::kFlagMonster) != 0)
      monster(s, e);
    else if (starts(name, "func_door"))
      door(s, e);
    else if (name == "func_plat")
      lift(s, e);
    else if (name == "func_button")
      button(s, e);
    else if (name == "func_train")
      train(s, e);
    else if (starts(name, "item_") || starts(name, "weapon_"))
      prize(s, e);
    else if (starts(name, "trigger_"))
      trigger(s, e);
    else if (d.solid == sh::kSolidBsp || d.solid == sh::kSolidBbox)
      still(s, e);
  }

  // A wall that is a model of its own, a box that blows up.
  void still(server::QcServer& s, int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.owner == 1 || d.velocity.x != 0 || d.velocity.y != 0 || d.velocity.z != 0) return;
    bodies_.floor(row(s, e, Kind::wall), solid_of(s, e));
  }

  void monster(server::QcServer& s, int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.health <= 0 || d.solid == sh::kSolidNot) return;
    const sb::BotArsenal& arsenal = bots::first_arsenal();
    const std::string_view model = text(s, e, "model");
    sb::SoloThing t = row(s, e, Kind::foe);
    if (arsenal.monster != nullptr && arsenal.monster(model) == 3) t.kind = Kind::ally;
    t.keep_off = arsenal.keep_off != nullptr ? arsenal.keep_off(model) : 0;
    if (const sb::BotArsenal& other = bots::q2_arsenal(); t.keep_off <= 0 && other.keep_off)
      t.keep_off = other.keep_off(model);  // a guest of Quake II's (solo_guests.hpp)
    t.blast_only = arsenal.blast_only != nullptr && arsenal.blast_only(model);
    t.awake = entity(s, e, "enemy") != 0;
    if (t.sort == "monster_lent") t.sort = text(s, e, "lent");  // a guest by its own name
    bodies_.things.push_back(t);
  }

  // Whether a field of a door's group opens it to whoever comes near.
  [[nodiscard]] bool has_field(server::QcServer& s, int master) const {
    for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
      if (!d.free && d.solid == sh::kSolidTrigger && d.owner == master) return true;
    }
    return false;
  }

  void door(server::QcServer& s, int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.solid != sh::kSolidBsp) return;
    sb::SoloThing t = row(s, e, Kind::door);
    const bool secret = starts(t.sort, "func_door_secret");
    const int master = secret ? e : d.owner;
    const Vec3f home = secret ? Vec3f{} : place(s, e, "pos1");
    const bool moves = d.velocity.x != 0 || d.velocity.y != 0 || d.velocity.z != 0;
    const Vec3f off = d.origin - home;
    const bool shut = !moves && sh::dot(off, off) < 1;
    const auto state = static_cast<int>(number(s, e, "state"));
    t.state = moves ? State::going : shut ? State::ready : State::done;
    if (number(s, e, "takedamage") != 0)
      t.work = Work::shot;
    else if (master > 0 && has_field(s, master))
      t.work = Work::touch;
    const auto flags = static_cast<int>(number(s, master > 0 ? master : e, "spawnflags"));
    if (!secret && (flags & 24) != 0) {
      const bool silver = (flags & 16) != 0;
      const auto has = static_cast<int>(s.world.clients[0].numbers.items);
      if ((has & (silver ? kSilver : kGold)) == 0) t.needs = silver ? "item_key1" : "item_key2";
    }
    // The group's name is on any of its doors.
    if (!secret && t.name.empty() && t.work == Work::none && master > 0)
      for (int o = s.sv.set.maxclients + 1; o < s.sv.num_edicts && t.name.empty(); o++) {
        const sh::Edict& other = s.sv.edicts[static_cast<size_t>(o)];
        if (!other.free && other.owner == master && other.solid == sh::kSolidBsp)
          t.name = text(s, o, "targetname");
      }
    const bool opens = t.work != Work::none && t.needs.empty();
    if (moves)
      bodies_.moving(t, home + d.mins, home + d.maxs, secret || state == kUp);
    else if (shut && opens)
      bodies_.opens(t, t.work == Work::shot ? 2.f : 0.6f);
    else if (shut)
      bodies_.shut(t, solid_of(s, e));
    else
      bodies_.floor(t, solid_of(s, e));
    bodies_.things.push_back(t);
  }

  void button(server::QcServer& s, int e) {
    sb::SoloThing t = row(s, e, Kind::lever);
    const auto state = static_cast<int>(number(s, e, "state"));
    const bool shot = number(s, e, "max_health") > 0;
    const Vec3f off = s.sv.edicts[static_cast<size_t>(e)].origin - place(s, e, "pos1");
    const bool home = sh::dot(off, off) < 1;
    t.work = shot ? Work::shot : Work::touch;
    t.state = home ? State::ready : State::going;
    if (state == kTop && number(s, e, "wait") < 0) t.state = State::done;
    bodies_.floor(t, solid_of(s, e));
    bodies_.things.push_back(t);
  }

  void lift(server::QcServer& s, int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    sb::SoloThing t = row(s, e, Kind::lift);
    const auto state = static_cast<int>(number(s, e, "state"));
    t.work = Work::touch;
    t.state = state == kBottom                     ? State::ready
              : state == kTop || state == kWaiting ? State::done
                                                   : State::going;
    if (t.state == State::going)
      bodies_.away(e);
    else
      bodies_.floor(t, solid_of(s, e));
    if (state != kWaiting) {
      const Vec3f top = place(s, e, "pos1"), foot = place(s, e, "pos2");
      const float speed = std::max(number(s, e, "speed"), 1.f);
      bodies_.carry(e, foot + d.mins, foot + d.maxs, top.z + d.maxs.z,
                    (top.z - foot.z) / speed + 1);
    }
    bodies_.things.push_back(t);
  }

  // A floor that goes round by itself: there only while it rests.
  void train(server::QcServer& s, int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.solid != sh::kSolidBsp) return;
    sb::SoloThing t = row(s, e, Kind::lift);
    const bool moves = d.velocity.x != 0 || d.velocity.y != 0 || d.velocity.z != 0;
    t.state = moves ? State::going : State::ready;
    if (moves)
      bodies_.away(e);
    else
      bodies_.floor(t, solid_of(s, e));
    bodies_.things.push_back(t);
  }

  void prize(server::QcServer& s, int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    sb::SoloThing t = row(s, e, Kind::prize);
    const std::string_view name = t.sort;
    t.work = Work::touch;
    t.state = d.solid == sh::kSolidTrigger ? State::ready : State::off;
    t.lo = d.absmin;
    t.hi = d.absmax;
    t.give = Give::other;
    const auto flags = static_cast<int>(number(s, e, "spawnflags"));
    const struct {
      std::string_view name;
      Give give;
      float amount;
      int32_t gun;
    } kinds[] = {
        {"item_armor1", Give::armour, 100, 0},        {"item_armor2", Give::armour, 150, 0},
        {"item_armorInv", Give::armour, 200, 0},      {"item_shells", Give::rounds, 20, 1 | 2},
        {"item_spikes", Give::rounds, 25, 4 | 8},     {"item_rockets", Give::rounds, 5, 16 | 32},
        {"item_cells", Give::rounds, 6, 64},          {"weapon_supershotgun", Give::gun, 5, 2},
        {"weapon_nailgun", Give::gun, 30, 4},         {"weapon_supernailgun", Give::gun, 30, 8},
        {"weapon_grenadelauncher", Give::gun, 5, 16}, {"weapon_rocketlauncher", Give::gun, 5, 32},
        {"weapon_lightning", Give::gun, 15, 64},
    };
    if (name == "item_health") {
      t.give = Give::health;
      t.amount = (flags & 2) != 0 ? 100.f : (flags & 1) != 0 ? 15.f : 25.f;
    }
    for (const auto& k : kinds)
      if (name == k.name) t.give = k.give, t.amount = k.amount, t.gun = k.gun;
    if (starts(name, "item_key")) {
      t.give = Give::key;
      t.name = name;  // what a door asks for it by
    }
    bodies_.things.push_back(t);
  }

  void trigger(server::QcServer& s, int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    const std::string_view name = text(s, e, "classname");
    if (name == "trigger_monsterjump" || name == "trigger_setskill" || name == "trigger_push")
      return;
    if (name == "trigger_hurt") {
      const float dmg = number(s, e, "dmg");
      bodies_.zones.push_back({d.absmin, d.absmax, dmg >= 40 ? sb::kWayNever : 1 + dmg * 0.3f, e,
                               sb::WayZoneKind::risk});
      return;
    }
    sb::SoloThing t = row(s, e, name == "trigger_changelevel" ? Kind::exit : Kind::zone);
    if (name == "trigger_teleport") {
      for (int o = s.sv.set.maxclients + 1; o < s.sv.num_edicts; o++) {
        if (s.sv.edicts[static_cast<size_t>(o)].free || t.target.empty() ||
            text(s, o, "targetname") != t.target)
          continue;
        bodies_.carries.push_back(
            {d.absmin, d.absmax, s.sv.edicts[static_cast<size_t>(o)].origin, 0.2f, -1});
        break;
      }
      return;
    }
    if (t.kind == Kind::exit) t.also = text(s, e, "map");
    const bool shot = number(s, e, "takedamage") != 0;
    if (shot) {
      t.work = Work::shot;
      bodies_.floor(t, solid_of(s, e));
    } else if (d.solid == sh::kSolidTrigger) {
      t.work = Work::touch;
    }
    if (d.nextthink > static_cast<float>(s.sv.time)) t.state = State::going;
    bodies_.things.push_back(t);
  }

  bool play(const sb::SoloKeys& keys, int msec) {
    sh::MoveCmd cmd = sb::way_command(keys, bodies_.body, msec);
    if (keys.fire) cmd.buttons |= sh::kButtonAttack;
    const server::QcServer* s = server::qc_of(game.server);
    if (keys.gun > 0 && s != nullptr &&
        static_cast<int32_t>(s->world.clients[0].numbers.weapon) != bit_of(keys.gun))
      cmd.impulse = static_cast<uint8_t>(keys.gun);
    return send(cmd);
  }
  [[nodiscard]] int32_t bit_of(int number) const {
    for (const sb::SoloGun& g : guns_)
      if (g.row != nullptr && g.row->number == number) return g.row->bit;
    return 0;
  }

  bool send(const sh::MoveCmd& cmd) {
    sh::Packet p;
    p.client = 0;
    p.sequence = ++sequence_;
    sent_[0] = sent_[1];
    sent_[1] = sent_[2];
    sent_[2] = cmd;
    for (int i = 0; i < 3; i++) p.cmds[i] = sent_[i];
    if (!server::campaign_frame(game, &p, 1, error)) return false;
    server::clear_frame(game.server.common->out);
    return true;
  }

  sb::SoloEnd end() {
    if (game.history.size() != entered_) return sb::SoloEnd::out;
    const server::QcServer* s = server::qc_of(game.server);
    const ge::quakec::Def* over = ge::quakec::find_global(progs, "intermission_running");
    const bool out = s != nullptr && over != nullptr &&
                     ge::quakec::as_float(s->q.vm.globals[static_cast<size_t>(over->offset)]) != 0;
    return out ? sb::SoloEnd::out : sb::SoloEnd::plays_on;
  }

  // Whose blow the rules dealt last (an entity's number).
  [[nodiscard]] int32_t struck_by(server::QcServer& s) const {
    const ge::quakec::Def* by = ge::quakec::find_global(progs, "damage_attacker");
    if (by == nullptr) return -1;
    return ge::quakec::entity_number(
        s.q.vm, static_cast<int32_t>(s.q.vm.globals[static_cast<size_t>(by->offset)]));
  }

  size_t entered_ = 0;
  uint32_t sequence_ = 0;
  sh::MoveCmd sent_[3];
  const server::QcServer* read_for_ = nullptr;
  std::vector<std::string> strings_;
  SoloBodies bodies_;
  sb::SoloGun guns_[8];
};

}  // namespace shooters_edge::labs
