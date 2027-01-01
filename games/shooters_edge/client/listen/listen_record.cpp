// The listen game recorded (listen_record.hpp): the multiview form's messages written from the
// server's state, given to the zstd stream or kept plain, and the file side that writes them out.
//
// ge:summary The listen recorder's body: signon, frames and stats as multiview records, the file
// ge:keywords record stop listen-record multiview signon playerinfo packetentities updatefrags
// ge:keywords updatestatlong temp-entity explosion print zstd flush
// ge:skill shooter replay
// ge:test tests/shooters_edge_listen_record_test.cpp
#include "shooters_edge/client/listen/listen_record.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <exception>
#include <filesystem>
#include <system_error>

#include "replay/series.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/demos/match_name.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;

namespace {

constexpr int kAll = 6, kStats = 5;        // the record kinds written
constexpr int kMultiviewTag = 0x3144564D;  // the multiview extension family's tag
constexpr int kProtocol = 28;              // the protocol's version
constexpr int kMostNumbered = 512;         // entities above are left out of a plain recording
constexpr int kMostWide = 2048;            // and of one with the wide forms
constexpr int kWideTag = 0x58455446;       // the wide forms' extension family's tag
constexpr int kWideBits = 0x1000 | 0x2000 | 0x4000 | 0x400000;  // model, entity x2, spawnstatic2

struct Out {
  std::vector<uint8_t> b;
  void u8(int v) { b.push_back(static_cast<uint8_t>(v)); }
  void i16(int v) {
    u8(v & 0xFF);
    u8((v >> 8) & 0xFF);
  }
  void i32(int32_t v) {
    const auto u = static_cast<uint32_t>(v);
    for (int i = 0; i < 4; i++) u8(static_cast<int>((u >> (8 * i)) & 0xFF));
  }
  void f32(float f) {
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof u);
    i32(static_cast<int32_t>(u));
  }
  void str(const std::string& s) {  // the text and its terminating zero, in one insert
    const char* c = s.c_str();
    b.insert(b.end(), c, c + s.size() + 1);
  }
  // A coordinate in eighths of a unit, an angle in 1/256 of a turn, a player's angle in 1/65536.
  void coord(float f) { i16(static_cast<int>(std::lround(f * 8))); }
  void angle(float deg) { u8(static_cast<int>(std::lround(deg * 256 / 360)) & 255); }
  void angle16(float deg) { i16(static_cast<int>(std::lround(deg * 65536 / 360)) & 0xFFFF); }
  void point(sh::Vec3f p) {
    coord(p.x);
    coord(p.y);
    coord(p.z);
  }
};

// The recording's next plain bytes: kept, or given to the stream (flushed every
// kListenFlushBytes), its output moved to `ready`.
void emit(ListenRecorder& r, const Out& o) {
  r.plain += static_cast<int64_t>(o.b.size());
  if (!r.packed) {
    r.ready.insert(r.ready.end(), o.b.begin(), o.b.end());
    return;
  }
  ge::vfs::zstd_write(r.pack, o.b);
  if (r.plain - r.flushed_at >= kListenFlushBytes ||
      r.last_time - r.flushed_time >= kListenFlushSeconds) {
    ge::vfs::zstd_flush(r.pack);
    r.flushed_at = r.plain;
    r.flushed_time = r.last_time;
  }
  r.ready.insert(r.ready.end(), r.pack.out.begin(), r.pack.out.end());
  r.pack.out.clear();
}

// A record: the milliseconds, the kind and the player, the length and the messages.
void record(ListenRecorder& r, int ms, int kind, int target, const Out& msg) {
  Out o;
  o.u8(ms);
  o.u8(kind | target << 3);
  o.i32(static_cast<int32_t>(msg.b.size()));
  o.b.insert(o.b.end(), msg.b.begin(), msg.b.end());
  emit(r, o);
}

int field_int(const Listen& l, int e, const char* name) {
  return static_cast<int>(field_named(l, e, name));
}

// A player's view angles: the local player's own, a bot's from its `v_angle`, else its body's.
sh::Vec3f player_angles(const Listen& l, int e) {
  if (e == player_state(l).entity) return l.view;
  const sh::Vec3f v{field_named(l, e, "v_angle_x"), field_named(l, e, "v_angle_y"),
                    field_named(l, e, "v_angle_z")};
  if (v.x != 0 || v.y != 0 || v.z != 0) return v;
  return l.server->sv.edicts[static_cast<size_t>(e)].angles;
}

std::string user_info(const sv::ClientInfo& c) {
  std::string s;
  for (const auto& [k, v] : c.userinfo) s.append("\\").append(k).append("\\").append(v);
  return s;
}

