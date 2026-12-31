// ge:summary A fighter's world rebuilt from what its QuakeWorld client was sent, for any server
// ge:keywords client-mirror mirror_update put show item_box prediction water_level mod-bots figures
// ge:skill bots net shooter
#include "bot/q1/mirror.hpp"

#include <algorithm>
#include <cstdlib>

#include "bot/brain/ctf_map.hpp"
#include "shooter/entity.hpp"
#include "shooter/pmove.hpp"
#include "shooter/predict.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_kinds.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace {

// The protocol's stats, by number.
constexpr int kStatHealth = 0, kStatArmour = 4, kStatShells = 6, kStatNails = 7, kStatRockets = 8,
              kStatCells = 9, kStatActiveWeapon = 10, kStatItems = 15;
// The item bits that name the armour worn, and the share of a blow each takes.
constexpr int32_t kItArmour1 = 8192, kItArmour2 = 16384, kItArmour3 = 32768;

bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

// The player figure's death frames: a body on the floor is no player to fight.
constexpr int kFigureDeathFirst = 41, kFigureDeathLast = 102;

// The player slots: the server info's `maxclients`, else every number below the first entity the
// signon's baselines name (the players come first; a packet's entities are never players).
int maxclients_of(const QwClientEnd& c) {
  const int n = std::atoi(info_get(c.serverinfo, "maxclients").c_str());
  if (n >= 1 && n <= sh::kMaxClients) return n;
  for (const EntityState& b : c.baselines)
    if (b.number > 0 && b.modelindex > 0) return std::clamp(b.number - 1, 1, sh::kMaxClients);
  return sh::kMaxClients;
}

// The submodel the model list's entry `i` names: the list's first is the map itself (0), "*3" is
// 3; -1 for any other model.
int submodel_of(const std::string& name, size_t i) {
  if (i == 1) return 0;
  if (name.size() >= 2 && name[0] == '*') return std::atoi(name.c_str() + 1);
  return -1;
}

// A monster's figure (its kind by its model, q1_monster_kinds.hpp): flagged as one, solid while it
// stands and fights, down and not solid on a frame of its deaths, as the server has it. Its body
// is left out of the mirror's traces: its box is the server's to clip.
void mark_monster(sh::Edict& d, const std::string& model, int frame) {
  for (const ge::classic::Q1MonsterKind& k : ge::classic::kQ1Monsters) {
    if (k.model != model) continue;
    const auto f = static_cast<float>(frame);
    const bool down =
        (k.death_frames.set() && f >= k.death_frames.first && f <= k.death_frames.last) ||
        (k.death2.set() && f >= k.death2.first && f <= k.death2.last);
    d.flags |= sh::kFlagMonster;
    d.solid = down ? sh::kSolidNot : sh::kSolidSlidebox;
    d.health = down ? 0 : k.health;
    return;
  }
}

void put(ClientMirror& m, int e, const sh::Vec3f& origin, const sh::Vec3f& angles, int modelindex,
         float health, int frame = 0) {
  sh::Server& sv = m.s.sv;
  sh::Edict& d = sv.edicts[static_cast<size_t>(e)];
  d.free = false;
  d.origin = origin;
  d.angles = angles;
  d.modelindex = modelindex;
  d.health = health;
  d.flags = 0;
  d.solid = sh::kSolidNot;
  const std::string& name = static_cast<size_t>(modelindex) < m.s.models.size()
                                ? m.s.models[static_cast<size_t>(modelindex)]
                                : std::string();
  if (e <= sv.set.maxclients) {
    d.mins = sh::kPlayerMins;
    d.maxs = sh::kPlayerMaxs;
  } else if (!name.empty() && name[0] == '*' &&
             static_cast<size_t>(modelindex) < sv.models.size()) {
    // A brush entity: its model's bounds, linked so a trace meets it as the server's would.
    d.solid = sh::kSolidBsp;
    sh::set_brush_model(sv, e, modelindex);
  } else {
    item_box(name, d.mins, d.maxs);
  }
  d.size = d.maxs - d.mins;
  d.absmin = d.origin + d.mins;
  d.absmax = d.origin + d.maxs;
  if (d.solid != sh::kSolidNot) {
    sh::link_edict(sv, e, false);
    m.linked.push_back(e);
  }
  if (e > sv.set.maxclients && d.solid == sh::kSolidNot) mark_monster(d, name, frame);
  if (e >= sv.num_edicts) sv.num_edicts = e + 1;
}

