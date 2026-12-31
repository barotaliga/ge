// Quake III Arena's rules as a runner, what they sent and the world read (q3_server.hpp): the
// rules' lines told and run (map changes, kicks, settings), the lists, and the world's entities
// and players filled for the host.
//
// ge:summary Quake III Arena's runner: the rules' lines run and the world filled for the host
// ge:keywords q3 q3-server fill-world nextmap clientkick devmap command-convert
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_server_test.cpp
#include "shooters_edge/games/q3/server/q3_arenas.hpp"
#include "shooters_edge/games/q3/server/q3_server_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_server;

namespace detail::q3_server {

// WHAT THE RULES SENT.

std::string_view unquoted(std::string_view text) {
  while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
  if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
    return text.substr(1, text.size() - 2);
  return text;
}

void tell(Q3Server& s, int32_t client, EventKind kind, int level, std::string text) {
  NetEvent ev;
  ev.kind = kind;
  ev.to = client < 0 ? kEveryone : client < 32 ? 1u << client : 0;
  ev.reliable = true;
  ev.level = level;
  ev.text = std::move(text);
  ev.time = s.time_ms * 0.001;
  s.out.events.push_back(std::move(ev));
  s.out.events_total++;
}

void pass_on(Q3Server& s, Q3ClientText text) {
  const std::string_view line = text.text;
  const size_t cut = std::min(line.find(' '), line.size());
  const std::string_view word = line.substr(0, cut), rest = unquoted(line.substr(cut));
  if (word == "print")
    tell(s, text.client, EventKind::print, 2, std::string(rest));
  else if (word == "cp")
    tell(s, text.client, EventKind::centerprint, 0, std::string(rest));
  else if (word == "chat" || word == "tchat")
    tell(s, text.client, EventKind::print, 3, std::string(rest) + "\n");
  s.sent.push_back(std::move(text));
}

// A setting's text for `vstr` ("" when there is none by the name).
std::string setting_text(const Q3Server& s, std::string_view name) {
  const con::Cvar* held = s.cvars.find(name);
  return held != nullptr ? held->value : std::string();
}

// `set <name> <words...>`: the words are one value, and a name nobody registered becomes a
// setting of the config's own. A rotation keeps its lines in such settings, and each line names
// the next (`set nextmap vstr d2`).
void make_setting(Q3Server& s, const std::vector<std::string_view>& words) {
  std::string value(words[2]);
  for (size_t i = 3; i < words.size(); ++i) value.append(" ").append(words[i]);
  s.cvars.set(words[1], value, con::Source::local, true);
}

}  // namespace detail::q3_server