// A slot's player as the recording names him: his user id and info, "" when the slot is empty.
std::string who_of(const sv::ClientInfo& c) {
  return c.active ? std::to_string(c.userid) + user_info(c) : std::string();
}

// The list message `id` (the model or sound list) of `names` past their empty first; with `wide_id`
// the names past 255 follow, 255 a message, each message's start in two bytes.
void name_list(Out& m, int id, const std::vector<std::string>& names, int wide_id = 0) {
  size_t i = 1;
  const size_t limit = wide_id != 0 ? names.size() : std::min<size_t>(names.size(), 256);
  do {
    m.u8(i == 1 ? id : wide_id);
    if (i == 1)
      m.u8(0);
    else
      m.i16(static_cast<int>(i - 1));
    for (const size_t end = i + 255; i < std::min(limit, end); i++) m.str(names[i]);
    m.str("");
    m.u8(i < limit ? static_cast<int>((i - 1) & 0xFF) : 0);  // where the next starts, 0 the last
  } while (i < limit);
}

// An entity's number, every origin and angle and its look, all its fields: the word (origins,
// angle 2, the frame, the more byte), the more byte (angles 1 and 3, the model, the skin, the
// effects), and in the wide forms the byte for a number past 511 or a model past 255 (that model
// a whole short in place of the byte).
struct Row {
  int model = 0, frame = 0, skin = 0, effects = 0;
  sh::Vec3f origin, angles;
};
void entity_row(Out& m, int number, const Row& r) {
  const int more =
      (r.model > 255 ? 8 : 0) | ((number & 1023) >= 512 ? 0x20 : 0) | (number >= 1024 ? 0x40 : 0);
  m.i16((number & 511) | 1 << 9 | 1 << 10 | 1 << 11 | 1 << 12 | 1 << 13 | 1 << 15);
  m.u8(1 | 2 | (r.model > 255 ? 0 : 4) | 16 | 32 | (more != 0 ? 128 : 0));
  if (more != 0) m.u8(more);
  if (r.model > 255)
    m.i16(r.model);
  else
    m.u8(r.model);
  m.u8(r.frame);
  m.u8(r.skin);
  m.u8(r.effects);
  m.coord(r.origin.x);
  m.angle(r.angles.x);
  m.coord(r.origin.y);
  m.angle(r.angles.y);
  m.coord(r.origin.z);
  m.angle(r.angles.z);
}

}  // namespace

// A recording still open is closed (its last frames written). A destructor must not throw: a
// failure to finish the file (out of memory, the disk) is said on stderr and the file left as is.
ListenRecorder::~ListenRecorder() {
  try {
    record_close(*this);
  } catch (const std::exception& e) {
    std::fprintf(stderr,
                 "listen record: the recording was not finished on close (%s): its last frames "
                 "are missing. Type \"stop\" to end a recording before quitting.\n",
                 e.what());
  }
}

