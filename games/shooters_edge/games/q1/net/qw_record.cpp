// Recording a multiplayer game, with its voices (qw_record.hpp).
//
// ge:summary The server's multiview recording written: signon, statics, frames, events, voices
// ge:keywords record recorder client-recording multiview signon frame stats events voice
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_record_test.cpp
#include "shooters_edge/games/q1/net/qw_record.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "shooter/client.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/net/qw_mv_state.hpp"
#include "shooters_edge/games/q1/net/qw_record_bytes.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace pg = ge::quakec;
namespace cl = shooters_edge::client;

namespace {

using namespace record_bytes;  // NOLINT(google-build-using-namespace): the shared writers

constexpr int kRecMultiple = 3, kRecSingle = 4, kRecStats = 5, kRecAll = 6;

// A multiview record: the milliseconds, the kind and player, the mask of a multiple, the length
// and the messages.
void put_record(std::vector<uint8_t>& file, int ms, int kind, int target, uint32_t mask,
                std::span<const uint8_t> msg) {
  put_u8(file, ms);
  put_u8(file, kind | target << 3);
  if (kind == kRecMultiple) put_i32(file, static_cast<int32_t>(mask));
  put_i32(file, static_cast<int32_t>(msg.size()));
  file.insert(file.end(), msg.begin(), msg.end());
}

bool playing(const QwServer& s, int k) {
  return s.clients[k].rules_active && !s.clients[k].spectator &&
         s.game->sv.clients[static_cast<size_t>(k)].active;
}

// The mask of every spawned player.
uint32_t everyone(const QwServer& s) {
  uint32_t m = 0;
  for (int k = 0; k < sh::kMaxClients; k++)
    if (s.clients[k].state == ConnState::spawned) m |= 1u << k;
  return m;
}

void hold(MultiviewRecorder& r, uint32_t to, uint32_t all, std::span<const uint8_t> msg) {
  if (msg.empty() || to == 0) return;
  MultiviewRecorder::Held h;
  if ((to & all) == all) {
    h.kind = kRecAll;
  } else if ((to & (to - 1)) == 0) {
    h.kind = kRecSingle;
    for (uint32_t m = to; (m & 1u) == 0; m >>= 1) h.target++;
  } else {
    h.kind = kRecMultiple;
    h.mask = to;
  }
  h.msg.assign(msg.begin(), msg.end());
  r.held.push_back(std::move(h));
  r.events++;
}

void hold_svc(MultiviewRecorder& r, uint32_t to, uint32_t all, const SvcMsg& m) {
  Scratch o;
  write_svc(o.w, m, WireCtx{});
  hold(r, to, all, o.bytes());
}

// Raw bytes a mod wrote, kept only when they read as whole messages.
bool whole_messages(std::span<const uint8_t> b) {
  gn::Reader rd = gn::make_reader(b.data(), b.size());
  while (remaining(rd) > 0) {
    SvcMsg m;
    std::string error;
    if (!read_svc(rd, m, WireCtx{}, error)) return false;
  }
  return true;
}

void signon(QwServer& s, MultiviewRecorder& r) {
  const sv::RulesCommon& q = *s.game;
  Scratch o;
  gn::Writer& w = o.w;
  // Where each message (or run of baselines) ends: a stream's signon is cut there into records a
  // relay takes (qw_mv_state.hpp's kMostCatchUpBody).
  std::vector<size_t> ends;
  r.ext = Ext{};
  if (q.models.size() > 256 || q.sv.num_edicts > 512)
    r.ext[ExtFamily::x] = kXModelDbl | kXEntityDbl | kXEntityDbl2 | kXSpawnStatic2;
  write_byte(w, svc::serverdata);  // no float extension: shorts for coordinates
  if (r.ext[ExtFamily::x] != 0) {
    write_long(w, static_cast<int32_t>(kMagicX));
    write_long(w, static_cast<int32_t>(r.ext[ExtFamily::x]));
  }
  write_long(w, kProtocolVersion);
  write_long(w, s.spawncount);
  write_string(w, s.cfg.gamedir.c_str());
  write_float(w, static_cast<float>(q.sv.time));
  write_string(w, q.map_name.c_str());
  const sh::MoveSettings& mv = q.sv.set.move;
  for (const float f : {mv.gravity, mv.stopspeed, mv.maxspeed, mv.spectatormaxspeed, mv.accelerate,
                        mv.airaccelerate, mv.wateraccelerate, mv.friction, mv.waterfriction, 1.0f})
    write_float(w, f);
  ends.push_back(w.size);
  // The sound list before the model list, as a player's client asks for them: an existing client
  // playing a recording loads its models when the model list ends and refuses the entities' model
  // indexes when the sound list comes after it ("bad modelindex", measured against one).
  for (const bool models : {false, true}) {
    const std::vector<std::string>& names = models ? q.models : q.sounds;
    const size_t limit = models && r.ext.has(ExtFamily::x, kXModelDbl) ? names.size() : 256;
    size_t i = 1;
    do {  // 255 names a list; the ones after it say their start in two bytes
      SvcMsg m;
      m.id = !models ? svc::soundlist : i == 1 ? svc::modellist : svc::modellistshort;
      m.ints = {static_cast<int32_t>(i - 1), 0};
      for (const size_t end = i + 255; i < std::min({names.size(), limit, end}); i++)
        m.strings.push_back(names[i]);
      if (i < std::min(names.size(), limit)) m.ints[1] = static_cast<int32_t>((i - 1) & 0xff);
      write_svc(w, m, WireCtx{r.ext});
      ends.push_back(w.size);
    } while (i < std::min(names.size(), limit));
  }
  for (const EntityState& b : s.baselines) {
    if (b.modelindex == 0) continue;
    SvcMsg m;
    m.id = svc::spawnbaseline;
    m.ints = {b.number, b.modelindex, b.frame, b.colormap, b.skin};
    m.floats = {b.origin.x, b.angles.x, b.origin.y, b.angles.y, b.origin.z, b.angles.z};
    if (b.modelindex > 255) {
      m.id = svc::spawnbaseline2;
      m.ints = {b.number};
      m.ents.emplace_back().state = b;
    }
    write_svc(w, m, WireCtx{r.ext});
    ends.push_back(w.size);
  }
  if (r.stream) {
    for (const std::string& line :
         {"fullserverinfo \"" + s.serverinfo + "\"\n", std::string("skins\n")}) {
      SvcMsg m;
      m.id = svc::stufftext;
      m.strings = {line};
      write_svc(w, m, WireCtx{});
      ends.push_back(w.size);
    }
  }
  const std::span<const uint8_t> all = o.bytes();
  if (!r.stream) {
    put_record(r.bytes, 0, kRecAll, 0, 0, all);
  } else {
    size_t from = 0, last = 0;
    for (const size_t end : ends) {
      if (end - from > kMostCatchUpBody && last > from) {
        put_record(r.bytes, 0, kRecAll, 0, 0, all.subspan(from, last - from));
        from = last;
      }
      last = end;
    }
    if (last > from) put_record(r.bytes, 0, kRecAll, 0, 0, all.subspan(from, last - from));
  }
  r.spawncount = s.spawncount;
  r.statics = r.static_sounds = 0;
  r.start_time = q.sv.time;
  r.written_ms = 0;
  for (auto& known : r.stats_known) std::fill(std::begin(known), std::end(known), false);
  for (std::string& i : r.info) i.clear();
}

// The statics and static sounds the level has that the recording has not.
void statics(QwServer& s, MultiviewRecorder& r) {
  Scratch o;
  const int n = static_cast<int>(s.game->statics.size());
  for (; r.statics < n; r.statics++) {
    const sv::StaticEntity& st = s.game->statics[static_cast<size_t>(r.statics)];
    SvcMsg m;
    m.id = svc::spawnstatic;
    m.ints = {st.modelindex, static_cast<int>(st.frame), static_cast<int>(st.colormap),
              static_cast<int>(st.skin)};
    m.floats = {st.origin.x, st.angles.x, st.origin.y, st.angles.y, st.origin.z, st.angles.z};
    if (st.modelindex > 255) {
      m.id = svc::spawnstatic2;
      m.ents.push_back(static_record(st));
    }
    write_svc(o.w, m, WireCtx{r.ext});
  }
  const int ns = static_cast<int>(s.static_sounds.size());
  for (; r.static_sounds < ns; r.static_sounds++) {
    const QwServer::StaticSound& st = s.static_sounds[static_cast<size_t>(r.static_sounds)];
    SvcMsg m;
    m.id = svc::spawnstaticsound;
    m.floats = {st.origin.x, st.origin.y, st.origin.z};
    m.ints = {st.sound, st.volume, st.attenuation};
    write_svc(o.w, m, WireCtx{});
  }
  if (o.w.size > 0) put_record(r.bytes, 0, kRecAll, 0, 0, o.bytes());
}

// A player in the recorder's form: every field, every frame.
void player(const QwServer& s, int k, const Ext& ext, gn::Writer& w) {
  const sh::Edict& e = s.game->sv.edicts[static_cast<size_t>(k) + 1];
  const sh::MoveCmd& cmd = s.game->sv.clients[static_cast<size_t>(k)].last_cmd;
  const sv::RulesWorld& world = s.game->world;
  const sv::WorldEntity& row = world.entities[static_cast<size_t>(k) + 1];
  constexpr int kAllFields = 1 | 2 | 4 | 8 | 16 | 32 | 64 | 128 | 1024 | 2048;
  constexpr int kDead = 256, kGib = 512;  // a player dead, and gibbed (his box shrunk to a head)
  int fields = kAllFields;
  if (e.health <= 0) fields |= kDead;
  if (e.mins.z != -24) fields |= kGib;
  write_byte(w, svc::playerinfo);
  write_byte(w, k);
  write_short(w, fields);
  write_byte(w, row.frame);
  for (int i = 0; i < 3; i++) write_coord(w, e.origin[i]);
  for (int i = 0; i < 3; i++) write_angle16(w, cmd.angles[i]);
  // A model past 255: its bit 256 on the skin's high bit, as a player's own message has it.
  const bool past = row.modelindex > 255 && ext.has(ExtFamily::x, kXModelDbl);
  write_byte(w, row.modelindex & 255);
  write_byte(w, past ? row.skin | 128 : row.skin);
  write_byte(w, row.effects);
  write_byte(w, static_cast<int>(world.clients[k].numbers.weapon_frame));
}

// THE TEAM'S LINES (shooter/team_overlay.hpp) in a team game, twice a second, each player's as
// a stuffed text to himself: a recording is a watcher's, so it keeps every team's whatever
// `sv_teaminfo` tells the players, and its viewer takes the lines sent to any player
// (games/q1/client/q1_demo_multiview.cpp). Our four fields ride along; a client that does not know
// the line skips it as a comment.
void team_lines(const QwServer& s, MultiviewRecorder& r) {
  constexpr double kEvery = 0.5;
  const ge::console::Cvar* tp = s.game->cvars.find("teamplay");
  const double now = s.game->sv.time;
  if (tp == nullptr || tp->number == 0 || now - r.team_told < kEvery) return;
  r.team_told = now;
  for (int k = 0; k < sh::kMaxClients; k++) {
    if (!playing(s, k)) continue;
    SvcMsg m;
    m.id = svc::stufftext;
    m.strings = {team_line(s, k, true)};
    Scratch o;
    write_svc(o.w, m, WireCtx{});
    put_record(r.bytes, 0, kRecSingle, k, 0, o.bytes());
  }
}

}  // namespace

