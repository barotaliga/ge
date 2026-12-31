// Quake II's levels kept and its games saved, the calls the game makes (q2_save.hpp states
// the rules): the game's record, a save written and a level read, the save's settings, leaving
// and entering a level, the frame, a save loaded, and the digest. The walk over the state is in
// q2_save.cpp.
//
// ge:summary Quake II's games saved: leave, enter, save, load and the digest
// ge:keywords q2_save q2_load q2_digest kept-level revisit autosave
// ge:skill shooter save
// ge:test tests/shooters_edge_q2_save_test.cpp
#include "shooters_edge/games/q2/server/q2_save_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_save;

namespace detail::q2_save {

GameRecord record_of(const Q2Server& s, bool autosave) {
  GameRecord g;
  g.map = s.map_name;
  g.autosave = autosave;
  for (const ge::console::Cvar* v : s.cvars.sorted())
    if (!v->is_default()) g.settings.emplace_back(v->name, v->value);
  g.help[0] = s.help[0];
  g.help[1] = s.help[1];
  g.help_changed = s.help_changed;
  g.spawn_name = s.spawn_name;
  g.cross_bits = s.cross_bits;
  g.kept = s.kept;
  g.rng = s.rng;
  g.next_userid = s.next_userid;
  for (int i = 0; i < sh::kMaxClients; i++) {
    const ClientInfo& c = s.clients[i];
    const Q2Player& p = s.players[i];
    SlotRecord& r = g.slots[i];
    r.active = c.active;
    r.spectator = c.spectator;
    r.bot = c.bot;
    r.userid = c.userid;
    r.userinfo = c.userinfo;
    r.carried = p.carried;
    r.carry = p.carry;
    r.help_seen = p.help_seen;
    r.help_unread = p.help_unread;
  }
  return g;
}

std::vector<uint8_t> level_bytes(const Q2Server& s) {
  std::vector<uint8_t> out;
  save::Writer w(out, kChunkVersion);
  level(w, const_cast<Q2Server&>(s));  // the Writer reads only
  return out;
}

std::string title_of(const Q2Server& s) {
  if (s.map != nullptr && !s.map->entities.empty()) {
    const std::string m = s.map->entities[0].get_any_case("message");
    if (!m.empty()) return m;
  }
  return s.map_name;
}

// Writes the game into `out`: the level and the players unless it is an autosave.
bool write_save(const Q2Server& s, std::vector<uint8_t>& out, std::string& error,
                int64_t saved_unix, bool autosave) {
  save::Meta meta;
  meta.game = kSaveGameName;
  meta.game_version = kSaveVersion;
  meta.title = (autosave ? "ENTERING " : "") + title_of(s) + ", kills " +
               std::to_string(s.monsters_killed) + "/" + std::to_string(s.monsters_total);
  meta.place = s.map_name;
  meta.play_s = s.level_time;
  meta.saved_unix = saved_unix;
  meta.setup = "map " + s.map_name;
  save::FileWriter w(out, meta);
  GameRecord g = record_of(s, autosave);
  game(w.chunk(kGame, 0, kChunkVersion), g);
  Q2Server& live = const_cast<Q2Server&>(s);  // the Writer reads only
  if (!autosave) {
    level(w.chunk(kLevel, 0, kChunkVersion), live);
    players(w.chunk(kPlayers, 0, kChunkVersion), live);
  }
  std::string why;
  if (!w.finish(&why)) {
    error = "save: " + why;
    return false;
  }
  return true;
}

// The level's bytes read over the running map; false with `error` when they do not read.
bool read_level(Q2Server& s, const std::vector<uint8_t>& bytes, std::string& error) {
  save::Reader r(bytes.data(), bytes.size(), kChunkVersion);
  level(r, s);
  if (r.ok() && !r.at_end()) r.fail("the level has bytes left over once read");
  if (!r.ok()) {
    error = "level '" + s.map_name + "' kept at byte " + std::to_string(r.offset()) + ": " +
            r.problem();
    return false;
  }
  return true;
}

void ask_load_menu(Q2Server& s, int slot) {
  NetEvent ev;
  ev.kind = EventKind::stuffcmd;
  ev.to = 1u << slot;
  ev.text = "menu_loadgame\n";
  ev.time = s.level_time;
  s.out.events.push_back(std::move(ev));
  s.out.events_total++;
}

}  // namespace detail::q2_save