void record_listen_begin(ListenRecorder& r, const Listen& l, int pack_level) {
  r.on = true;
  r.packed = pack_level > 0;
  r.ready.clear();
  r.plain = r.flushed_at = r.frames = 0;
  if (r.packed) ge::vfs::zstd_begin(r.pack, {std::clamp(pack_level, 1, 22), 0, false});
  const sv::RulesCommon& s = *l.server;
  r.last_time = r.flushed_time = s.sv.time;
  r.prints_seen = l.prints.size();
  r.explosions_seen = l.explosions.size();
  r.frags.fill(-100000);
  for (auto& st : r.stats) st.fill(-100000);
  r.wide = s.models.size() > 256 || s.sv.num_edicts > kMostNumbered;
  Out sign;
  sign.u8(11);  // serverdata: the multiview tag and its bits, the protocol, the server count
  sign.i32(kMultiviewTag);
  sign.i32(0);
  if (r.wide) {
    sign.i32(kWideTag);
    sign.i32(kWideBits);
  }
  sign.i32(kProtocol);
  sign.i32(1);
  sign.str(r.game_dir);  // the game folder, which the reader opens the demo's files from
  sign.f32(static_cast<float>(s.sv.time));  // a multiview recording's: the time, not a slot
  sign.str(map_title(l));
  for (int k = 0; k < 10; k++) sign.f32(k == 0 ? 800.0f : 320.0f);  // gravity, the rest
  record(r, 0, kAll, 0, sign);
  Out lists;
  name_list(lists, 45, s.models, r.wide ? 60 : 0);  // modellist
  name_list(lists, 46, s.sounds);                   // soundlist
  for (int k = 0; k < sv::kLightStyles; k++) {
    if (s.lightstyles[k].empty()) continue;
    lists.u8(12);
    lists.u8(k);
    lists.str(s.lightstyles[k]);
  }
  for (const sv::StaticEntity& st : s.statics) {
    if (st.modelindex <= 0 || (st.modelindex > 255 && !r.wide)) continue;
    if (st.modelindex > 255) {
      lists.u8(21);  // spawnstatic2: an entity's row, of no number
      entity_row(lists, 0,
                 {st.modelindex, static_cast<int>(st.frame), static_cast<int>(st.skin), 0,
                  st.origin, st.angles});
      continue;
    }
    lists.u8(20);  // spawnstatic: model, frame, colormap, skin, then each origin and angle
    lists.u8(st.modelindex);
    lists.u8(static_cast<int>(st.frame));
    lists.u8(static_cast<int>(st.colormap));
    lists.u8(static_cast<int>(st.skin));
    const float o[3] = {st.origin.x, st.origin.y, st.origin.z};
    const float a[3] = {st.angles.x, st.angles.y, st.angles.z};
    for (int k = 0; k < 3; k++) {
      lists.coord(o[k]);
      lists.angle(a[k]);
    }
  }
  for (int k = 0; k < sh::kMaxClients; k++) {
    const sv::ClientInfo& c = s.clients[k];
    r.who[static_cast<size_t>(k)] = who_of(c);
    if (!c.active) continue;
    lists.u8(40);  // updateuserinfo
    lists.u8(k);
    lists.i32(c.userid);
    lists.str(user_info(c));
  }
  record(r, 0, kAll, 0, lists);
  if (r.began_unix > 0) {
    Out began;
    began.u8(9);  // stufftext
    began.str(ge::classic::recorded_start_line(r.began_unix));
    record(r, 0, kAll, 0, began);
  }
  if (r.places != nullptr && !r.places->points.empty()) {
    Out places;
    for (const std::string& line : ge::classic::recorded_loc_lines(*r.places)) {
      places.u8(9);  // stufftext
      places.str(line);
    }
    record(r, 0, kAll, 0, places);
  }
}