namespace detail::q3_server {

// A map asked by name: `devmap` is the map with the cheats on, `map` with them off.
void ask_map(Q3Server& s, std::string_view word, std::string_view name, MapChange change) {
  s.cvars.set("sv_cheats", word == "devmap" ? "1" : "0", con::Source::local);
  s.pending_map = std::string(name);
  s.pending_change = change;
}

// `kick <name>`: whoever plays under that name is dropped (letters' case and colours aside),
// `all` everyone. False when nobody was.
bool kick_named(Q3Server& s, std::string_view name) {
  const std::string wanted = ge::gen3::clean_text(name);
  bool any = false;
  for (int n = 0; n < sh::kMaxClients; ++n) {
    if (!seated(s, n)) continue;
    if (wanted != "all" &&
        !ge::gen3::same_text(ge::gen3::clean_text(s.game.clients[n].pers.name), wanted))
      continue;
    any = true;
    if (s.clients[n].own_bot)  // a mod's bot leaves as the mod lets its bots go
      q3_mod_drop_bot(s.game, n, "was kicked");
    else
      s.clients[n].drop = true;
  }
  return any;
}

// One command the rules asked of the server's console. `closing`: it came of the line a match's
// end runs, so a map it names follows this one as the next level. True when it changes the map.
bool run_command(Q3Server& s, std::string_view line, bool closing) {
  const std::vector<std::string_view> words = ge::gen3::split_words(line);
  if (words.empty()) return false;
  const bool sets = words[0] == "set" || words[0] == "seta" || words[0] == "sets";
  if (words[0] == "map_restart") return ask_restart(s, words);
  if ((words[0] == "map" || words[0] == "devmap") && words.size() > 1) {
    ask_map(s, words[0], words[1], closing ? MapChange::change_level : MapChange::new_game);
    return true;
  }
  if (words[0] == "postgame") {  // the single-player report, for the menu that shows it
    s.postgame = std::string(line);
  } else if (words[0] == "clientkick" && words.size() > 1) {
    if (const int32_t n = ge::gen3::read_int(words[1]); seated(s, n) && s.clients[n].own_bot)
      q3_mod_drop_bot(s.game, n, "was kicked");
    else if (seated(s, n))
      s.clients[n].drop = true;
  } else if (words[0] == "kick" && words.size() > 1) {
    kick_named(s, words[1]);
  } else if (sets && words.size() > 2) {
    make_setting(s, words);
  } else if (words.size() > 1 && s.cvars.find(words[0]) != nullptr) {
    s.cvars.set(words[0], words[1], con::Source::local);
  } else {
    s.console.push_back("The rules asked for \"" + std::string(line) +
                        "\", which this server does not run.");
  }
  return false;
}

// One line the rules asked of the server's console (gen3/lines.hpp: its commands, a setting's
// text run for `vstr`). The line a match's end runs always ends in a level: the same map again
// when nothing it came to names one.
void run_asked(Q3Server& s, std::string_view line) {
  const std::vector<std::string_view> asked = ge::gen3::split_words(line);
  const bool closing = asked.size() == 2 && asked[0] == "vstr" && asked[1] == "nextmap";
  bool changed = false;
  const bool ended = ge::gen3::run_line(
      line, [&s](std::string_view name) { return setting_text(s, name); },
      [&](std::string_view one) { changed = run_command(s, one, closing) || changed; });
  if (!ended)
    s.console.push_back("The line \"" + std::string(line) +
                        "\" runs itself without end. What was left of it was dropped.");
  if (closing && !changed) {
    s.pending_map = s.map_name;
    s.pending_change = MapChange::change_level;
  }
}

// Everything the rules left for their server since it last looked.
void drain(Q3Server& s) {
  q3_brain_hear(s);
  if (!s.own) return;  // a borrowed match's owner carries what the rules ask
  Q3Game& g = s.game;
  for (Q3ClientText& text : g.out) pass_on(s, std::move(text));
  g.out.clear();
  g.out_heard = 0;
  while (s.console_read < g.console.size()) {
    const std::string asked = g.console[s.console_read++];
    run_asked(s, asked);  // a vote's line may hold several, a semicolon between
  }
  for (const Q3ClientText& gone : g.drops) {
    if (!seated(s, gone.client)) continue;
    s.clients[gone.client].drop = true;
    tell(s, gone.client, EventKind::print, 2, gone.text + "\n");
  }
  g.drops.clear();
  for (size_t at = 0; at < g.printed.size();) {
    const size_t stop = std::min(g.printed.find('\n', at), g.printed.size());
    if (stop > at) s.console.push_back(g.printed.substr(at, stop - at));
    at = stop + 1;
  }
  g.printed.clear();
  if (!g.fault.empty() && s.stop_reason.empty()) s.stop_reason = g.fault;
}

// THE WORLD.

int model_of(Q3Server& s, std::string_view name) {
  if (name.empty()) return 0;
  const auto found = std::find(s.models.begin(), s.models.end(), name);
  if (found != s.models.end()) return static_cast<int>(found - s.models.begin());
  s.models.emplace_back(name);
  return static_cast<int>(s.models.size()) - 1;
}

// The model list: no model, the map's inline models, each item's, a player's, the shots'.
void fill_lists(Q3Server& s) {
  s.models.assign(1, "");
  for (size_t i = 1; i < s.map->models.size(); ++i) s.models.push_back("*" + std::to_string(i));
  const std::span<const gc::Q3Item> items = gc::q3_items(s.game.set.team_arena);
  s.item_models.assign(items.size(), 0);
  for (size_t i = 1; i < items.size(); ++i) s.item_models[i] = model_of(s, items[i].models[0]);
  s.player_model = model_of(s, "models/players/sarge/lower.md3");
  s.rocket_model = model_of(s, "models/ammo/rocket/rocket.md3");
  s.grenade_model = model_of(s, "models/ammo/grenade1.md3");
  s.sounds.assign(1, "");
  for (int i = 1; i < kQ3MaxSounds; ++i)
    if (!s.game.config[kQ3CsSounds + i].empty()) s.sounds.push_back(s.game.config[kQ3CsSounds + i]);
  RulesWorld& w = s.world;
  w.map_name = s.map_name;
  w.map_title = s.game.config[kQ3CsMessage];
  w.models = s.models;
  w.sounds = s.sounds;
  w.max_clients = s.game.level.max_clients;
  w.entities.assign(static_cast<size_t>(gc::kQ3MaxEntities) + 1, WorldEntity{});
}

// The lists of bots and arenas read again as a level starts, said on the server's console.
void tell_lists(Q3Server& s) {
  const con::Cvars& set = q3_settings_of(s);
  const con::Cvar* bots = set.find("g_botsFile");
  const con::Cvar* arenas = set.find("g_arenasFile");
  for (std::string& line :
       q3_lists_said(s.opt.read, s.opt.list, bots != nullptr ? std::string_view(bots->value) : "",
                     arenas != nullptr ? std::string_view(arenas->value) : ""))
    s.game.printed += line + "\n";
}

sh::WorldShot shot_of(int32_t weapon) {
  switch (weapon) {
    case gc::kQ3RocketLauncher:
      return sh::WorldShot::rocket;
    case gc::kQ3GrenadeLauncher:
      return sh::WorldShot::grenade;
    case gc::kQ3PlasmaGun:
      return sh::WorldShot::bolt;
    case gc::kQ3Bfg:
      return sh::WorldShot::ball;
    default:
      return sh::WorldShot::none;
  }
}

void fill_entity(const Q3Server& s, const Q3Ent& e, WorldEntity& row) {
  row = {};
  if (!e.in_use) return;
  const int32_t now = s.time_ms;
  row.free = false;
  row.origin = e.r.origin;
  row.angles = e.r.angles;
  row.velocity = gc::q3_rate_at(e.s.pos, now);
  row.mins = e.r.mins;
  row.maxs = e.r.maxs;
  row.absmin = e.r.absmin;
  row.absmax = e.r.absmax;
  row.health = static_cast<float>(e.health);
  row.waterlevel = e.water_level;
  const bool unseen = (e.s.flags & gc::kQ3EfNoDraw) || (e.r.sv_flags & kQ3SvNoClient);
  if (e.s.type == gc::kQ3KindItem) {
    const int model = s.item_models[static_cast<size_t>(e.item)];
    row.turns = true;
    if (!unseen) {
      row.modelindex = model;
    } else if (e.think == Q3Think::item_respawn && e.next_think > now) {
      row.back_in = static_cast<float>(e.next_think - now) * 0.001f;
      row.back_model = model;
    }
  } else if (e.s.type == gc::kQ3KindMissile) {
    row.shot = shot_of(e.s.weapon);
    row.modelindex = row.shot == sh::WorldShot::rocket    ? s.rocket_model
                     : row.shot == sh::WorldShot::grenade ? s.grenade_model
                                                          : 0;
  } else if (e.r.brush_model && !unseen) {
    row.modelindex = e.s.model;  // inline model N is the list's Nth
  }
}

void fill_player(const Q3Server& s, int slot, WorldClient& wc, WorldEntity& row) {
  const ClientInfo& c = s.clients[slot];
  wc.active = c.active;
  wc.spectator = c.spectator;
  wc.bot = c.bot;
  wc.userid = c.userid;
  wc.userinfo = c.userinfo;
  wc.name.clear();
  for (const auto& [k, v] : c.userinfo)
    if (k == "name") wc.name = v;
  wc.ping_ms = c.ping_ms;
  wc.entered_at = c.entered_at;
  wc.numbers = {};
  if (!playing(s, slot)) return;
  const Q3Client& cl = s.game.clients[slot];
  const gc::Q3PlayerState& ps = cl.ps;
  const Q3Ent& e = s.game.ents[slot];
  wc.spectator = cl.sess.team == gc::kQ3TeamSpectator;
  PlayerNumbers& n = wc.numbers;
  n.health = static_cast<float>(ps.stats[gc::kQ3StatHealth]);
  n.armour = static_cast<float>(ps.stats[gc::kQ3StatArmor]);
  n.armour_type = 0.66f;
  const int shown[4] = {gc::kQ3Shotgun, gc::kQ3Machinegun, gc::kQ3RocketLauncher, gc::kQ3PlasmaGun};
  for (int k = 0; k < 4; ++k) n.ammo[k] = static_cast<float>(ps.ammo[shown[k]]);
  n.current_ammo = static_cast<float>(ps.ammo[ps.weapon]);
  n.held = int32_t{1} << ps.weapon;
  n.carried = ps.stats[gc::kQ3StatWeapons];
  n.weapon = static_cast<float>(n.held);
  for (int k = 1; k < gc::kQ3WeaponCount; ++k) n.stock[k - 1] = static_cast<float>(ps.ammo[k]);
  n.frags = static_cast<float>(ps.persistant[gc::kQ3PersScore]);
  n.view_z = static_cast<float>(ps.view_height);
  // His row is his own state, newer than his entity's by the commands run since the frame.
  row.origin = gc::q3_vec(ps.origin);
  row.velocity = gc::q3_vec(ps.velocity);
  row.view_angles = gc::q3_vec(ps.view_angles);
  row.angles = {0, ps.view_angles[1], 0};
  row.absmin = row.origin + row.mins;
  row.absmax = row.origin + row.maxs;
  row.flags = ps.ground_entity != gc::kQ3EntityNone ? sh::kFlagOnGround : 0;
  row.health = n.health;
  const bool seen = e.r.linked && !wc.spectator && !(e.s.flags & gc::kQ3EfNoDraw);
  row.modelindex = seen ? s.player_model : 0;
  const bool armed = seen && n.health > 0 && ps.weapon > gc::kQ3WeaponNone;
  row.carried_model =
      armed ? s.item_models[static_cast<size_t>(gc::q3_find_item(gc::kQ3ItemWeapon, ps.weapon))]
            : 0;
}

void fill_rows(Q3Server& s) {
  RulesWorld& w = s.world;
  w.time = s.time_ms * 0.001;
  w.paused = s.paused;
  w.entity_count = s.game.level.entity_count + 1;
  for (int32_t n = 0; n < s.game.level.entity_count; ++n)
    fill_entity(s, s.game.ents[n], w.entities[static_cast<size_t>(n) + 1]);
  for (int slot = 0; slot < sh::kMaxClients; ++slot)
    fill_player(s, slot, w.clients[slot], w.entities[static_cast<size_t>(slot) + 1]);
}

// THE VIEWS THE RULES TURNED since the last look: a player's delta angles moved, so the view his
// next command gets is no longer the one it names.
void note_turns(Q3Server& s) {
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {
    if (!playing(s, slot)) {
      s.alive[slot] = false;
      continue;
    }
    const Q3Client& cl = s.game.clients[slot];
    const bool living = cl.sess.team != gc::kQ3TeamSpectator && cl.ps.stats[gc::kQ3StatHealth] > 0;
    Q3Hand& hand = s.hands[slot];
    for (int k = 0; k < 3; ++k) hand.delta[k] = static_cast<int16_t>(cl.ps.delta_angles[k]);
    if (!std::equal(hand.delta_seen, hand.delta_seen + 3, cl.ps.delta_angles)) {
      sh::Vec3f view;
      float* const axes[3] = {&view.x, &view.y, &view.z};
      for (int k = 0; k < 3; ++k) {
        hand.delta_seen[k] = cl.ps.delta_angles[k];
        hand.forced_angles[k] = (cl.pers.cmd.angles[k] + cl.ps.delta_angles[k]) & kTurnMask;
        *axes[k] = gc::q3_short_to_angle(hand.forced_angles[k]);
      }
      if (s.opt.clients_take_view) {
        hand.forced = true;
        s.tell_turn(slot, s.alive[slot] && living, view, hand.delta);
      }
    }
    s.alive[slot] = living;
  }
}

// THE LOOP'S POOL's trace (`sh::Server::world_trace`): the map and its movers as a shot meets them,
// the hit as its row (0 the map) or -1.
sh::HullTrace pool_trace(const void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                         sh::Vec3f end) {
  const auto& s = *static_cast<const Q3Server*>(ctx);
  const gc::Q3Trace t = q3_trace(s.game.space, s.game.ents, start, mins, maxs, end,
                                 gc::kQ3EntityNone, gc::kQ3MaskSolid);
  sh::HullTrace tr;
  tr.allsolid = t.all_solid;
  tr.startsolid = t.start_solid;
  tr.inopen = !t.all_solid;
  tr.fraction = t.fraction;
  tr.endpos = t.all_solid ? start : t.end;
  tr.plane.normal = t.normal;
  tr.plane.dist = t.normal.x * t.end.x + t.normal.y * t.end.y + t.normal.z * t.end.z;
  tr.plane.type = sh::plane_type(t.normal);
  tr.ent = t.entity == gc::kQ3EntityWorld ? 0 : t.entity == gc::kQ3EntityNone ? -1 : t.entity + 1;
  return tr;
}

// The rows copied into the loop's pool, which the shared bots read by slot (a player at his slot
// and one): his view's height, his seat, and the map traced through its brushes and movers.
void mirror_pool(Q3Server& s) {
  const RulesWorld& w = s.world;
  if (s.sv.edicts.size() < w.entities.size()) s.sv.edicts.resize(w.entities.size());
  s.sv.time = s.time_ms * 0.001;
  if (s.tracer != nullptr) {
    const ge::bsp::Model& m = s.map->models[0];
    s.world_solid = sh::brushes_solid(*s.tracer, 0, {}, {m.mins[0], m.mins[1], m.mins[2]},
                                      {m.maxs[0], m.maxs[1], m.maxs[2]});
    s.sv.brushes = &s.world_solid;
    s.sv.world_ctx = &s;
    s.sv.world_trace = &pool_trace;
  }
  pool_from_rows(w, s.sv);
  if (s.sv.clients.size() < size_t(sh::kMaxClients)) s.sv.clients.resize(sh::kMaxClients);
  for (int i = 0; i < sh::kMaxClients; i++) {
    const WorldClient& c = w.clients[i];
    s.sv.edicts[size_t(i) + 1].view_ofs = {0, 0, c.numbers.view_z};
    sh::ClientSlot& slot = s.sv.clients[size_t(i)];
    slot.active = c.active;
    slot.spectator = c.spectator;
    slot.bot = c.bot;
    slot.last_sequence = s.hands[i].last_sequence;
  }
}

void after_call(Q3Server& s) {
  drain(s);
  note_turns(s);
  fill_rows(s);
  mirror_pool(s);
}

// THE CALLS.

}  // namespace detail::q3_server

}  // namespace shooters_edge::server
