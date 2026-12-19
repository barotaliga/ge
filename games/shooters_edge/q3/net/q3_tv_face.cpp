// Quake III Arena's TV face (q3_tv_face.hpp).
//
// ge:summary Quake III Arena's TV face: levels, strings, lines and followed snapshots to viewers
// ge:keywords q3 tv face viewers follow snapshot level strings lines
// ge:skill net replay
#include "shooters_edge/q3/net/q3_tv_face.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;

// The pairs of the match's system info a viewer's client acts on, carried over.
constexpr const char* kCarried[] = {"sv_cheats", "g_synchronousClients", "pmove_fixed",
                                    "pmove_msec", "timescale"};

bool in_match(const Q3TvState& s, int n) {
  return n >= 0 && n < int(s.players.size()) && s.players[size_t(n)].present;
}

// The next player in the match after `from`, around; -1 with nobody in.
int next_player(const Q3TvState& s, int from) {
  const int count = int(s.players.size());
  for (int step = 1; step <= count; step++) {
    const int n = ((from < 0 ? -1 : from) + step) % count;
    if (in_match(s, n)) return n;
  }
  return -1;
}

// The face's own system info for the match's: its id, no file check, the pairs carried.
std::string system_info(const Q3TvFace& face, const std::string& theirs) {
  std::string out = "\\sv_serverid\\" + std::to_string(face.end.server_id) + "\\sv_pure\\0";
  for (const char* key : kCarried)
    if (const std::string value = ge::gen3::packet_info_value(theirs, key); !value.empty())
      out += std::string("\\") + key + "\\" + value;
  return out;
}

std::string string_for(const Q3TvFace& face, const Q3TvState& state, int index) {
  const std::string& theirs = state.strings[size_t(index)];
  if (index == kQ3CsSystemInfo) return system_info(face, theirs);
  if (index != kQ3CsServerInfo) return theirs;
  std::string info = theirs;
  ge::gen3::packet_info_set(info, "sv_hostname", face.config.name);
  return info;
}

// A new level under an id of the face's own: every viewer is set back and sent it.
void new_level(Q3TvFace& face, const Q3TvState& state) {
  const int32_t id = face.end.server_id + 1 == 0 ? 1 : face.end.server_id + 1;
  face.end.server_id = id;  // read by `system_info` below
  for (int i = 0; i < ge::gen3::kConfigStrings; i++)
    face.end.game.strings[size_t(i)] = string_for(face, state, i);
  q3_server_level(face.end, id);
  for (Q3TvViewer& v : face.viewers) v.shown_ms = -1;
  face.levels++;
}

// A line that only carries a string, which the end sends by its own means, or that would put
// the viewer out of the face.
bool left_out(std::string_view line) {
  for (const std::string_view word :
       {"cs ", "bcs0 ", "bcs1 ", "bcs2 ", "disconnect", "map_restart"})
    if (line.substr(0, word.size()) == word) return true;
  return false;
}

void tell(Q3TvFace& face, const Q3TvLine& line) {
  if (left_out(line.text)) return;
  for (size_t slot = 0; slot < face.end.slots.size(); slot++) {
    if (face.end.slots[slot].state < Q3SlotState::primed) continue;
    if (line.client >= 0 && face.viewers[slot].follow != line.client) continue;
    q3_server_command(face.end, int(slot), line.text);
    face.lines++;
  }
}

void take_events(Q3TvFace& face) {
  std::vector<Q3ServerEvent> events;
  events.swap(face.end.events);
  for (const Q3ServerEvent& e : events) {
    if (e.slot < 0 || e.slot >= int(face.viewers.size())) continue;
    Q3TvViewer& v = face.viewers[size_t(e.slot)];
    switch (e.kind) {
      case Q3ServerEvent::Kind::connected:
        v = Q3TvViewer{};
        break;
      case Q3ServerEvent::Kind::began:
      case Q3ServerEvent::Kind::move: {
        const bool fire = (e.move.buttons & gc::kQ3ButtonAttack) != 0;
        if (fire && !v.fire_held) {
          v.follow = next_player(face.shown, v.follow);
          v.shown_ms = -1;
          face.switches++;
        }
        v.fire_held = fire;
        break;
      }
      case Q3ServerEvent::Kind::command: {
        std::vector<std::string> words;
        ge::gen3::line_words(e.text, words);
        if (words.size() >= 2 && ge::gen3::same_word(words[0], "follow")) {
          const int n = std::atoi(words[1].c_str());
          if (in_match(face.shown, n)) {
            v.follow = n;
            v.shown_ms = -1;
            face.switches++;
          }
        } else if (words.size() >= 2 && ge::gen3::same_word(words[0], "say")) {
          const std::string& name = face.end.slots[size_t(e.slot)].name;
          std::string line = "chat \"[TV] " + name + "^7:";
          for (size_t w = 1; w < words.size(); w++) line.append(" ").append(words[w]);
          q3_server_command(face.end, -1, line + "\"");
        }
        break;
      }
      default:
        break;
    }
  }
}