void record_listen_frame(ListenRecorder& r, const Listen& l) {
  if (!r.on || l.server == nullptr) return;
  const sv::RulesCommon& s = *l.server;
  const int ms =
      std::clamp(static_cast<int>(std::lround((s.sv.time - r.last_time) * 1000)), 1, 255);
  r.last_time = s.sv.time;
  Out m;
  // A player who came in (a companion seated by `addbot`), changed his name or left since the
  // last frame: his info as it is now (an empty one for a slot left).
  for (int k = 0; k < sh::kMaxClients; k++) {
    const sv::ClientInfo& c = s.clients[k];
    std::string now = who_of(c);
    if (now == r.who[static_cast<size_t>(k)]) continue;
    r.who[static_cast<size_t>(k)] = std::move(now);
    m.u8(40);  // updateuserinfo
    m.u8(k);
    m.i32(c.active ? c.userid : 0);
    m.str(c.active ? user_info(c) : std::string());
  }
  for (int k = 0; k < sh::kMaxClients; k++) {
    if (!s.clients[k].active) continue;
    const int e = k + 1;
    const sh::Edict& ed = s.sv.edicts[static_cast<size_t>(e)];
    const int health = field_int(l, e, "health");
    // Origin and angles (1..32), effects 64, skin 128, dead 256, weapon frame 1024, model 2048.
    const int bits = 63 | 64 | 128 | (health <= 0 ? 256 : 0) | 1024 | 2048;
    m.u8(42);  // playerinfo, the recorder's form: slot, bits, frame, the fields
    m.u8(k);
    m.i16(bits);
    m.u8(field_int(l, e, "frame"));
    m.point(ed.origin);
    const sh::Vec3f a = player_angles(l, e);
    m.angle16(a.x);
    m.angle16(a.y);
    m.angle16(a.z);
    const bool past = r.wide && ed.modelindex > 255;  // its bit 256 on the skin's high bit
    m.u8(past ? ed.modelindex & 255 : std::clamp(ed.modelindex, 0, 255));
    m.u8(field_int(l, e, "skin") | (past ? 128 : 0));
    m.u8(field_int(l, e, "effects"));
    m.u8(field_int(l, e, "weaponframe"));
  }
  m.u8(47);  // packetentities: the whole list
  const int models = static_cast<int>(s.models.size());
  const int most = std::min(s.sv.num_edicts, r.wide ? kMostWide : kMostNumbered);
  for (int e = sh::kMaxClients + 1; e < most; e++) {
    const sh::Edict& ed = s.sv.edicts[static_cast<size_t>(e)];
    if (ed.free || ed.modelindex <= 0 || ed.modelindex >= models) continue;
    if (ed.modelindex > 255 && !r.wide) continue;
    if (!model_shown(l, e)) continue;  // a taken item: its model text emptied
    entity_row(m, e,
               {ed.modelindex, field_int(l, e, "frame"), field_int(l, e, "skin"),
                field_int(l, e, "effects"), ed.origin, ed.angles});
  }
  m.i16(0);
  for (int k = 0; k < sh::kMaxClients; k++) {
    if (!s.clients[k].active) continue;
    const int frags = field_int(l, k + 1, "frags");
    if (frags == r.frags[static_cast<size_t>(k)]) continue;
    r.frags[static_cast<size_t>(k)] = frags;
    m.u8(14);  // updatefrags
    m.u8(k);
    m.i16(frags);
  }
  r.explosions_seen = std::min(r.explosions_seen, l.explosions.size());
  for (; r.explosions_seen < l.explosions.size(); r.explosions_seen++) {
    m.u8(23);  // temp entity: an explosion where it went off
    m.u8(3);
    m.point(l.explosions[r.explosions_seen]);
  }
  r.prints_seen = std::min(r.prints_seen, l.prints.size());
  for (; r.prints_seen < l.prints.size(); r.prints_seen++) {
    m.u8(8);  // print, at the high level
    m.u8(2);
    m.str(l.prints[r.prints_seen] + (l.prints[r.prints_seen].ends_with('\n') ? "" : "\n"));
  }
  record(r, ms, kAll, 0, m);
  // Each player's stats that changed: health, ammunition, armour, the shells to cells, the
  // weapon in hand, the items.
  static const std::pair<int, const char*> kStatFields[] = {
      {kStatHealth, "health"}, {3, "currentammo"}, {4, "armorvalue"},
      {6, "ammo_shells"},      {7, "ammo_nails"},  {8, "ammo_rockets"},
      {9, "ammo_cells"},       {10, "weapon"},     {kStatItems, "items"}};
  for (int k = 0; k < sh::kMaxClients; k++) {
    if (!s.clients[k].active) continue;
    Out st;
    const auto tell = [&](int stat, int32_t v) {
      int32_t& last = r.stats[static_cast<size_t>(k)][static_cast<size_t>(stat)];
      if (v == last) return;
      last = v;
      st.u8(38);  // updatestatlong
      st.u8(stat);
      st.i32(v);
    };
    for (const auto& [stat, name] : kStatFields) tell(stat, field_int(l, k + 1, name));
    tell(kStatWeapon, s.world.clients[k].numbers.weapon_model);  // the hand drawn in playback
    if (!st.b.empty()) record(r, 0, kStats, k, st);
  }
  r.frames++;
}

void record_listen_end(ListenRecorder& r) {
  if (!r.on) return;
  Out end;
  end.u8(2);  // disconnect
  end.str("EndOfDemo");
  record(r, 1, kAll, 0, end);
  if (r.packed) {
    ge::vfs::zstd_end(r.pack);
    r.ready.insert(r.ready.end(), r.pack.out.begin(), r.pack.out.end());
    r.pack.out.clear();
  }
  r.on = false;
}

