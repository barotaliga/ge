// The QC server's half of the rules' world: its lists copied at the map's start, its clients and
// every entity's row rewritten in place at the end of each frame.
//
// ge:summary The QC server filling the rules' world: lists at the start, rows every frame
// ge:keywords rules-world fill_world qc-server entity-rows player-numbers weapon-model
// ge:keywords item_back back_in respawn-time item-respawn weapon-prediction attack-finished
// ge:skill progs shooter
// ge:test tests/shooters_edge_rules_world_test.cpp
#include "shooters_edge/server/rules_world.hpp"

#include <algorithm>
#include <string_view>

#include "progs/vm.hpp"
#include "shooters_edge/q1/server/qc_server.hpp"

namespace shooters_edge::server {

namespace {

constexpr int kItemFlag = 256;  // the program's flag on an item lying about

float field(const QcServer& s, int e, int offset) {
  if (offset < 0) return 0;
  return pg::as_float(*pg::entity_field(s.q.vm, e, offset));
}

// The model list's index of a text value (a weapon model's name); 0 when empty or not listed.
// `was` is last frame's answer, checked first, so a held weapon costs one compare a frame.
int model_index_of(const QcServer& s, int32_t text, int was) {
  const char* name = pg::vm_string(s.q.vm, text);
  if (name == nullptr || name[0] == 0) return 0;
  const auto at = static_cast<size_t>(was);
  if (was > 0 && at < s.models.size() && s.models[at] == name) return was;
  for (size_t i = 1; i < s.models.size(); i++)
    if (s.models[i] == name) return static_cast<int>(i);
  return 0;
}

// The user info's name, or nullptr.
const std::string* name_of(const ClientInfo& c) {
  for (const auto& [k, v] : c.userinfo)
    if (k == "name") return &v;
  return nullptr;
}

template <typename T>
void assign_if_changed(T& to, const T& from) {
  if (to != from) to = from;
}

// A program's shot in flight by its class name: "rocket" and "missile" explode, "grenade" bounces
// first, "spike" is a nail, "bolt" Quake II's blaster's; anything else is no shot.
WorldShot shot_of(const QcServer& s, int e) {
  const char* cn = pg::vm_string(
      s.q.vm, static_cast<int32_t>(*pg::entity_field(s.q.vm, e, s.q.layout->f.classname)));
  if (cn == nullptr || cn[0] == 0) return WorldShot::none;
  const std::string_view n(cn);
  if (n == "rocket" || n == "missile") return WorldShot::rocket;
  if (n == "grenade") return WorldShot::grenade;
  if (n == "spike") return WorldShot::nail;
  if (n == "bolt") return WorldShot::bolt;  // Quake II's blaster fired by our rules
  return WorldShot::none;
}

void fill_numbers(const QcServer& s, int slot, WorldClient& c) {
  const int e = slot + 1;
  const auto& f = s.q.layout->f;
  const auto& w = s.world_fields;
  PlayerNumbers& n = c.numbers;
  n.health = field(s, e, f.health);
  n.armour = field(s, e, w.armorvalue);
  n.armour_type = field(s, e, f.armortype);
  for (int k = 0; k < 4; k++) n.ammo[k] = field(s, e, w.ammo[k]);
  n.current_ammo = field(s, e, w.currentammo);
  n.weapon = field(s, e, w.weapon);
  n.weapon_frame = field(s, e, w.weaponframe);
  n.attack_finished = field(s, e, w.attack_finished);
  n.next_think = field(s, e, f.nextthink);
  n.impulse = static_cast<int>(field(s, e, f.impulse));
  n.items = field(s, e, f.items);
  n.items2 = s.q.fields.items2 >= 0 ? field(s, e, s.q.fields.items2) : 0;
  if (s.q.fields.stock[0] >= 0)  // the true stock kept apart from the status bar's four
    for (int k = 0; k < 7; k++) n.stock[k] = field(s, e, s.q.fields.stock[k]);
  n.view_z = field(s, e, f.view_ofs + 2);
  n.frags = field(s, e, f.frags);
  n.weapon_model = model_index_of(
      s, static_cast<int32_t>(*pg::entity_field(s.q.vm, e, f.weaponmodel)), n.weapon_model);
}

// An item a program took away until its respawn (`back_in`, `back_model`): hidden (its model not
// shown), flagged an item, held by no one (the big health box drains its taker first, ticking a
// second at a time), and set to think again later: that think brings it back.
void item_back(const QcServer& s, int e, WorldEntity& r) {
  r.back_in = -1;
  r.back_model = 0;
  if (e <= sh::kMaxClients || r.free || r.modelindex != 0) return;
  const auto& f = s.q.layout->f;
  if ((static_cast<int>(field(s, e, f.flags)) & kItemFlag) == 0) return;
  if (f.owner >= 0 && *pg::entity_field(s.q.vm, e, f.owner) != 0) return;
  const double in = static_cast<double>(field(s, e, f.nextthink)) - s.sv.time;
  if (!(in > 0)) return;
  int model = static_cast<int>(field(s, e, f.modelindex));  // a hidden model text keeps it
  if (model <= 0 && f.model >= 0)  // or the text kept and the index cleared
    model = model_index_of(s, static_cast<int32_t>(*pg::entity_field(s.q.vm, e, f.model)), 0);
  if (model <= 0 || static_cast<size_t>(model) >= s.models.size()) return;
  r.back_in = static_cast<float>(in);
  r.back_model = model;
}

}  // namespace

bool model_shown(const QcServer& s, int e) {
  if (field(s, e, s.q.layout->f.modelindex) == 0) return false;
  const char* text = pg::vm_string(
      s.q.vm, static_cast<int32_t>(*pg::entity_field(s.q.vm, e, s.q.layout->f.model)));
  return text != nullptr && text[0] != 0;
}

float entity_alpha(const QcServer& s, int e) {
  const float a = field(s, e, s.world_fields.alpha);
  if (a > 0) return a > 1 ? 1.0f : a;
  const pg::EntityExtras& x = s.extras[static_cast<size_t>(e)];
  return x.has_alpha ? x.alpha : 1.0f;
}

WorldStatic world_static(const StaticEntity& st) {
  WorldStatic w{st.modelindex,
                static_cast<int>(st.frame),
                static_cast<int>(st.colormap),
                static_cast<int>(st.skin),
                st.origin,
                st.angles,
                st.extras.has_alpha ? st.extras.alpha : 1.0f};
  if (st.extras.has_colormod)
    for (int i = 0; i < 3; i++) w.colormod[i] = st.extras.colormod[i];
  w.scale = st.scale;
  return w;
}

float entity_scale(const QcServer& s, int e) {
  const float k = field(s, e, s.world_fields.scale);
  return k != 0 ? k : 1.0f;
}

void entity_colormod(const QcServer& s, int e, float out[3]) {
  const int at = s.world_fields.colormod;
  const float c[3] = {field(s, e, at), at < 0 ? 0 : field(s, e, at + 1),
                      at < 0 ? 0 : field(s, e, at + 2)};
  if (c[0] != 0 || c[1] != 0 || c[2] != 0) {
    for (int i = 0; i < 3; i++) out[i] = c[i];
    return;
  }
  const pg::EntityExtras& x = s.extras[static_cast<size_t>(e)];
  for (int i = 0; i < 3; i++) out[i] = x.has_colormod ? x.colormod[i] : 1.0f;
}

void fill_world(const QcServer& s, RulesWorld& w, bool full) {
  // Before the first map there is no program running and nothing to show.
  if (s.q.layout == nullptr || s.q.vm.globals.empty() || s.sv.edicts.empty()) return;
  if (full) {
    w.map_name = s.map_name;
    w.models = s.models;
    w.sounds = s.sounds;
    w.vwep = s.vwep;
    w.statics.clear();
    for (const StaticEntity& st : s.statics) w.statics.push_back(world_static(st));
    w.max_clients = s.sv.set.maxclients;
    w.weapon_frames = s.world_fields.weaponframe >= 0;
    w.items2 = s.q.fields.items2 >= 0;
    w.map_title.clear();
    {
      const char* title = pg::vm_string(
          s.q.vm, static_cast<int32_t>(*pg::entity_field(s.q.vm, 0, s.q.layout->f.message)));
      // A release that names its levels by key (`$map_...`) has them in its words too.
      if (title != nullptr) w.map_title = pg::resolve_key(s.opt.localized.get(), title);
    }
    w.entities.assign(static_cast<size_t>(s.sv.set.max_edicts), WorldEntity{});
    for (WorldClient& c : w.clients) c = WorldClient{};
  }
  for (int k = 0; k < kWorldLightStyles; k++) assign_if_changed(w.lightstyles[k], s.lightstyles[k]);
  assign_if_changed(w.serverinfo, s.serverinfo);
  w.time = s.sv.time;
  const int flags_at = s.q.layout->g.serverflags;
  w.serverflags =
      flags_at >= 0 ? pg::as_float(s.q.vm.globals[static_cast<size_t>(flags_at)]) : s.serverflags;
  w.paused = s.paused;

  for (int i = 0; i < sh::kMaxClients; i++) {
    const ClientInfo& from = s.clients[i];
    WorldClient& c = w.clients[i];
    c.active = from.active;
    c.spectator = from.spectator;
    c.bot = from.bot;
    c.userid = from.userid;
    c.ping_ms = from.ping_ms;
    c.entered_at = from.entered_at;
    assign_if_changed(c.userinfo, from.userinfo);
    const std::string* name = name_of(from);
    if (name == nullptr)
      c.name.clear();
    else
      assign_if_changed(c.name, *name);
    if (!from.active)
      c.numbers = PlayerNumbers{};
    else
      fill_numbers(s, i, c);
  }

  const int n = s.sv.num_edicts;
  if (static_cast<size_t>(n) > w.entities.size()) w.entities.resize(static_cast<size_t>(n));
  w.entity_count = n;
  const auto& f = s.q.layout->f;
  for (int e = 0; e < n; e++) {
    const sh::Edict& ed = s.sv.edicts[static_cast<size_t>(e)];
    WorldEntity& r = w.entities[static_cast<size_t>(e)];
    r.free = ed.free;
    r.origin = ed.origin;
    r.angles = ed.angles;
    r.velocity = ed.velocity;
    r.mins = ed.mins;
    r.maxs = ed.maxs;
    r.absmin = ed.absmin;
    r.absmax = ed.absmax;
    r.view_angles = ed.v_angle;
    r.flags = ed.flags;
    r.waterlevel = ed.waterlevel;
    r.health = ed.health;
    r.modelindex = model_shown(s, e) ? static_cast<int>(field(s, e, f.modelindex)) : 0;
    r.frame = static_cast<int>(field(s, e, f.frame));
    r.colormap = static_cast<int>(field(s, e, f.colormap));
    r.skin = static_cast<int>(field(s, e, f.skin));
    r.effects = static_cast<int>(field(s, e, f.effects));
    r.alpha = entity_alpha(s, e);
    r.scale = entity_scale(s, e);
    entity_colormod(s, e, r.colormod);
    r.shot = e > sh::kMaxClients && !ed.free ? shot_of(s, e) : WorldShot::none;
    item_back(s, e, r);
  }
}

void pool_from_rows(const RulesWorld& w, sh::Server& sv) {
  const size_t rows = std::min(w.entities.size(), sv.edicts.size());
  sv.num_edicts = static_cast<int>(rows);
  for (size_t i = 0; i < rows; i++) {
    const WorldEntity& row = w.entities[i];
    sh::Edict& e = sv.edicts[i];
    e.free = row.free;
    e.origin = row.origin;
    e.velocity = row.velocity;
    e.angles = row.angles;
    e.v_angle = row.view_angles;
    e.mins = row.mins;
    e.maxs = row.maxs;
    e.size = row.maxs - row.mins;
    e.absmin = row.absmin;
    e.absmax = row.absmax;
    e.flags = row.flags;
    e.waterlevel = row.waterlevel;
    e.health = row.health;
    e.modelindex = row.modelindex;
    e.solid = sh::kSolidNot;
  }
}

}  // namespace shooters_edge::server
