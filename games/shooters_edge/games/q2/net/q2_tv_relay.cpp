// Our TV for Quake II end to end (q2_tv_relay.hpp): the watcher's new blocks broadcast,
// the node's delayed stream unpacked, the blocks served by the face.
//
// ge:summary Quake II TV relay's steps: the watcher's blocks through a TV node to the face
// ge:keywords tv q2 watcher broadcast tv-node delay unpack relay redial
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_tv_face_test.cpp
#include "shooters_edge/games/q2/net/q2_tv_relay.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

#include "core/libm/libm.hpp"
#include "shooters_edge/games/q2/client/q2_demo_hidden.hpp"

namespace shooters_edge::net {

namespace {

constexpr double kRedial = 5;
constexpr double kStatusEvery = 5;
constexpr double kPatience = 6;  // a server silent this long is said not to answer
constexpr double kEach = 20;     // seconds the camera keeps a player
constexpr size_t kLogKept = 256;

void note(Q2TvRelay& r, std::string line) {
  if (r.log.size() < kLogKept) r.log.push_back(std::move(line));
}

uint32_t length_at(const std::vector<uint8_t>& b, size_t at) {
  return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
         static_cast<uint32_t>(b[at + 2]) << 16 | static_cast<uint32_t>(b[at + 3]) << 24;
}

float wrap(float a) {
  while (a > 180) a -= 360;
  while (a < -180) a += 360;
  return a;
}

// The players the server names, the watcher aside.
int others(const client::DemoState& s) {
  int n = 0;
  for (int i = 0; i < static_cast<int>(s.names.size()); i++)
    if (i != s.player && !s.names[static_cast<size_t>(i)].empty()) n++;
  return n;
}

// THE CHASE: a watcher's attack key has the server's own chase camera follow a player (never
// inside a wall, and wherever on the map that player is, with that player's status bar), and the
// jump key moves it on to the next one: here every 20 s. A chased view is frozen or a dead
// player's, never a spectator's, which says whether the key was heard. While it is not, the key is
// pressed again after 2 s, then 4, up to every 32 s (a server may have no such camera), and the
// watcher flies its own way meanwhile. False: not chasing.
bool chase(Q2TvRelay& r, sh::MoveCmd& m) {
  constexpr double kPress = 0.15, kFirst = 2, kLongest = 32;
  constexpr int kSpectator = 1;  // the player state's move type
  const double now = r.watcher.now;
  const client::Demo& d = r.watcher.demo;
  if (d.last_frame < 0) return false;
  const bool chasing = d.views[static_cast<size_t>(d.last_frame & 15)].pm_type != kSpectator;
  const double since = now - r.pressed;
  if (chasing) {
    r.chase_wait = kFirst;
    if (since >= kEach) r.pressed = now, r.pressed_jump = true;
  } else if (since >= r.chase_wait && others(d.state) > 0) {
    r.pressed = now, r.pressed_jump = false;
    r.chase_wait = std::min(r.chase_wait * 2, kLongest);
  }
  if (now - r.pressed < kPress) {
    if (r.pressed_jump)
      m.up = 200;
    else
      m.buttons = sh::kButtonAttack;
  }
  return chasing;
}

// THE CAMERA where the server has none: the watcher, a spectator flying free, follows one player
// at a time from behind and above, looking at them, for 20 s or until they are gone, then the next.
// The move's angles are steered by what the server shows back (the view it sends holds the
// server's own turn on top of the move's), so the camera needs no knowledge of that turn.
sh::MoveCmd director(Q2TvRelay& r) {
  const client::DemoState& s = r.watcher.demo.state;
  sh::MoveCmd m;
  m.angles = r.aim;
  if (chase(r, m)) return m;
  const int own = s.player + 1;
  auto shown = [&](int n) {
    return n > 0 && n != own && n < static_cast<int>(s.entities.size()) &&
           s.entities[static_cast<size_t>(n)].present && s.entities[static_cast<size_t>(n)].model;
  };
  if (!shown(r.target) || r.watcher.now - r.target_since > kEach) {
    const int from = r.target;
    for (int k = 1; k <= 32; k++) {
      const int n = (from + k - 1) % 32 + 1;
      if (shown(n)) {
        r.target = n;
        r.target_since = r.watcher.now;
        break;
      }
    }
  }
  if (!shown(r.target)) return m;
  const client::DemoEntity& t = s.entities[static_cast<size_t>(r.target)];
  const double yaw = static_cast<double>(t.angles.y) * 3.14159265358979323846 / 180;
  const sh::Vec3f spot = {t.origin.x - static_cast<float>(ge::core::libm::cos(yaw)) * 140,
                          t.origin.y - static_cast<float>(ge::core::libm::sin(yaw)) * 140,
                          t.origin.z + 64};
  const sh::Vec3f look = {t.origin.x - s.eye.x, t.origin.y - s.eye.y, t.origin.z + 16 - s.eye.z};
  const double flat = std::sqrt(static_cast<double>(look.x * look.x + look.y * look.y));
  const auto want_yaw =
      static_cast<float>(ge::core::libm::atan2(look.y, look.x) * 180 / 3.14159265358979323846);
  const auto want_pitch =
      static_cast<float>(-ge::core::libm::atan2(look.z, flat) * 180 / 3.14159265358979323846);
  r.aim.y = wrap(r.aim.y + 0.3f * wrap(want_yaw - s.angles.y));
  r.aim.x = r.aim.x + 0.3f * wrap(want_pitch - s.angles.x);
  m.angles = r.aim;
  // The way to the spot in the view's own axes.
  const sh::Vec3f to = {spot.x - s.eye.x, spot.y - s.eye.y, spot.z - s.eye.z};
  const double vy = static_cast<double>(s.angles.y) * 3.14159265358979323846 / 180;
  const auto c = static_cast<float>(ge::core::libm::cos(vy));
  const auto n = static_cast<float>(ge::core::libm::sin(vy));
  auto axis = [](float v) { return static_cast<int16_t>(v > 400 ? 400 : v < -400 ? -400 : v); };
  m.forward = axis(3 * (to.x * c + to.y * n));
  m.side = axis(3 * (to.x * n - to.y * c));
  if (m.up == 0) m.up = axis(3 * to.z);
  return m;
}

void tell(Q2TvRelay& r, std::string text) {
  if (r.pages != nullptr) tv_notice_say(r.pages->notice, std::move(text));
}

// The scores and pings of the server's newest status answer, as a block of the broadcast: a server
// says them nowhere else a watcher reads (q2_demo_hidden.hpp). Its rows name players, the
// recording's slots: two of one name are taken in order.
void tell_roster(Q2TvRelay& r) {
  if (r.watcher.told_statuses == r.statuses_told) return;
  r.statuses_told = r.watcher.told_statuses;
  const client::DemoState& s = r.watcher.demo.state;
  std::vector<client::Q2RosterRow> rows;
  uint32_t taken = 0;
  for (const gn::ServerPlayer& p : r.watcher.told_status.roster)
    for (int k = 0; k < static_cast<int>(s.names.size()); k++) {
      if ((taken >> k & 1U) != 0 || s.names[static_cast<size_t>(k)] != p.name) continue;
      taken |= 1U << k;
      rows.push_back({k, p.frags, p.ping_ms});
      break;
    }
  if (!rows.empty()) client::q2_broadcast_block(*r.broadcast, client::q2_roster_block(rows));
}

void dial(Q2TvRelay& r, int64_t now_us) {
  Q2ClientConfig wc;
  wc.name = r.cfg.watcher;
  wc.spectator = true;
  wc.spectator_password = r.cfg.server_password;
  wc.whole_every = r.cfg.whole_every;
  wc.qport = static_cast<uint16_t>(r.cfg.first_qport + (r.dials & 0xff));
  if (r.pages != nullptr) wc.status_every = kStatusEvery;
  wc.brain = [&r](int) { return director(r); };
  q2_client_start(r.watcher, *r.watcher_port, r.server, wc, static_cast<double>(now_us) / 1e6);
  r.taken = 0;
  r.statuses_told = 0;
  r.dialled_at = static_cast<double>(now_us) / 1e6;
  if (r.dials++ == 0) tell(r, kTvJoining);
}

}  // namespace

void q2_tv_relay_open(Q2TvRelay& r, gn::Transport& watcher_port, gn::Transport& face_port,
                      const gn::Address& server, const Q2TvRelayConfig& cfg, int64_t now_us) {
  r.cfg = cfg;
  r.server = server;
  r.watcher_port = &watcher_port;
  r.face_port = &face_port;
  r.broadcast = std::make_unique<client::Q2Broadcast>();
  client::q2_broadcast_begin(*r.broadcast, 0);
  r.node.config.name = cfg.face.name;
  r.node.config.delay_ms = static_cast<int64_t>(cfg.delay_s * 1000);
  ge::tv::tv_join(r.node, 0);
  ge::tv::tv_receive(r.node, 0, ge::tv::tv_hello("Quake II face", false));
  q2_tv_start(r.face, face_port, cfg.face);
  dial(r, now_us);
}

void q2_tv_relay_open_pages(Q2TvRelay& r, gn::Transport& watcher_port, TvPages& pages,
                            const gn::Address& server, const Q2TvRelayConfig& cfg, int64_t now_us) {
  r.cfg = cfg;
  r.server = server;
  r.watcher_port = &watcher_port;
  r.pages = &pages;
  r.broadcast = std::make_unique<client::Q2Broadcast>();
  r.broadcast->keyframe_levels = true;
  dial(r, now_us);
}

void q2_tv_relay_update(Q2TvRelay& r, int64_t now_us) {
  const double now = static_cast<double>(now_us) / 1e6;
  const int64_t now_ms = now_us / 1000;
  // The watcher, and its new blocks into the broadcast.
  if (r.watcher.stage == ClientStage::dropped) {
    if (r.retry_at <= 0) {
      r.retry_at = now + kRedial;
      tell(r, r.watcher.refused == "the server stopped answering"
                  ? kTvNoAnswer
                  : tv_turned_away(r.watcher.refused));
      note(r, "the server let the watcher go (" + r.watcher.refused + "); dialling again in 5 s");
    } else if (now >= r.retry_at) {
      r.retry_at = 0;
      dial(r, now_us);
    }
  } else {
    q2_client_tick(r.watcher, now_us);
    if (now - r.dialled_at > kPatience &&
        (r.watcher.stage == ClientStage::challenge || r.watcher.stage == ClientStage::connect))
      tell(r, kTvNoAnswer);
  }
  if (!r.begun) {
    // The pages' node holds the broadcast's header from the start: it tells whoever waits nothing
    // before it has one.
    if (r.pages != nullptr && !r.pages->host.tv.have_header) {
      client::q2_broadcast_begin(*r.broadcast, 0, 0, {{"server", gn::to_string(r.server)}});
      ge::tv::tv_feed(r.pages->host.tv, client::q2_broadcast_fresh(*r.broadcast), now_ms);
    }
    if (r.pages != nullptr && r.watcher.stage != ClientStage::active)
      return tv_pages_update(*r.pages, now_us);
    r.begun = true;
  }
  const std::vector<uint8_t>& rec = r.watcher.demo.bytes;
  while (r.taken + 4 <= rec.size()) {
    const uint32_t len = length_at(rec, r.taken);
    if (len == 0xffffffffu || r.taken + 4 + len > rec.size()) break;
    client::q2_broadcast_block(*r.broadcast,
                               std::span<const uint8_t>(rec.data() + r.taken + 4, len));
    r.taken += 4 + len;
  }
  if (r.pages != nullptr && r.watcher.stage == ClientStage::active) {
    tell_roster(r);
    tv_node_map(r.pages->host.tv, r.watcher.demo.state.map);
  }
  const std::span<const uint8_t> fresh = client::q2_broadcast_fresh(*r.broadcast);
  ge::tv::Node& node = r.pages != nullptr ? r.pages->host.tv : r.node;
  if (!fresh.empty() && !ge::tv::tv_feed(node, fresh, now_ms) && r.error != node.error) {
    r.error = node.error;
    note(r, "the broadcast stopped: " + r.error);
  }
  if (r.pages != nullptr) return tv_pages_update(*r.pages, now_us);
  // The node's delayed stream back into blocks, and the blocks to the face.
  bool more = false;
  ge::tv::tv_update(r.node, now_ms, [&](int, std::span<const uint8_t> msg) {
    if (!ge::tv::watch_receive(r.watch, msg)) return false;
    more = true;
    return true;
  });
  if (more && r.watch.have_header) {
    std::string error;
    if (!client::unpack_more(r.unpacker, r.watch.stream, r.blocks, error) && error != r.error) {
      r.error = error;
      note(r, "the delayed stream did not unpack: " + error);
    }
  }
  while (r.served + 4 <= r.blocks.size()) {
    const uint32_t len = length_at(r.blocks, r.served);
    if (len == 0xffffffffu || r.served + 4 + len > r.blocks.size()) break;
    q2_tv_block(r.face, std::span<const uint8_t>(r.blocks.data() + r.served + 4, len));
    r.served += 4 + len;
  }
  if (r.served > (1u << 20)) {  // what was served is let go
    r.blocks.erase(r.blocks.begin(), r.blocks.begin() + static_cast<std::ptrdiff_t>(r.served));
    r.served = 0;
  }
  q2_tv_frame(r.face, now_us);
}

void q2_tv_relay_close(Q2TvRelay& r) {
  if (r.pages == nullptr) q2_tv_stop(r.face);
  q2_client_stop(r.watcher);
}

}  // namespace shooters_edge::net