namespace {

void write_bytes(ListenRecorder& r, std::span<const uint8_t> b) {
  r.file.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  r.file.flush();
  r.written += static_cast<int64_t>(b.size());
}

// What the recorder made since, moved onto the level's recording.
void take_ready(ListenRecorder& r) {
  r.level.insert(r.level.end(), r.ready.begin(), r.ready.end());
  r.ready.clear();
}

// A level's recording begun on the map `l` plays now.
void level_begin(ListenRecorder& r, const Listen& l) {
  r.level.clear();
  r.level_map = l.map ? l.map->name : std::string("map");
  r.frames = 0;
  r.level_info.clear();
  for (const ClientModule* m : client_modules()) {
    if (m->listen_recording == nullptr) continue;
    r.game = m->listen_recording(l, r.places);
    if (r.game) {
      r.level_info = l.server->serverinfo;
      r.on = true;
      return;
    }
  }
  r.began_unix = std::chrono::duration_cast<std::chrono::seconds>(
                     std::chrono::system_clock::now().time_since_epoch())
                     .count();
  record_listen_begin(r, l, 0);
  take_ready(r);
}

// The level's recording ended, packed as a replay file and added to the series' file: the line
// that says so ("" when nothing was recorded).
std::string level_end(ListenRecorder& r) {
  std::vector<uint8_t> plain;
  int64_t frames = r.frames;
  if (r.game) {
    r.game->end(plain, frames);
    r.game.reset();
    r.on = false;
  } else {
    record_listen_end(r);
    take_ready(r);
    plain = std::move(r.level);
  }
  r.level.clear();
  if (frames <= 0) return "";
  std::vector<uint8_t> ged, entry;
  std::string error;
  DemoPackOptions pack;
  pack.ended_s = std::chrono::duration_cast<std::chrono::seconds>(
                     std::chrono::system_clock::now().time_since_epoch())
                     .count();
  for (const auto& [key, value] : r.level_info) {
    std::string line = key;
    line += '\t';
    line += value;
    pack.meta.emplace_back(kQ2InfoMeta, std::move(line));
  }
  if (!pack_demo(plain, ged, error, pack))
    return "record: " + r.level_map + " was not kept: it did not pack (" + error + ")";
  const std::string n = (r.entries < 9 ? "0" : "") + std::to_string(r.entries + 1);
  if (!ge::replay::series_entry(n + "-" + r.level_map, ged, entry, error))
    return "record: " + r.level_map + " was not kept: " + error;
  write_bytes(r, entry);
  if (!r.file)
    return "record: " + r.level_map + " was not written to " + r.path +
           ". Check that the disk has room.";
  r.entries++;
  r.total_frames += frames;
  return "record: " + r.level_map + " kept in " + fs::path(r.path).filename().string() + " (" +
         std::to_string(r.entries) + (r.entries == 1 ? " level" : " levels") + " so far)";
}

}  // namespace

bool record_open(ListenRecorder& r, const Listen& l, const SearchPath& files,
                 const std::string& name, const RecordSettings&, std::string& error) {
  if (r.on || r.file.is_open()) {
    error = "Already recording " + r.path + ". Type \"stop\" to end it first.";
    return false;
  }
  bool ok = !name.empty() && name.size() <= 64;
  for (const char c : name)
    ok = ok && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                c == '_' || c == '-');
  if (!ok) {
    error =
        "record: \"" + name + "\" can't be a recording's name: use 1 to 64 letters, digits, _ or -";
    return false;
  }
  if (own_folder(files).empty()) {
    error = "record: there is no game folder to keep recordings in (pick the game's folder first)";
    return false;
  }
  return record_open_file(r, l, files, fs::path(own_folder(files)) / (name + ".geds"), name, error);
}

bool record_open_file(ListenRecorder& r, const Listen& l, const SearchPath& files,
                      const std::filesystem::path& file, const std::string& title,
                      std::string& error) {
  if (r.on || r.file.is_open()) {
    error = "Already recording " + r.path + ". Type \"stop\" to end it first.";
    return false;
  }
  if (l.server == nullptr) {
    error = "record: there is no game running to record (start a map first)";
    return false;
  }
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  r.file.open(file, std::ios::binary | std::ios::trunc);
  if (!r.file) {
    error = "record: could not write " + file.string() +
            ". Check that the folder is writable and the disk has room.";
    return false;
  }
  r.path = file.string();
  r.game_dir = fs::path(files.folder).filename().string();
  r.written = 0;
  r.entries = 0;
  r.total_frames = 0;
  std::vector<uint8_t> head;
  ge::replay::series_begin(
      head, {{std::string(ge::replay::kSeriesKind), l.campaign_host ? "campaign" : "matches"},
             {std::string(ge::replay::kSeriesTitle), title}});
  write_bytes(r, head);
  level_begin(r, l);
  return true;
}

std::string record_close(ListenRecorder& r) {
  if (!r.on && !r.file.is_open()) return "";
  const std::string kept = r.on ? level_end(r) : std::string();
  r.on = false;
  r.file.close();
  const bool failed = !kept.empty() && kept.rfind("record: ", 0) == 0 &&
                      kept.find(" kept in ") == std::string::npos;
  if (r.entries == 0) {  // stopped before a level played (a map still loading): no file to watch
    std::error_code ec;
    fs::remove(r.path, ec);
    const std::string none =
        "record: nothing was kept, as no level played while it recorded. "
        "Start a map, then type \"record " +
        fs::path(r.path).stem().string() + "\" again.";
    return failed ? kept + "\n" + none : none;
  }
  r.ended.push_back(r.path);
  const long kib = std::lround(static_cast<double>(r.written) / 1024);
  std::string line = "recorded " + r.path + ": " + std::to_string(r.entries) +
                     (r.entries == 1 ? " level, " : " levels, ") + std::to_string(r.total_frames) +
                     " frames, " + std::to_string(kib) + " KiB. Type \"playdemo " +
                     std::filesystem::path(r.path).stem().string() + "\" to watch it.";
  if (failed) line = kept + "\n" + line;
  return line;
}