// ---- the server's multiview recording ----

void mvd_start(MultiviewRecorder& r, bool voice, int pack_level) {
  r = MultiviewRecorder{};
  r.voice = voice;
  if (voice) r.bytes = cl::voice_header(cl::DemoFormat::multiview);
  begin_pack(r, pack_level);
}

void mvd_events(QwServer& s, MultiviewRecorder& r) {
  if (r.spawncount != s.spawncount) return;  // before the signon: the level's start sends it all
  const uint32_t all = everyone(s);
  const sv::MessageSink& out = s.game->out;
  for (const sv::NetEvent& ev : out.events) {
    SvcMsg m;
    switch (ev.kind) {
      case sv::EventKind::print:
        m.id = svc::print;
        m.ints = {ev.level};
        m.strings = {ev.text};
        break;
      case sv::EventKind::centerprint:
        m.id = svc::centerprint;
        m.strings = {ev.text};
        break;
      case sv::EventKind::lightstyle:
        m.id = svc::lightstyle;
        m.ints = {ev.level};
        m.strings = {ev.text};
        break;
      case sv::EventKind::sound: {
        int snd = 0;
        for (size_t i = 1; i < s.game->sounds.size(); i++)
          if (s.game->sounds[i] == ev.text) snd = static_cast<int>(i);
        if (snd == 0 || snd > 255 || ev.ent > 1023) {
          r.dropped++;
          continue;
        }
        m.id = svc::sound;
        m.ints = {ev.ent, ev.level, static_cast<int>(ev.values[0]),
                  static_cast<int>(ev.values[1] * 64), snd};
        m.floats = {ev.origin.x, ev.origin.y, ev.origin.z};
        break;
      }
      case sv::EventKind::particle:
        m.id = svc::temp_entity;
        if (ev.text == "explosion") {
          m.ints = {te::explosion};
        } else if (ev.text == "blood") {
          m.ints = {te::blood, static_cast<int>(ev.values[1]) / 2};
        } else if (ev.text == "lightning blood") {
          m.ints = {te::lightningblood};
        } else {
          r.dropped++;
          continue;
        }
        m.floats = {ev.origin.x, ev.origin.y, ev.origin.z};
        break;
      case sv::EventKind::point_effect: {
        if (ev.text == sv::kHitDealt) continue;  // one player's own hits: no viewer reads them
        // A named effect reaches a QuakeWorld client only as the temporary entity of its name.
        uint8_t kind = 0;
        if (!sv::qw_temp_entity(ev.text, kind)) {
          r.dropped++;
          continue;
        }
        m.id = svc::temp_entity;
        m.ints = {kind};
        if (kind == te::gunshot || kind == te::blood) {
          const float n = ev.values[3];  // NaN: once
          m.ints.push_back(!(n >= 1) ? 1 : n > 255 ? 255 : static_cast<int>(n));
        }
        m.floats = {ev.origin.x, ev.origin.y, ev.origin.z};
        break;
      }
      case sv::EventKind::trail_effect:  // a QuakeWorld client has no message for a named trail
        r.dropped++;
        continue;
      case sv::EventKind::multicast:
        if (whole_messages(ev.bytes))
          hold(r, ev.to, all, ev.bytes);
        else
          r.dropped++;
        continue;
      default:
        continue;  // stuffed commands, pauses, statics (from the list): nothing a viewer replays
    }
    hold_svc(r, ev.to, all, m);
  }
  if (whole_messages(out.all)) hold(r, all, all, out.all);
  if (whole_messages(out.unreliable)) hold(r, all, all, out.unreliable);
  for (int k = 0; k < sh::kMaxClients; k++)
    if (!out.one[k].empty() && whole_messages(out.one[k])) hold(r, 1u << k, all, out.one[k]);
}