void q2_save_cvars(Q2Server& s) {
  s.cvars.add({.name = "sv_noreload",
               .fallback = "0",
               .flags = ge::console::kServer,
               .help = "Whether a level entered again starts afresh instead of as it was left.",
               .values = "0: as it was left (the default); 1: afresh"});
}

void q2_leave(Q2Server& s) {
  if (s.loading) return;  // the game loaded brings its own
  if (s.pending_change == MapChange::new_game) {
    s.kept.clear();
    return;
  }
  if (s.map == nullptr || s.pending_change != MapChange::change_level || deathmatch(s)) return;
  if (s.next_unit) {  // a new unit: its levels start afresh
    s.kept.clear();
    return;
  }
  std::vector<uint8_t> bytes = level_bytes(s);
  for (auto& [name, kept] : s.kept)
    if (name == s.map_name) {
      kept = std::move(bytes);
      return;
    }
  s.kept.emplace_back(s.map_name, std::move(bytes));
}

bool q2_enter(Q2Server& s, std::string& error) {
  const std::vector<uint8_t>* back = nullptr;
  if (s.loading && !s.load_level.empty()) back = &s.load_level;
  const bool revisit = s.loading || (s.pending_change == MapChange::change_level &&
                                     !s.cvars.find("sv_noreload")->on());
  if (back == nullptr && revisit && !deathmatch(s))
    for (const auto& [name, kept] : s.kept)
      if (name == s.map_name) back = &kept;
  if (back != nullptr) {
    q2_frames_alone(s, kSettleFrames);
    const bool kept = back != &s.load_level;
    if (!read_level(s, *back, error)) return false;
    if (kept) {  // its players are gone: nobody is hunted
      for (Q2Monster& m : s.monsters) m.enemy = m.old_enemy = -1;
      s.sight_client = -1;
    }
    map_revisit(s);
    q2_rebuild(s);
    if (!s.loading) q2_frames_alone(s, kAloneFrames);
  }
  s.autosave.clear();
  if (!deathmatch(s) && !s.loading && s.pending_change != MapChange::restart) {
    std::string why;
    if (!write_save(s, s.autosave, why, 0, true)) s.autosave.clear();
  }
  return true;
}

void q2_save_frame(Q2Server& s) {
  if (deathmatch(s) || coop(s)) return;
  for (int i = 0; i < sh::kMaxClients; i++) {
    Q2Player& p = s.players[i];
    if (!s.clients[i].active || s.clients[i].spectator || p.alive || p.buttons == 0) continue;
    if (s.level_time + 0.001 < p.died_at + kLoadMenuAfter || p.load_asked_at >= p.died_at) continue;
    p.load_asked_at = s.level_time;
    ask_load_menu(s, i);
  }
}

std::string q2_save_problem(const Q2Server& s) {
  if (s.map == nullptr) return "Can't save: no game is running.";
  if (deathmatch(s)) return "Can't save a deathmatch game.";
  if (s.intermission_at > 0 || !s.pending_map.empty()) return "Can't save now: the level is over.";
  if (!s.mods.tables.empty()) return "Can't save a game with mods running.";
  int in = 0;
  for (int i = 0; i < sh::kMaxClients; i++) in += s.clients[i].active ? 1 : 0;
  if (in == 0) return "Can't save: nobody is in the game.";
  if (!coop(s))
    for (int i = 0; i < sh::kMaxClients; i++)
      if (s.clients[i].active && !s.clients[i].spectator && !s.players[i].alive)
        return "Can't save while you are dead.";
  return "";
}

bool q2_save(const Q2Server& s, std::vector<uint8_t>& out, std::string& error, int64_t saved_unix) {
  error = q2_save_problem(s);
  if (!error.empty()) {
    error = "save: " + error;
    return false;
  }
  return write_save(s, out, error, saved_unix, false);
}