// What `slot` is sent now: the followed player's state, marked as followed, and what that
// player was shown.
void send_view(Q3TvFace& face, int slot, int32_t now_ms) {
  Q3TvViewer& v = face.viewers[size_t(slot)];
  if (!in_match(face.shown, v.follow)) v.follow = next_player(face.shown, v.follow);
  Q3PlayerState player = {};
  std::vector<Q3EntityState> entities;
  if (v.follow >= 0) {
    player = face.shown.players[size_t(v.follow)].state;
    player.move_flags |= gc::kQ3MfFollow;
  } else {
    player.move_type = gc::kQ3MoveSpectator;
    player.client = slot;
    player.ground_entity = kQ3EntityNone;
  }
  // With nobody followed: what everyone is shown.
  for (int n = 0; n < kQ3MaxEntities - 1 && entities.size() < size_t(kQ3SnapshotEntities); n++) {
    const Q3TvEntity& e = face.shown.entities[size_t(n)];
    if (!e.present || n == v.follow) continue;
    if (e.audience == Q3TvFor::only && e.client != v.follow) continue;
    if (e.audience == Q3TvFor::all_but && e.client == v.follow) continue;
    entities.push_back(e.state);
    entities.back().number = n;
  }
  Q3SnapshotOut snap;
  snap.server_time = face.shown.server_time;
  snap.player = &player;
  snap.entities = entities;
  q3_server_snapshot(face.end, slot, snap, now_ms);
  v.shown_ms = face.shown.server_time;
  face.snapshots++;
}

}  // namespace

void q3_tv_face_start(Q3TvFace& face, const Q3TvFaceConfig& config, Q3Send send) {
  face.config = config;
  Q3ServerConfig c;
  c.max_clients = std::clamp(config.max_viewers, 1, int(gc::kQ3MaxClients));
  c.seed = config.seed;
  q3_server_start(face.end, c, std::move(send));
  Q3TvFace* f = &face;
  face.end.admit = [f](int, const std::string& info) -> std::string {
    if (f->config.password.empty() ||
        ge::gen3::packet_info_value(info, "password") == f->config.password)
      return {};
    return "This TV asks for a password. Set it with password, then connect again.";
  };
}

void q3_tv_face_receive(Q3TvFace& face, const ge::net::Address& from,
                        std::span<const uint8_t> datagram, int32_t now_ms) {
  q3_server_receive(face.end, from, datagram, now_ms);
}

void q3_tv_face_show(Q3TvFace& face, const Q3TvState& state) {
  const std::string id = ge::gen3::packet_info_value(state.strings[kQ3CsSystemInfo], "sv_serverid");
  if (!face.have || id != face.source_id) {
    face.source_id = id;
    new_level(face, state);
  } else {
    for (int i = 0; i < ge::gen3::kConfigStrings; i++)
      if (std::string now = string_for(face, state, i); now != face.end.game.strings[size_t(i)])
        q3_server_set_string(face.end, i, now);
  }
  face.have = true;
  face.shown = state;
  for (const Q3TvLine& line : state.lines) tell(face, line);
}

void q3_tv_face_frame(Q3TvFace& face, int32_t now_ms) {
  q3_server_frame(face.end, now_ms);
  take_events(face);
  if (!face.have) return;
  for (size_t slot = 0; slot < face.end.slots.size(); slot++) {
    if (face.end.slots[slot].state != Q3SlotState::active) continue;
    if (face.viewers[slot].shown_ms == face.shown.server_time) continue;
    if (!q3_server_snapshot_due(face.end, int(slot), now_ms)) continue;
    send_view(face, int(slot), now_ms);
  }
}

int q3_tv_face_viewers(const Q3TvFace& face) {
  int count = 0;
  for (const Q3ServerSlot& s : face.end.slots) count += s.state >= Q3SlotState::connected ? 1 : 0;
  return count;
}

}  // namespace shooters_edge::net