void mvd_voice(MultiviewRecorder& r, const SvcMsg& m) {
  if (!r.voice || r.spawncount < 0) return;
  Scratch o;
  write_svc(o.w, m, WireCtx{});
  MultiviewRecorder::Held h;
  h.kind = kRecAll;
  const std::span<const uint8_t> b = o.bytes();
  h.msg.assign(b.begin(), b.end());
  r.held.push_back(std::move(h));
  r.voice_messages++;
}

void mvd_print(MultiviewRecorder& r, int level, const std::string& text) {
  if (r.spawncount < 0) return;
  SvcMsg m;
  m.id = svc::print;
  m.ints = {level};
  m.strings = {text};
  hold_svc(r, 1, 1, m);
}

void mvd_frame(QwServer& s, MultiviewRecorder& r) {
  if (r.spawncount != s.spawncount) {
    signon(s, r);
    r.held.clear();
    r.team_told = -1e9;
  }
  statics(s, r);
  // The frame's clock: whole milliseconds since the signon, at least one a frame.
  const int64_t now_ms = std::llround((s.game->sv.time - r.start_time) * 1000);
  const int ms = static_cast<int>(std::clamp<int64_t>(now_ms - r.written_ms, 1, 255));
  r.written_ms += ms;
  Scratch o;
  for (int k = 0; k < sh::kMaxClients; k++)
    if (playing(s, k)) player(s, k, r.ext, o.w);
  std::vector<EntityState> ents;
  const sh::Server& sv = s.game->sv;
  const int most = r.ext.has(ExtFamily::x, kXEntityDbl2) ? 2048 : 512;
  for (int e = sv.set.maxclients + 1; e < sv.num_edicts && e < most; e++) {
    if (sv.edicts[static_cast<size_t>(e)].free) continue;
    const EntityState st = entity_state(s, e);
    if (st.modelindex != 0) ents.push_back(grid_entity(st, Coords::shorts));
  }
  write_byte(o.w, svc::packetentities);
  write_packet_entities(o.w, nullptr, ents, s.baselines, r.ext);
  put_record(r.bytes, ms, kRecAll, 0, 0, o.bytes());
  for (int k = 0; k < sh::kMaxClients; k++) {
    if (!playing(s, k)) continue;
    int32_t st[kStats] = {};
    player_stats(s, k, st, false);
    Scratch so;
    for (int i = 0; i < kStats; i++) {
      if (r.stats_known[k][i] && r.stats[k][i] == st[i]) continue;
      SvcMsg m;
      m.id = st[i] >= 0 && st[i] <= 255 ? svc::updatestat : svc::updatestatlong;
      m.ints = {i, st[i]};
      write_svc(so.w, m, WireCtx{});
      r.stats[k][i] = st[i];
      r.stats_known[k][i] = true;
    }
    if (so.w.size > 0) put_record(r.bytes, 0, kRecStats, k, 0, so.bytes());
  }
  // Each player's frags when they change, to everyone: the scoreboard, and a kill's killer (the
  // recording's scan gives each death the frag that went up beside it).
  for (int k = 0; k < sh::kMaxClients; k++) {
    if (!playing(s, k)) continue;
    const int frags = static_cast<int>(s.game->world.clients[k].numbers.frags);
    if (r.frags_known[k] && r.frags[k] == frags) continue;
    SvcMsg m;
    m.id = svc::updatefrags;
    m.ints = {k, frags};
    Scratch fr;
    write_svc(fr.w, m, WireCtx{});
    put_record(r.bytes, 0, kRecAll, 0, 0, fr.bytes());
    r.frags[k] = frags;
    r.frags_known[k] = true;
  }
  // Each player's public user info (his name, team and colours) when it is new or changed, so a
  // viewer names him and knows his side.
  for (int k = 0; k < sh::kMaxClients; k++) {
    if (!playing(s, k)) continue;
    const QwClient& c = s.clients[k];
    std::string info = info_public(c.userinfo);
    if (info == r.info[k]) continue;
    SvcMsg m;
    m.id = svc::updateuserinfo;
    m.ints = {k, c.userid};
    m.strings = {info};
    Scratch ui;
    write_svc(ui.w, m, WireCtx{});
    put_record(r.bytes, 0, kRecAll, 0, 0, ui.bytes());
    r.info[k] = std::move(info);
  }
  team_lines(s, r);
  for (const MultiviewRecorder::Held& h : r.held)
    put_record(r.bytes, 0, h.kind, h.target, h.mask, h.msg);
  r.held.clear();
  r.frames++;
  feed(r);
}