namespace detail::q2_save {

// A chunk read where it belongs, to its end; false with `error` naming it.
template <class Walk>
bool read_chunk(const save::FileReader& f, uint32_t tag, std::string_view name, bool needed,
                std::string& error, Walk&& walk) {
  const save::ChunkInfo* info = f.find(tag);
  if (info == nullptr && !needed) return true;
  if (info == nullptr || info->version > kChunkVersion) {
    error = std::string(name) + ": chunk " + save::tag_name(tag) +
            (info == nullptr ? " missing" : " newer than this build reads") +
            ": it was saved by another version of the game";
    return false;
  }
  save::Reader r = f.reader(*info);
  walk(r);
  if (r.ok() && !r.at_end()) r.fail("the chunk has bytes left over once read");
  if (!r.ok()) {
    error = std::string(name) + ": chunk " + save::tag_name(tag) + " at byte " +
            std::to_string(r.offset()) + ": " + r.problem() +
            " (the file is damaged or from another version of the game)";
    return false;
  }
  return true;
}

bool open_save(save::FileReader& f, std::span<const uint8_t> bytes, std::string_view name,
               std::string& error) {
  if (!f.open(bytes, name, kSaveGameName)) {
    error = f.problem();
    return false;
  }
  if (f.meta().game_version > kSaveVersion) {
    error = std::string(name) + ": written by a newer game (save version " +
            std::to_string(f.meta().game_version) + ")";
    return false;
  }
  return true;
}

}  // namespace detail::q2_save

std::string q2_save_map(std::span<const uint8_t> bytes, std::string_view name, std::string& error) {
  save::FileReader f;
  if (!open_save(f, bytes, name, error)) return "";
  GameRecord g;
  if (!read_chunk(f, kGame, name, true, error, [&](save::Reader& r) { game(r, g); })) return "";
  return g.map;
}

std::string q2_load_ask(Q2Server& s, std::span<const uint8_t> bytes, std::string_view name,
                        std::string& error) {
  save::FileReader f;
  if (!open_save(f, bytes, name, error)) return "";
  GameRecord g;
  if (!read_chunk(f, kGame, name, true, error, [&](save::Reader& r) { game(r, g); })) return "";
  for (const uint32_t tag : {kLevel, kPlayers})
    if (const save::ChunkInfo* info = f.find(tag);
        info != nullptr && info->version > kChunkVersion) {
      error = std::string(name) + ": chunk " + save::tag_name(tag) +
              " newer than this build reads: it was saved by another version of the game";
      return "";
    }
  s.load_file.assign(bytes.begin(), bytes.end());
  s.load_name = name;
  return g.map;
}

bool q2_load(const RulesRunner& r, const MapSpec& map, std::span<const uint8_t> bytes,
             std::string_view name, std::string& error) {
  Q2Server* s = q2_of(r);
  if (s == nullptr) {
    error = std::string(name) + ": only Quake II's rules load its saves";
    return false;
  }
  const std::string saved = q2_load_ask(*s, bytes, name, error);
  if (saved.empty()) return false;
  if (saved != map.name) {
    s->load_file.clear();
    error = std::string(name) + ": the save is of map " + saved + ", not " + map.name;
    return false;
  }
  return r.start(map, error);
}

namespace detail::q2_save {

// The file a load asked for, opened again and its game read (it was checked when asked).
bool reopen(const Q2Server& s, save::FileReader& f, GameRecord& g, std::string& error) {
  return open_save(f, s.load_file, s.load_name, error) &&
         read_chunk(f, kGame, s.load_name, true, error, [&](save::Reader& r) { game(r, g); });
}

}  // namespace detail::q2_save