// The world entity row the rules show, off the edict.
void show(sh::WorldEntity& w, const sh::Edict& d) {
  w.free = d.free;
  w.origin = d.origin;
  w.angles = d.angles;
  w.velocity = d.velocity;
  w.mins = d.mins;
  w.maxs = d.maxs;
  w.absmin = d.absmin;
  w.absmax = d.absmax;
  w.view_angles = d.v_angle;
  w.flags = d.flags;
  w.waterlevel = d.waterlevel;
  w.modelindex = d.modelindex;
  w.health = d.health;
}

// The brush models where the newest frame put them, for the prediction's world.
void movers_of(const ClientMirror& m, const ClientFrame& f, std::vector<sh::ClientModel>& out) {
  out.clear();
  for (const EntityState& e : f.ents) {
    if (e.modelindex <= 0 || static_cast<size_t>(e.modelindex) >= m.s.models.size()) continue;
    const std::string& name = m.s.models[static_cast<size_t>(e.modelindex)];
    if (name.size() < 2 || name[0] != '*') continue;
    const int k = std::atoi(name.c_str() + 1);
    if (k > 0 && static_cast<size_t>(k) < m.map_models.size())
      out.push_back({&m.map_models[static_cast<size_t>(k)], e.origin, {}, 1e30f});
  }
}

}  // namespace

void item_box(const std::string& model, sh::Vec3f& mins, sh::Vec3f& maxs) {
  if (starts(model, "maps/b_")) {
    mins = {0, 0, 0};
    maxs = {32, 32, 56};
  } else if (model == "progs/quaddama.mdl" || model == "progs/invulner.mdl" ||
             model == "progs/invisibl.mdl" || model == "progs/suit.mdl") {
    mins = {-16, -16, -24};
    maxs = {16, 16, 32};
  } else {
    mins = {-16, -16, 0};
    maxs = {16, 16, 56};
  }
}

bool mirror_start(ClientMirror& m, const std::vector<sh::BrushModel>& models, const QwClientEnd& c,
                  std::string& error) {
  if (models.empty()) {
    error = "the map the server named (" +
            (c.models.size() > 1 ? c.models[1] : std::string("none yet")) + ") is not loaded";
    return false;
  }
  m.map_models = models;
  m.figure_slot.clear();  // a new map's entities are numbered anew
  m.s.models = c.models;
  m.s.sounds = c.sounds;
  m.s.map_name = c.level;
  m.s.world.map_name = c.level;
  m.s.world.models = c.models;
  m.s.world.sounds = c.sounds;
  m.sound_names = c.sounds;
  // The brush models by the client's model list: the world at 1, `*k` at its index.
  std::vector<sh::BrushModel> by_index;
  for (size_t i = 1; i < c.models.size(); i++) {
    const int k = submodel_of(c.models[i], i);
    if (i == 1 && !starts(c.models[i], "maps/")) {
      error = "mirror_start: the model list's first model is '" + c.models[i] + "', not a map";
      return false;
    }
    if (k >= static_cast<int>(models.size())) {
      error = "mirror_start: the server names model " + c.models[i] + " but the map file has " +
              std::to_string(models.size() - 1) + " submodels: your copy of " + c.models[1] +
              " differs from the server's";
      return false;
    }
    by_index.push_back(k >= 0 ? models[static_cast<size_t>(k)] : sh::BrushModel{});
  }
  if (by_index.empty()) {
    error = "mirror_start: the server has not sent its model list yet";
    return false;
  }
  sh::ServerSettings set;
  set.maxclients = maxclients_of(c);
  set.max_edicts = sh::kMaxEdicts;
  set.move = client_move_settings(c);
  sh::create_server(m.s.sv, set, by_index, sh::Program{});
  m.s.world.max_clients = set.maxclients;
  m.s.world.entities.assign(m.s.sv.edicts.size(), sh::WorldEntity{});
  m.linked.clear();
  return true;
}

