// A TV face's definitions (tv_face.hpp): included in the one file a game instantiates them in.
//
// ge:summary A TV face: levels, strings, lines and followed snapshots to viewers, over any game
// ge:keywords gen3 tv-face viewers follow snapshot level strings lines definitions
// ge:skill gen3 net replay
#pragma once

#include <algorithm>
#include <cstdlib>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/tv_face.hpp"

namespace ge::gen3 {

namespace tv_face_detail {

template <class C>
bool in_match(const TvState<typename C::Tv>& s, int n) {
  return n >= 0 && n < int(s.players.size()) && s.players[size_t(n)].present;
}

// The next player in the match after `from`, around; -1 with nobody in.
template <class C>
int next_player(const TvState<typename C::Tv>& s, int from) {
  const int count = int(s.players.size());
  for (int step = 1; step <= count; step++) {
    const int n = ((from < 0 ? -1 : from) + step) % count;
    if (in_match<C>(s, n)) return n;
  }
  return -1;
}

// The face's own system info for the match's: its id, no file check, the pairs carried.
template <class C>
std::string system_info(const TvFace<C>& face, const std::string& theirs) {
  std::string out = "\\sv_serverid\\" + std::to_string(face.end.server_id) + "\\sv_pure\\0";
  for (const char* key : C::kCarried)
    if (const std::string value = packet_info_value(theirs, key); !value.empty())
      out += std::string("\\") + key + "\\" + value;
  return out;
}

template <class C>
std::string string_for(const TvFace<C>& face, const TvState<typename C::Tv>& state, int index) {
  const std::string& theirs = state.strings[size_t(index)];
  if (index == kCsSystemInfo) return system_info(face, theirs);
  if (index != kCsServerInfo) return theirs;
  std::string info = theirs;
  packet_info_set(info, "sv_hostname", face.config.name);
  return info;
}

// A new level under an id of the face's own: every viewer is set back and sent it.
template <class C>
void new_level(TvFace<C>& face, const TvState<typename C::Tv>& state) {
  const int32_t id = face.end.server_id + 1 == 0 ? 1 : face.end.server_id + 1;
  face.end.server_id = id;  // read by `system_info` below
  for (int i = 0; i < kConfigStringsOf<typename C::End::Records>; i++)
    face.end.game.strings[size_t(i)] = string_for(face, state, i);
  server_level(face.end, id);
  for (TvViewer& v : face.viewers) v.shown_ms = -1;
  face.levels++;
}

template <class C>
void tell(TvFace<C>& face, const TvLine& line) {
  if (C::left_out(line.text)) return;
  for (size_t slot = 0; slot < face.end.slots.size(); slot++) {
    if (face.end.slots[slot].state < SlotState::primed) continue;
    if (line.client >= 0 && face.viewers[slot].follow != line.client) continue;
    server_command(face.end, int(slot), line.text);
    face.lines++;
  }
}

template <class C>
void take_events(TvFace<C>& face) {
  std::vector<ServerEvent<typename C::End>> events;
  events.swap(face.end.events);
  for (const ServerEvent<typename C::End>& e : events) {
    if (e.slot < 0 || e.slot >= int(face.viewers.size())) continue;
    TvViewer& v = face.viewers[size_t(e.slot)];
    switch (e.kind) {
      case ServerEvent<typename C::End>::Kind::connected:
        v = TvViewer{};
        break;
      case ServerEvent<typename C::End>::Kind::began:
      case ServerEvent<typename C::End>::Kind::move: {
        const bool fire = (e.move.buttons & C::kAttackButton) != 0;
        if (fire && !v.fire_held) {
          v.follow = next_player<C>(face.shown, v.follow);
          v.shown_ms = -1;
          face.switches++;
        }
        v.fire_held = fire;
        break;
      }
      case ServerEvent<typename C::End>::Kind::command: {
        std::vector<std::string> words;
        line_words(e.text, words);
        if (words.size() >= 2 && same_word(words[0], "follow")) {
          const int n = std::atoi(words[1].c_str());
          if (in_match<C>(face.shown, n)) {
            v.follow = n;
            v.shown_ms = -1;
            face.switches++;
          }
        } else if (words.size() >= 2 && same_word(words[0], "say")) {
          const std::string& name = face.end.slots[size_t(e.slot)].name;
          std::string said;
          for (size_t w = 1; w < words.size(); w++) said.append(" ").append(words[w]);
          server_command(face.end, -1, C::chat_line(name, said));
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
template <class C>
void send_view(TvFace<C>& face, int slot, int32_t now_ms) {
  TvViewer& v = face.viewers[size_t(slot)];
  if (!in_match<C>(face.shown, v.follow)) v.follow = next_player<C>(face.shown, v.follow);
  typename C::End::Records::Player player = {};
  std::vector<typename C::End::Records::Entity> entities;
  if (v.follow >= 0) {
    player = face.shown.players[size_t(v.follow)].state;
    C::mark_followed(player);
  } else {
    C::nobody_followed(player, slot);
  }
  // With nobody followed: what everyone is shown.
  for (int n = 0; n < kMaxEntitiesOf<typename C::End::Records> - 1 &&
                  entities.size() < size_t(kSnapshotEntities);
       n++) {
    const TvEntity<typename C::Tv>& e = face.shown.entities[size_t(n)];
    if (!e.present || n == v.follow) continue;
    if (e.audience == TvFor::only && e.client != v.follow) continue;
    if (e.audience == TvFor::all_but && e.client == v.follow) continue;
    entities.push_back(e.state);
    entities.back().number = n;
  }
  SnapshotOut<typename C::End::Records> snap;
  snap.server_time = face.shown.server_time;
  snap.player = &player;
  snap.entities = entities;
  server_snapshot(face.end, slot, snap, now_ms);
  v.shown_ms = face.shown.server_time;
  face.snapshots++;
}

}  // namespace tv_face_detail

template <class C>
void tv_face_start(TvFace<C>& face, const TvFaceConfig& config, Send send) {
  face.config = config;
  ServerConfig c;
  c.max_clients = std::clamp(config.max_viewers, 1, int(C::End::kMaxClients));
  c.seed = config.seed;
  server_start(face.end, c, std::move(send));
  TvFace<C>* f = &face;
  face.end.admit = [f](int, const std::string& info) -> std::string {
    if (f->config.password.empty() || packet_info_value(info, "password") == f->config.password)
      return {};
    return "This TV asks for a password. Set it with password, then connect again.";
  };
}

template <class C>
void tv_face_receive(TvFace<C>& face, const net::Address& from, std::span<const uint8_t> datagram,
                     int32_t now_ms) {
  server_receive(face.end, from, datagram, now_ms);
}

template <class C>
void tv_face_show(TvFace<C>& face, const TvState<typename C::Tv>& state) {
  const std::string id = packet_info_value(state.strings[kCsSystemInfo], "sv_serverid");
  if (!face.have || id != face.source_id) {
    face.source_id = id;
    tv_face_detail::new_level(face, state);
  } else {
    for (int i = 0; i < kConfigStringsOf<typename C::End::Records>; i++)
      if (std::string now = tv_face_detail::string_for(face, state, i);
          now != face.end.game.strings[size_t(i)])
        server_set_string(face.end, i, now);
  }
  face.have = true;
  face.shown = state;
  for (const TvLine& line : state.lines) tv_face_detail::tell(face, line);
}

template <class C>
void tv_face_frame(TvFace<C>& face, int32_t now_ms) {
  server_frame(face.end, now_ms);
  tv_face_detail::take_events(face);
  if (!face.have) return;
  for (size_t slot = 0; slot < face.end.slots.size(); slot++) {
    if (face.end.slots[slot].state != SlotState::active) continue;
    if (face.viewers[slot].shown_ms == face.shown.server_time) continue;
    if (!server_snapshot_due(face.end, int(slot), now_ms)) continue;
    tv_face_detail::send_view(face, int(slot), now_ms);
  }
}

template <class C>
int tv_face_viewers(const TvFace<C>& face) {
  int count = 0;
  for (const ServerSlot<typename C::End>& s : face.end.slots)
    count += s.state >= SlotState::connected ? 1 : 0;
  return count;
}

}  // namespace ge::gen3