void record_tick(ListenRecorder& r, const Listen& l, int frames, ge::console::Console& console) {
  listen_match_frame(r, l, console);
  if (!r.on) return;
  if (l.server == nullptr) {  // the game left (a disconnect, the menu's quit): the file closed
    console.print("record: the game ended, so the recording ends here");
    console.print(record_close(r));
    return;
  }
  // The next level goes on in the same series: the campaign's change and a restart say so; a
  // match's `changelevel` (a hosted deathmatch) only puts another map under the listen.
  const bool moved = l.map != nullptr && l.map->name != r.level_map;
  if (l.map_changed || l.restarted || moved) {
    if (const std::string kept = level_end(r); !kept.empty()) console.print(kept);
    level_begin(r, l);
    return;
  }
  if (frames <= 0) return;
  if (r.game) {
    if (!r.game->frame(l)) {  // its level's entry ends here and the next begins
      if (const std::string kept = level_end(r); !kept.empty()) console.print(kept);
      level_begin(r, l);
    }
    return;
  }
  record_listen_frame(r, l);
  take_ready(r);
}

namespace {

// A name `record` takes: 1 to 64 letters, digits, `_` or `-`.
bool record_name_fits(const std::string& name) {
  bool ok = !name.empty() && name.size() <= 64;
  for (const char c : name)
    ok = ok && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                c == '_' || c == '-');
  return ok;
}

bool joined_now(const JoinedRecord* j) { return j != nullptr && j->joined && j->joined(); }

double wall_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

MatchFacts listen_match_facts(const Listen& l, const SearchPath& files) {
  MatchFacts f;
  f.me = 0;  // the window's player is the server's first slot
  f.gamedir = fs::path(files.folder).filename().string();
  if (l.map != nullptr) f.map = l.map->name;
  if (l.server == nullptr) return f;
  const shooters_edge::server::RulesCommon& s = *l.server;
  for (int slot = 0; slot < ge::shooter::kMaxClients; slot++) {
    const shooters_edge::server::ClientInfo& c = s.clients[slot];
    if (!c.active) continue;
    NamedPlayer p;
    p.name = shooters_edge::server::info_value(c.userinfo, "name");
    p.team = shooters_edge::server::info_value(c.userinfo, "team");
    p.spectator = c.spectator;
    f.players.push_back(p);
  }
  const auto num = [&s](const char* name, int fallback) {
    const ge::console::Cvar* v = s.cvars.find(name);
    return v != nullptr ? static_cast<int>(v->number) : fallback;
  };
  f.teamplay = num("teamplay", 0);
  f.timelimit = num("timelimit", 0);
  f.fraglimit = num("fraglimit", 0);
  f.deathmatch = num("deathmatch", 1);
  const std::time_t now = std::time(nullptr);
  std::tm local{};
#if defined(_WIN32)
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  f.year = local.tm_year + 1900;
  f.month = local.tm_mon + 1;
  f.day = local.tm_mday;
  f.hour = local.tm_hour;
  f.minute = local.tm_min;
  f.second = local.tm_sec;
  return f;
}

void listen_match_frame(ListenRecorder& r, const Listen& l, ge::console::Console& console) {
  MatchSignals s;
  // A match hosted here: our lobby's phases, else the phases the game's own rules keep (Quake III's
  // warm-up and scores: the game module's `match_phase`), in every game alike.
  ge::server::LobbyPhase phase = ge::server::LobbyPhase::warmup;
  bool phased = false;
  if (const ge::server::Lobby* seats = listen_seats(l); seats != nullptr) {
    phase = seats->phase;
    phased = true;
  } else if (l.server != nullptr && l.rules != nullptr) {
    const shooters_edge::server::GameModule* m = shooters_edge::server::rules_module(*l.rules);
    phased = m != nullptr && m->match_phase != nullptr && m->match_phase(*l.rules, phase);
  }
  s.in_game = phased;
  s.level = 0;  // the lobby restarts the map for the match: its phases say when a match ends
  if (s.in_game) {
    s.standby =
        phase == ge::server::LobbyPhase::warmup || phase == ge::server::LobbyPhase::countdown;
    s.intermission = phase == ge::server::LobbyPhase::intermission;
    s.spectating = l.server->clients[0].spectator;
  }
  s.recording_by_hand = r.on && !r.match.recording;
  match_auto_frame(r.match, console, s, r.match_calls, wall_s());
}