void mvd_stop(MultiviewRecorder& r) {
  Scratch o;
  write_byte(o.w, svc::disconnect);
  write_string(o.w, "EndOfDemo");
  put_record(r.bytes, 1, kRecAll, 0, 0, o.bytes());
  end_pack(r);
}

void mvd_player_view(const QwServer& s, int slot, std::vector<uint8_t>& out) {
  if (slot < 0 || slot >= sh::kMaxClients || s.game == nullptr || !playing(s, slot)) {
    out.assign(1, 0);
    return;
  }
  // The fields `player` writes, read the same way.
  const sh::Edict& e = s.game->sv.edicts[static_cast<size_t>(slot) + 1];
  const sv::RulesWorld& world = s.game->world;
  const sv::WorldEntity& row = world.entities[static_cast<size_t>(slot) + 1];
  MvPlayer p;
  p.anim = row.frame;
  p.origin = e.origin;
  p.angles = s.game->sv.clients[static_cast<size_t>(slot)].last_cmd.angles;
  p.model = row.modelindex;
  p.skin = row.skin;
  p.effects = row.effects;
  p.weaponframe = static_cast<int>(world.clients[slot].numbers.weapon_frame);
  p.dead = e.health <= 0;
  p.gib = e.mins.z != -24;
  int32_t st[kStats] = {};
  player_stats(s, slot, st, false);
  mv_view(p, st, out);
}

}  // namespace shooters_edge::net