bool q2_load_begin(Q2Server& s, std::string& error) {
  save::FileReader f;
  GameRecord g;
  if (!reopen(s, f, g, error)) return false;
  // The game playing (if any) let go: its settings back to their defaults, then the save's.
  for (ge::console::Cvar* v : s.cvars.sorted())
    if (!v->is_default()) s.cvars.reset(*v, ge::console::Source::local);
  for (const auto& [cvar, value] : g.settings) {
    std::string line = cvar;
    line += " \"";
    line += value;
    line += '"';
    q2_console(s, line);
  }
  s.help[0] = g.help[0];
  s.help[1] = g.help[1];
  s.help_changed = g.help_changed;
  s.cross_bits = g.cross_bits;
  s.kept = std::move(g.kept);
  s.next_spawn = g.spawn_name;
  s.next_unit = false;
  s.pending_change = MapChange::change_level;
  s.loading = true;
  s.load_over_game = s.map != nullptr;
  s.load_level.clear();
  if (const save::ChunkInfo* info = f.find(kLevel); info != nullptr) {
    const uint8_t* at = s.load_file.data() + info->offset;
    s.load_level.assign(at, at + info->raw);
  }
  return true;
}

bool q2_load_end(Q2Server& s, std::string& error) {
  save::FileReader f;
  GameRecord g;
  const std::string name = s.load_name;
  const bool ok = reopen(s, f, g, error);
  s.loading = false;
  s.load_level.clear();
  if (!ok) {
    s.load_file.clear();
    return false;
  }
  // Who plays now: a new game takes every saved player; a running one keeps those connected,
  // each in his saved body or coming in afresh.
  const bool running = s.load_over_game;
  bool connected[sh::kMaxClients] = {};
  std::string names[sh::kMaxClients];
  for (int i = 0; i < sh::kMaxClients; i++) {
    connected[i] = s.clients[i].active;
    for (const auto& [key, value] : s.clients[i].userinfo)
      if (key == "name") names[i] = value;
    s.clients[i] = ClientInfo{};
    s.players[i] = Q2Player{};
  }
  if (f.find(kPlayers) != nullptr) {
    if (!read_chunk(f, kPlayers, name, true, error, [&](save::Reader& rd) { players(rd, s); })) {
      s.load_file.clear();
      return false;
    }
    for (Q2Player& p : s.players) p.body.lent = s.lent;  // not in the save: what is worn now
  } else {  // an autosave: each comes in at the spawn point with what he carried
    for (int i = 0; i < sh::kMaxClients; i++) {
      const SlotRecord& rec = g.slots[i];
      if (!rec.active) continue;
      ClientInfo& c = s.clients[i];
      c.active = true;
      c.spectator = rec.spectator;
      c.bot = rec.bot;
      c.userid = rec.userid;
      c.userinfo = rec.userinfo;
      c.entered_at = s.level_time;
      Q2Player& p = s.players[i];
      p.carried = rec.carried;
      p.carry = rec.carry;
      p.help_seen = rec.help_seen;
      p.help_unread = rec.help_unread;
      q2_spawn(s, i);
    }
  }
  s.load_file.clear();
  if (running)
    for (int i = 0; i < sh::kMaxClients; i++) {
      if (!connected[i] && s.clients[i].active) {
        s.clients[i] = ClientInfo{};
        s.players[i] = Q2Player{};
      } else if (connected[i] && !s.clients[i].active) {
        q2_connect(s, i, names[i]);
      }
    }
  for (int i = 0; i < sh::kMaxClients; i++)  // a player connecting takes his body over
    if (s.clients[i].active) s.restored |= 1u << i;
  for (int i = 0; i < sh::kMaxClients; i++)  // what the user info sets beside the rules' record
    if (s.clients[i].active) {
      const auto info = s.clients[i].userinfo;
      for (const auto& [key, value] : info) q2_user_info(s, i, key, value);
    }
  s.rng = g.rng;
  s.next_userid = g.next_userid;
  q2_rebuild(s);
  return true;
}

uint64_t q2_digest(const Q2Server& s) {
  std::vector<uint8_t> bytes;
  Q2Server& live = const_cast<Q2Server&>(s);  // the Writer reads only
  save::Writer w(bytes, kChunkVersion);
  GameRecord g = record_of(s, false);
  game(w, g);
  level(w, live);
  players(w, live);
  return save::xxh64(bytes.data(), bytes.size(), rules_hash(s));
}

}  // namespace shooters_edge::server