void add_record_commands(ge::console::Console& console, ListenRecorder& r, const Listen& listen,
                         const SearchPath& files, const RecordSettings& s, JoinedRecord* joined) {
  using Con = ge::console::Console;
  using CArgs = ge::console::Args;
  if (joined != nullptr)
    joined->folder = [&files] { return ge::classic::content::kept_path(files.folder); };
  // A match hosted here recorded on its own: the same settings and words as on a server joined.
  add_match_cvars(console);
  r.match_calls.extension = "geds";
  r.match_calls.taken = recording_extensions({"geds", "ged"});
  r.match_calls.open = [&r, &listen, &files](const fs::path& file, std::string& error) {
    return record_open_file(r, listen, files, file, file.stem().string(), error);
  };
  r.match_calls.close = [&r] {
    (void)record_close(r);
    r.ended.clear();  // it has its name once it is saved (`MatchAuto::saved`)
  };
  r.match_calls.folder = [&files] { return fs::path(own_folder(files)); };
  r.match_calls.name = [&listen, &files, &console] {
    return match_name(listen_match_facts(listen, files), [&console](const std::string& name) {
      const ge::console::Cvar* v = console.cvars().find(name);
      return v != nullptr ? v->value : std::string();
    });
  };
  console.add_command(
      "record",
      "record <name>: Records the game until stop, a disconnect or quitting, level after level. A "
      "server you joined is kept in its own format, .qwd or Quake II's .dm2.",
      [&r, &listen, &files, &s, joined](Con& c, const CArgs& a) {
        const bool on_server = joined_now(joined);
        if (a.size() < 2) {
          const std::string path = on_server ? joined->path() : (r.on ? r.path : "");
          if (on_server && joined->automatic())
            c.print("The match is being recorded on its own to " + path + ".");
          else if (!path.empty())
            c.print("Recording to " + path + ".");
          else
            c.print("Not recording. Type record and a name to start (record match1).");
          return;
        }
        // A recording begun for a single-player match takes no second one, and says nothing.
        if (on_server && joined->quiet && joined->quiet() && !joined->path().empty()) return;
        if (on_server && !joined->automatic())
          for (const ClientModule* m : client_modules())
            if (m->joined_record != nullptr && m->recording_extension == joined->extension()) {
              m->joined_record(c, a, *joined);  // the game's own words
              return;
            }
        if (!on_server && r.match.recording) {
          c.print("The match is being recorded on its own; type stop to end that first.");
          return;
        }
        if (!on_server) {
          std::string error;
          if (!record_open(r, listen, files, a[1], s, error))
            c.print(error);
          else
            c.print("recording " + r.path);
          return;
        }
        if (joined->automatic()) {
          c.print("The match is being recorded on its own; type stop to end that first.");
          return;
        }
        if (!record_name_fits(a[1])) {
          c.print("\"" + a[1] +
                  "\" can't be a recording's name: use 1 to 64 letters, digits, _ or -.");
          return;
        }
        if (const std::string done = joined->close(); !done.empty()) c.print(done);
        std::string error;
        const std::filesystem::path file =
            std::filesystem::path(joined->folder()) / (a[1] + "." + joined->extension());
        if (!joined->open(file, error))
          c.print(error);
        else
          c.print("Recording to " + file.string() + ".");
      });
  console.set_command_related("record", "stop easyrecord playdemo");
  // A recording that needs no name: the first free of demo0000 to demo9999 in the folder the
  // recording goes to. A name given, or a recording already going, is `record`'s own answer.
  console.add_command(
      "record_next",
      "record_next [name]: Records as record does; with no name the file is the first free of "
      "demo0000 to demo9999.",
      [&r, &files, joined](Con& c, const CArgs& a) {
        const auto record = [&c](const CArgs& with) {
          if (const auto it = c.commands().find("record"); it != c.commands().end())
            it->second.fn(c, with);
        };
        const bool on_server = joined_now(joined);
        const bool going = on_server ? !joined->path().empty() : r.on;
        if (a.size() >= 2 || going) {
          record(a);
          return;
        }
        const std::string folder = on_server ? joined->folder() : own_folder(files);
        const std::string name =
            free_numbered_file(folder, "demo", 4, recording_extensions({"geds", "ged", "dm_68"}));
        if (name.empty()) {
          c.print("Every name from demo0000 to demo9999 is taken.");
          return;
        }
        CArgs named = a;
        named.words.push_back(name);
        named.raw += " " + name;
        record(named);
      });
  console.set_command_related("record_next", "record stop");
  console.add_command("stop", "stop: Stops the recording and closes its file.",
                      [&r, joined](Con& c, const CArgs&) {
                        if (joined != nullptr && joined->path && !joined->path().empty()) {
                          const std::string line = joined->close();
                          if (!line.empty()) {
                            c.print(line);
                            return;
                          }
                        }
                        if (r.match.recording) {  // a match's own: ended as a match ends
                          match_auto_end(r.match, c, r.match_calls, wall_s(), false);
                          return;
                        }
                        const std::string line = record_close(r);
                        c.print(line.empty() ? "Not recording a demo." : line);
                      });
  console.set_command_related("stop", "record");
  // `disconnect` from the game the window hosts ends it, and the recording of it with it: closed
  // now, while the title is up, never carried on into the next game started.
  if (const auto it = console.commands().find("disconnect"); it != console.commands().end()) {
    const Con::Command ours = it->second;
    console.add_command(
        "disconnect", ours.help,
        [&r, &listen, fn = ours.fn](Con& c, const CArgs& a) {
          fn(c, a);
          if (r.on && listen.server == nullptr) record_tick(r, listen, 0, c);
        },
        ours.flags);
    console.set_command_values("disconnect", ours.values);
    console.set_command_related("disconnect", ours.related);
  }
  console.add_command(
      "easyrecord",
      "easyrecord [name]: Records the server you are on, the file named by the match or by the "
      "name you give, numbered so nothing is overwritten.",
      [&r, &listen, &files, &s, joined](Con& c, const CArgs& a) {
        if (a.size() > 2) {
          c.print("Usage: easyrecord [name]");
          return;
        }
        if (!joined_now(joined)) {  // the game played here, named by its match as a server's is
          if (listen.server == nullptr) {
            c.print("You must be in a game to easyrecord.");
            return;
          }
          if (r.match.recording) {
            c.print("The match is being recorded on its own; type stop to end that first.");
            return;
          }
          const std::string name =
              a.size() == 2 ? clean_match_text(a[1], true) : r.match_calls.name();
          const fs::path folder = own_folder(files);
          const std::string stem = free_match_file(folder, name, r.match_calls.taken);
          if (stem.empty()) {
            c.print("Every name from " + name + "_000 to _999 is taken.");
            return;
          }
          std::string error;
          (void)s;
          if (!record_open_file(r, listen, files, folder / (stem + ".geds"), stem, error))
            c.print(error);
          else
            c.print("Recording to " + stem + ".geds.");
          return;
        }
        if (joined->automatic()) {
          c.print("The match is being recorded on its own; type stop to end that first.");
          return;
        }
        const std::string name =
            a.size() == 2 ? clean_match_text(a[1], true) : joined->match_name();
        const std::filesystem::path folder = joined->folder();
        const std::string ext = joined->extension();
        const std::string stem =
            free_match_file(folder, name, recording_extensions({"qwd", "qwz", "mvd"}));
        if (stem.empty()) {
          c.print("Every name from " + name + "_000 to _999 is taken.");
          return;
        }
        if (const std::string done = joined->close(); !done.empty()) c.print(done);
        std::string error;
        if (!joined->open(folder / (stem + "." + ext), error))
          c.print(error);
        else
          c.print("Recording to " + stem + "." + ext + ".");
      });
  console.set_command_related("easyrecord", "record stop");
  // The match recorded on its own, on a server joined or a match hosted here.
  console.add_command(
      "match_save", "match_save: Keeps the match's recording, as match_auto_record 1 would.",
      [&r, joined](Con& c, const CArgs&) {
        MatchAuto& m = joined_now(joined) && joined->match != nullptr ? *joined->match : r.match;
        const std::vector<std::string> said = match_auto_save(m);
        if (said.empty()) c.print(m.running ? "The match is still going on." : "Nothing to save.");
        for (const std::string& line : said) c.print(line);
      });
  console.add_command(
      "match_forcestart",
      "match_forcestart: Starts the match's own recording now, as if the match had begun.",
      [&r, &listen, joined](Con& c, const CArgs& a) {
        if (a.size() > 1) {
          c.print("match_forcestart takes no words after it.");
          return;
        }
        if (joined_now(joined)) {
          if (!joined->match_start || !joined->match_start())
            c.print("This server's game has no match to start by hand.");
          return;
        }
        if (listen.server == nullptr) {
          c.print("You must be in a game to start a match by hand.");
          return;
        }
        MatchSignals now;
        now.in_game = true;
        now.level = 0;
        now.spectating = listen.server->clients[0].spectator;
        now.recording_by_hand = r.on && !r.match.recording;
        match_auto_start(r.match, c, now, r.match_calls, wall_s());
      });
  console.set_command_related("match_forcestart", "easyrecord match_save");
}

}  // namespace shooters_edge::client