void mirror_update(ClientMirror& m, const QwClientEnd& c) {
  sh::Server& sv = m.s.sv;
  m.updates++;
  sv.time = c.now;
  m.s.world.time = c.now;
  for (const int e : m.linked) sh::unlink_edict(sv, e);
  m.linked.clear();
  for (int e = 1; e < sv.num_edicts; e++) {
    sv.edicts[static_cast<size_t>(e)].free = true;
    sv.edicts[static_cast<size_t>(e)].modelindex = 0;
  }
  sv.num_edicts = sv.set.maxclients + 1;

  // The user infos and the frags.
  for (int i = 0; i < sv.set.maxclients; i++) {
    const std::string& info = c.userinfos[i];
    const bool spectator = !info_get(info, "*spectator").empty();
    sv.clients[static_cast<size_t>(i)].active = !info.empty() && !spectator;
    sv.clients[static_cast<size_t>(i)].spectator = spectator;
    sh::WorldClient& w = m.s.world.clients[i];
    w.active = !info.empty();
    w.spectator = spectator;
    w.name = info_get(info, "name");
    w.numbers = {};
    w.numbers.frags = static_cast<float>(c.frags[i]);
  }

  // The newest frame's entities (and, with `baselines`, the rest at their baselines).
  const ClientFrame* f = nullptr;
  if (c.valid_frame >= 0) {
    const ClientFrame& vf = c.ring[c.valid_frame & 63];
    if (vf.valid && vf.sequence == static_cast<uint32_t>(c.valid_frame)) f = &vf;
  }
  m.entities_sent = 0;
  if (f != nullptr && !m.at_rest) {
    for (const EntityState& e : f->ents) {
      if (e.number <= sv.set.maxclients || e.number >= static_cast<int>(sv.edicts.size())) continue;
      put(m, e.number, e.origin, e.angles, e.modelindex, 0, e.frame);
      m.entities_sent++;
    }
  }
  if (m.baselines) {
    for (const EntityState& b : c.baselines) {
      if (b.number <= sv.set.maxclients || b.number >= static_cast<int>(sv.edicts.size()) ||
          b.modelindex == 0 || !sv.edicts[static_cast<size_t>(b.number)].free)
        continue;
      put(m, b.number, b.origin, b.angles, b.modelindex, 0, b.frame);
    }
  }

  // The players the newest packet carried: the client's own always is.
  const int me = c.playernum;
  const double newest = me >= 0 && c.player_seen[me] ? c.player_at[me] : -1;
  int player_model = 0;
  for (size_t i = 1; i < m.s.models.size(); i++)
    if (m.s.models[i] == "progs/player.mdl") player_model = static_cast<int>(i);
  m.players_sent = 0;
  for (int i = 0; i < sv.set.maxclients && newest >= 0; i++) {
    if (!c.player_seen[i] || c.player_at[i] < newest || !sv.clients[static_cast<size_t>(i)].active)
      continue;
    const PlayerState& p = c.players[i];
    const int model = p.modelindex != 0 ? p.modelindex : player_model;
    const float health =
        i == me ? static_cast<float>(c.stats[kStatHealth]) : (p.dead ? 0.f : 100.f);
    const sh::Vec3f view =
        i == me ? sh::Vec3f{c.set_angles[0], c.set_angles[1], c.set_angles[2]} : p.command.angles;
    put(m, i + 1, p.origin, {-view.x / 3, view.y, view.z}, model, health);
    sh::Edict& d = sv.edicts[static_cast<size_t>(i) + 1];
    d.v_angle = view;
    d.velocity = p.velocity;
    if (p.onground) d.flags |= sh::kFlagOnGround;
    m.players_sent++;
  }

  // Players a mod draws as entities of their own (bots with no client behind them): the player's
  // figure past the client slots, its colour map naming the scoreboard slot (colormap - 1). The
  // speed is the change of place since the last time that slot's figure was seen.
  // A mod seats its bots from the top of the scoreboard's slots, past the server's `maxclients`:
  // the slots then reach the highest one seen.
  m.figures.resize(static_cast<size_t>(sh::kMaxClients));
  // The living first: a corpse keeps its owner's colour map, and he is the figure on its feet, not
  // the one he left behind (a bot come back near its body was taken for the body, never seen).
  const auto lies = [](const EntityState& e) {
    return e.frame >= kFigureDeathFirst && e.frame <= kFigureDeathLast;
  };
  for (const bool corpses : {false, true}) {
    if (f == nullptr || player_model == 0) break;
    for (const EntityState& e : f->ents) {
      const int slot = e.colormap - 1;
      if (lies(e) != corpses || e.modelindex != player_model || e.number <= sh::kMaxClients ||
          slot < 0 || slot >= sh::kMaxClients || slot == me)
        continue;
      if (slot >= sv.set.maxclients) {
        for (int k = sv.set.maxclients; k <= slot; k++) {
          sv.edicts[static_cast<size_t>(k) + 1].free = true;
          m.s.world.clients[k].name = info_get(c.userinfos[k], "name");
          m.s.world.clients[k].numbers.frags = static_cast<float>(c.frags[k]);
        }
        sv.set.maxclients = slot + 1;
        sv.clients.resize(static_cast<size_t>(sv.set.maxclients));
        m.s.world.max_clients = sv.set.maxclients;
        if (sv.num_edicts < slot + 2) sv.num_edicts = slot + 2;
      }
      if (!sv.edicts[static_cast<size_t>(slot) + 1].free) continue;
      const bool dead = lies(e);
      if (static_cast<size_t>(e.number) >= m.figure_slot.size())
        m.figure_slot.resize(static_cast<size_t>(e.number) + 1, -1);
      m.figure_slot[static_cast<size_t>(e.number)] = slot;
      // The entity itself leaves the walk: the figure stands in the slot's own entity.
      sv.edicts[static_cast<size_t>(e.number)].free = true;
      sv.edicts[static_cast<size_t>(e.number)].modelindex = 0;
      put(m, slot + 1, e.origin, e.angles, player_model, dead ? 0.f : 100.f);
      sh::Edict& d = sv.edicts[static_cast<size_t>(slot) + 1];
      d.v_angle = {-e.angles.x * 3, e.angles.y, e.angles.z};
      ClientMirror::FigureSeen& seen = m.figures[static_cast<size_t>(slot)];
      const double dt = c.now - seen.at;
      d.velocity = seen.at >= 0 && dt > 0 && dt < 0.5
                       ? (e.origin - seen.origin) * static_cast<float>(1.0 / dt)
                       : sh::Vec3f{};
      if (dt > 0) seen = {c.now, e.origin};
      sv.clients[static_cast<size_t>(slot)].active = true;
      m.s.world.clients[slot].active = true;
      m.players_sent++;
    }
  }

  // The client's own player, run forward to now.
  if (me >= 0 && newest >= 0 && me < sv.set.maxclients) {
    sh::Edict& d = sv.edicts[static_cast<size_t>(me) + 1];
    d.maxspeed = client_move_settings(c).maxspeed;
    const uint32_t acked = c.ch.incoming_acknowledged;
    if (m.predict && f != nullptr && acked != 0 && !m.map_models.empty()) {
      sh::MoveCmd cmds[64];
      int count = 0;
      for (uint32_t q = acked + 1; q < c.ch.outgoing_sequence && count < 64; q++)
        if (c.sent_seq[q & 63] == q) cmds[count++] = c.sent[q & 63];
      std::vector<sh::ClientModel> movers;
      movers_of(m, *f, movers);
      std::vector<sh::Vec3f> others;
      for (int i = 0; i < sv.set.maxclients; i++)
        if (i != me && !sv.edicts[static_cast<size_t>(i) + 1].free && c.players[i].dead == false)
          others.push_back(sv.edicts[static_cast<size_t>(i) + 1].origin);
      sh::MoveWorld world;
      sh::client_world(m.map_models[0], movers.data(), static_cast<int>(movers.size()),
                       others.data(), static_cast<int>(others.size()), world);
      const sh::MoveState ahead = sh::predict_player(client_net_player(c.players[me]), cmds, count,
                                                     client_move_settings(c), world);
      d.origin = ahead.origin;
      d.velocity = ahead.velocity;
      // The depth at the predicted place, whether or not a command ran since the server's state
      // (the move sets it only as it runs one).
      d.waterlevel = sh::water_level(world, ahead.origin);
      d.flags = ahead.ground >= 0 ? (d.flags | sh::kFlagOnGround) : (d.flags & ~sh::kFlagOnGround);
      d.absmin = d.origin + d.mins;
      d.absmax = d.origin + d.maxs;
      m.predicted++;
    }
    // Its stats.
    sh::PlayerNumbers& n = m.s.world.clients[me].numbers;
    n.health = static_cast<float>(c.stats[kStatHealth]);
    n.armour = static_cast<float>(c.stats[kStatArmour]);
    const int32_t items = c.stats[kStatItems];
    n.armour_type = (items & kItArmour3)   ? 0.8f
                    : (items & kItArmour2) ? 0.6f
                    : (items & kItArmour1) ? 0.3f
                                           : 0.f;
    n.ammo[0] = static_cast<float>(c.stats[kStatShells]);
    n.ammo[1] = static_cast<float>(c.stats[kStatNails]);
    n.ammo[2] = static_cast<float>(c.stats[kStatRockets]);
    n.ammo[3] = static_cast<float>(c.stats[kStatCells]);
    n.items = static_cast<float>(items);
    n.weapon = static_cast<float>(c.stats[kStatActiveWeapon]);
  }

  // The sounds this tick's packets started, each where the packet put it.
  sv.sound_count = 0;
  for (const ClientSound& h : c.heard) {
    if (sv.sound_count >= sh::kMaxSounds) break;
    sh::SoundEvent& se = sv.sounds[sv.sound_count++];
    se.ent = h.ent;
    // A figure's own entity: the sound is its slot's player's.
    if (h.ent > 0 && static_cast<size_t>(h.ent) < m.figure_slot.size() &&
        m.figure_slot[static_cast<size_t>(h.ent)] >= 0)
      se.ent = m.figure_slot[static_cast<size_t>(h.ent)] + 1;
    se.channel = h.channel;
    se.sample = h.sound >= 0 && static_cast<size_t>(h.sound) < m.sound_names.size()
                    ? m.sound_names[static_cast<size_t>(h.sound)].c_str()
                    : "";
    se.volume = h.volume;
    se.attenuation = h.attenuation;
    se.placed = true;
    se.at = h.origin;
    if (h.ent >= sv.num_edicts && h.ent < static_cast<int>(sv.edicts.size()))
      sv.num_edicts = h.ent + 1;
  }
  m.sounds_sent = sv.sound_count;
  // The hits the server told of: where each blow came from.
  m.hurt_from.clear();
  for (const ClientHurt& h : c.hurt) m.hurt_from.push_back(h.from);

  m.s.world.entity_count = sv.num_edicts;
  for (int e = 0; e < sv.num_edicts; e++)
    show(m.s.world.entities[static_cast<size_t>(e)], sv.edicts[static_cast<size_t>(e)]);
}

bool ClientMirror::start(const SquadMap& map, std::string& error) {
  ctf_read = {};
  ctf_read.prints_read = c->prints.size();  // the words said before this map are not its
  ctf_read.have_bases = ge::shooterbots::ctf_bases(map.map, ctf_read.bases);
  ctf = {};
  return mirror_start(*this, map.spec.models, *c, error);
}

void ClientMirror::update() {
  mirror_update(*this, *c);
  q1_read_ctf(*c, ctf_read, ctf);
}

bool q1_weapons_stay(const std::string& serverinfo) {
  const int mode = std::atoi(info_get(serverinfo, "deathmatch").c_str());
  const bool coop = std::atoi(info_get(serverinfo, "coop").c_str()) != 0;
  return mode == 2 || mode == 3 || mode == 5 || (mode == 0 && coop);
}

}  // namespace shooters_edge::net
