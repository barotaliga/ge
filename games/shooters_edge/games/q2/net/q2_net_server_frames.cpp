// Quake II's net server, the frames out (q2_net_server.hpp): the moves block, the rate, each
// client's frame sent, lag compensation's places, and the multiview recording.
//
// ge:summary Quake II's net server: frames sent under the rate, the moves block, multiview
// ge:keywords q2-server frame rate suppress-count rate-hold sv_maxrate sv_minrate multiview
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include <utility>

#include "shooters_edge/games/q2/net/q2_net_server_internal.hpp"
#include "shooters_edge/server/commands_ran.hpp"

namespace shooters_edge::net {

using namespace detail::q2_net_server;

namespace detail::q2_net_server {

// Every rules frame, counted from the level's start (a hosted library's are its tenths).
int64_t fast_of(const Q2NetServer& s) {
  return s.native != nullptr ? s.native->frame_number : s.game->fast_number;
}

// The frames a second client `c` is sent: every rules frame when it agreed to them, else ten.
int rate_slots(const Q2NetServer& s, const Q2NetClient& c) {
  if (!c.told_frames || s.native != nullptr) return kRateFrames;
  return std::clamp(s.game->fps, kRateFrames, kRateSlots);
}

// The other players' moves for client `i` (svc 124, q2_net_server.hpp) onto its frame.
void write_moves(const Q2NetServer& s, int i, std::vector<uint8_t>& b, size_t most) {
  most = std::min(most, kMovesBlockMost);
  if (b.size() + 2 > most) return;
  const Q2NetClient& c = s.clients[i];
  const size_t count_at = b.size() + 1;
  b.push_back(kSvcGeMoves);
  b.push_back(0);
  const auto u8 = [&b](int v) { b.push_back(static_cast<uint8_t>(v)); };
  const auto i16 = [&b](int v) {
    b.push_back(static_cast<uint8_t>(v & 0xFF));
    b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  };
  int n = 0;
  for (int j = 0; j < sh::kMaxClients && n < 30; j++) {
    const Q2NetClient& o = s.clients[j];
    if (j == i || o.stage != Q2Slot::active || o.last_cmd_at < 0) continue;
    const auto e = static_cast<size_t>(j) + 1;
    if (e >= c.wire.last.size() || !c.wire.last[e].present) continue;  // not in this frame
    const ge::classic::Q2State& m = s.game->players[j].move;
    if (m.type != ge::classic::Q2Type::normal) continue;
    if (b.size() + 38 > most) break;
    const double ms = (s.now - o.last_cmd_at) * 1000.0;
    u8(j);
    u8(static_cast<int>(std::clamp(ms + 0.5, 0.0, 255.0)));
    u8(static_cast<int>(m.type));
    for (int32_t v : m.origin) i16(v);
    for (int32_t v : m.velocity) i16(v);
    u8(m.flags);
    u8(m.time);
    i16(m.gravity);
    for (int16_t v : m.delta_angles) i16(v);
    const ge::classic::Q2Cmd& k = o.last_cmd;
    u8(k.buttons);
    for (int16_t v : k.angles) i16(v);
    i16(k.forward);
    i16(k.side);
    i16(k.up);
    n++;
  }
  b[count_at] = static_cast<uint8_t>(n);
}

// Reliable data onto the client's channel, `ends` where each of its messages ends: as few pieces as
// hold it, none past what one packet carries (the channel takes no longer one, and the client would
// be dropped for it).
void reliable_parts(Q2NetClient& c, const std::vector<uint8_t>& data,
                    const std::vector<size_t>& ends) {
  const size_t most = std::min(kMaxMsgLen - 16, c.ch.payload_most);
  size_t from = 0, to = 0;
  for (const size_t end : ends) {
    if (end - from > most && to > from) {
      channel_reliable(c.ch, data.data() + from, to - from);
      from = to;
    }
    to = end;
  }
  if (to > from) channel_reliable(c.ch, data.data() + from, to - from);
}

// The bytes sent client `c` over the last second (THE RATE).
int sent_lately(const Q2NetClient& c) {
  int sum = 0;
  for (int b : c.frame_sizes) sum += b;
  return sum;
}

// Some other player than `i` moved after `since`.
bool moved_since(const Q2NetServer& s, int i, double since) {
  for (int j = 0; j < sh::kMaxClients; j++)
    if (j != i && s.clients[j].stage == Q2Slot::active && s.clients[j].last_cmd_at > since)
      return true;
  return false;
}

void send_frames(Q2NetServer& s) {
  const int64_t tenth = frame_of(s), fast = fast_of(s);
  const bool fresh_tenth = tenth != s.written_frame, fresh_fast = fast != s.written_fast;
  s.written_frame = tenth;
  s.written_fast = fast;
  // The cut's links, once a frame: a hosted library's are taken with its view.
  const sv::Q2Sight* sight = nullptr;
  if (fresh_fast && s.cfg.cut_to_view) {
    if (s.native != nullptr) {
      sight = &s.native->raw.sight;
    } else {
      sv::q2_sight_reset(s.sight, s.game->map.get());
      sv::q2_sight_link_rules(s.sight, **s.rules);
      const sv::Q2Server* q = sv::q2_of(*s.rules);
      s.sight.groups = q != nullptr ? sv::map_area_groups(*q) : std::vector<int32_t>{};
      sight = &s.sight;
    }
  }
  const bool paused = *s.rules && (*s.rules)->paused;
  std::vector<uint8_t> block, rel, extra;
  std::vector<size_t> extra_ends;
  const auto ends = [&] { extra_ends.push_back(extra.size()); };
  // The commands the frame ran of the player each spectator follows, to be told with his next
  // frame.
  const auto watching = [&s](int i) {
    const Q2NetClient& c = s.clients[i];
    return s.game != nullptr && c.stage == Q2Slot::active && s.game->players[i].chase >= 0 &&
           ge::replay::may_watch_commands(c.spectator, c.told_watched, s.cfg.demo_inputs);
  };
  std::vector<ge::replay::PlayerCommand> ran;
  bool read = false;
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!watching(i)) continue;
    if (!std::exchange(read, true)) {
      q2_ran_commands(*s.rules, ran);
      // A chaser isn't told how the server turned the player he follows, so the views are whole.
      for (ge::replay::PlayerCommand& r : ran)
        for (int k = 0; k < 3 && r.player < static_cast<uint32_t>(sh::kMaxClients); k++)
          r.view[k] +=
              static_cast<float>(s.game->players[r.player].move.delta_angles[k]) * (360.0f / 65536);
    }
    s.clients[i].watched.follow(static_cast<uint32_t>(s.game->players[i].chase));
    s.clients[i].watched.add(ran);
  }
  for (int i = 0; i < sh::kMaxClients; i++) {
    Q2NetClient& c = s.clients[i];
    if (c.stage == Q2Slot::free || c.stage == Q2Slot::dummy) continue;
    if (c.stage == Q2Slot::zombie) {  // the disconnect resent until the client has it
      if (channel_reliable_backlog(c.ch) > 0 && s.now - c.sent >= 0.1) transmit(s, c, nullptr, 0);
      continue;
    }
    if (c.ch.overflow) {
      drop(s, i, "overflowed");
      continue;
    }
    if (!c.signon_queue.empty()) feed_signon(c);
    // Reliable data alone: in the signon, after `nogamedata`, and while a file comes down. A
    // packet heard since the last one sent is answered within kSignonAnswer_s: the client resends
    // a lost command only once an acknowledgement shows it missing, so on a lossy link the
    // once-a-second keepalive alone would hold the join a second for each command lost.
    if (c.stage == Q2Slot::signon || c.no_game_data || c.downloading) {
      q2_download_piece(s, c);
      if (channel_reliable_backlog(c.ch) > 0 || s.now - c.sent >= 1.0 ||
          (c.heard > c.sent && s.now - c.sent >= kSignonAnswer_s))
        transmit(s, c, nullptr, 0);
      continue;
    }
    // A stock client is sent the tenths; one that agreed every frame, each rules frame.
    const bool fresh = c.told_frames ? fresh_fast : fresh_tenth;
    const int64_t frame = c.told_frames ? fast : tenth;
    const int slots = rate_slots(s, c);
    if (!fresh) {
      // Paused (a timeout): no frame comes, so the words said meanwhile and the acknowledgement of
      // what the client sends go alone, or a second command would wait on the first until play.
      if (paused && (channel_reliable_backlog(c.ch) > 0 || s.now - c.sent >= 1.0)) {
        transmit(s, c, nullptr, 0);
        continue;
      }
      if (s.cfg.moves_between && c.told_moves && s.native == nullptr && (s.ticks & 1) == 0 &&
          moved_since(s, i, c.moves_sent) && sent_lately(c) <= c.rate) {
        block.clear();
        write_moves(s, i, block, kMovesBlockMost);
        if (block[1] == 0) continue;
        c.frame_sizes[frame % slots] += static_cast<int>(block.size());  // the frame's second
        transmit(s, c, block.data(), block.size());
        c.moves_sent = s.now;
      }
      continue;
    }
    // The newer channel still sending a datagram's pieces: the next piece in place of this frame.
    if (channel_sending_pieces(c.ch)) {
      transmit(s, c, nullptr, 0);
      if (c.wire.suppress < 255) c.wire.suppress++;
      continue;
    }
    // THE RATE: past it over the last second, this frame is held back.
    int& size = c.frame_sizes[frame % slots];
    if (sent_lately(c) > c.rate) {
      size = 0;
      if (c.wire.suppress < 255) c.wire.suppress++;
      c.held++;
      continue;
    }
    if (c.acked <= 0) {
      sv::q2_resync(c.wire);
      c.full_frames++;
    } else if (c.acked != c.wire.last_frame) {  // from the newest frame it holds, if still kept
      const Q2NetClient::SentFrame& base = c.sent_frames[c.acked & 15];
      if (base.number == c.acked) {
        const size_t numbers = c.wire.last.size();
        c.wire.last.assign(base.entities.begin(), base.entities.end());
        c.wire.last.resize(numbers);
        c.wire.last_player = base.player;
        c.wire.last_frame = c.acked;
      } else {
        sv::q2_resync(c.wire);
        c.full_frames++;
      }
    }
    rel.clear();
    c.wire.sight = sight;
    if (c.protocol != kQ2NetProtocol) {  // what the client asked to be left out, the frame's flags
      const bool on = c.asked[kQ2SetRecording] != 0;
      c.wire.asked = {.no_gun = c.asked[kQ2SetNoGun],
                      .no_blend = c.asked[kQ2SetNoBlend] != 0,
                      .recording = on,
                      .no_gibs = c.asked[kQ2SetNoGibs] != 0,
                      .no_footsteps = c.asked[kQ2SetNoFootsteps] != 0,
                      .no_predict = c.asked[kQ2SetNoPredict] != 0,
                      .no_flares = c.asked[kQ2SetNoFlares] != 0};
      c.wire.frame_flags = c.frame_flags;
      c.frame_flags = 0;
    }
    extra.clear();
    extra_ends
        .clear();  // what this server tells beside the frame, after the rules' own reliable data
    if (c.told_share && s.game != nullptr) {  // the easy jump's share, when it changed
      const double share = std::clamp(static_cast<double>(s.game->sv.set.move.speedjump), 0.0, 1.0);
      const int milli = static_cast<int>(ge::core::num::round(share * 1000));
      if (milli != c.share_sent) {
        extra.push_back(kSvcGeShare);
        extra.push_back(static_cast<uint8_t>(milli & 255));
        extra.push_back(static_cast<uint8_t>(milli >> 8));
        ends();
        c.share_sent = milli;
      }
    }
    if (c.told_match && c.match_sent != s.match_status) {  // the match's phase, when it changed
      extra.push_back(kSvcGeMatch);
      extra.insert(extra.end(), s.match_status.begin(), s.match_status.end());
      extra.push_back(0);
      ends();
      c.match_sent = s.match_status;
    }
    if (c.told_scores && s.game != nullptr) {  // every player's frags, when they changed
      std::vector<uint8_t> m = q2_scores_message(s);
      if (m != c.scores_sent) {
        extra.push_back(kSvcGeScores);
        extra.insert(extra.end(), m.begin(), m.end());
        ends();
        c.scores_sent = std::move(m);
      }
    }
    if (c.told_back) write_items_back(s, c, extra, extra_ends);
    if (c.told_arsenal && s.game != nullptr) {  // the weapons held and the ammunition, when changed
      const std::vector<uint8_t> a = q2_arsenal_message(s.game->players[i].body);
      if (a != c.arsenal_sent) {
        extra.push_back(kSvcGeArsenal);
        extra.insert(extra.end(), a.begin(), a.end());
        ends();
        c.arsenal_sent = a;
      }
    }
    // His team's lines twice a second, each when it changed and all of them every fourth time
    // (a client drops a line it has not heard for 5 s): a spectator's every player, and with
    // `sv_teaminfo` a player's teammates. A stuffed comment, so any client takes it.
    if (s.game != nullptr && s.native == nullptr && s.now - c.team_told >= 0.5) {
      c.team_told = s.now;
      if (++c.team_round % 4 == 0) c.team_sent.clear();
      c.team_sent.resize(sh::kMaxClients);
      for (int k = 0; k < sh::kMaxClients; k++) {
        const Q2NetClient& o = s.clients[k];
        if (k == i || o.stage != Q2Slot::active || o.spectator) continue;
        if (!c.spectator && !(s.cfg.team_info && sv::fight_teammates(*s.game, i, k))) continue;
        std::string line = ge::shooter::team_info_line(sv::sq_team_info(*s.game, k));
        if (line == c.team_sent[static_cast<size_t>(k)]) continue;
        extra.push_back(kSvcStuffText);
        extra.insert(extra.end(), line.begin(), line.end());
        extra.push_back(0);
        ends();
        c.team_sent[static_cast<size_t>(k)] = std::move(line);
      }
    }
    if (c.told_tag && !c.tag_sent && !s.account_tag.empty()) {  // the logins' key, once known
      extra.push_back(kSvcGeAccountKey);
      extra.insert(extra.end(), s.account_tag.begin(), s.account_tag.end());
      extra.push_back(0);
      ends();
      c.tag_sent = true;
    }
    if (*s.rules && c.info_seen != (*s.rules)->settings_changes) {  // `cr_` keys changed mid-map
      c.info_seen = (*s.rules)->settings_changes;
      for (const auto& pair : (*s.rules)->serverinfo) {
        if (std::ranges::find(c.info_sent, pair) != c.info_sent.end()) continue;
        const std::string line = sv::q2_info_line(pair.first, pair.second);
        extra.push_back(kSvcStuffText);
        extra.insert(extra.end(), line.begin(), line.end());
        extra.push_back(0);
        ends();
      }
      c.info_sent = (*s.rules)->serverinfo;
    }
    if (c.told_feel && s.game != nullptr) {  // the move's feel, when it changed
      const std::vector<uint8_t> feel = q2_feel_message(sv::q2_move_feel(*s.game));
      if (feel != c.feel_sent) {
        extra.push_back(kSvcGeFeel);
        extra.insert(extra.end(), feel.begin(), feel.end());
        ends();
        c.feel_sent = feel;
      }
    }
    // The frame sized to the packet's room after the reliable data it carries (what was told above
    // too), so a long reliable message costs the frame its last entities, effects and sounds, not
    // the frame. A Quake II client reads at most 1400 bytes after the header, whatever the channel
    // allows (`payload_most`); a newer channel cuts a long packet into pieces, so its frame keeps
    // the block's own cap.
    size_t room = channel_unreliable_room(c.ch, &c.wire.room_grows);
    if (c.wire.room_grows) room -= std::min(room, extra.size());
    c.wire.room = c.ch.fragments ? 0 : std::max<size_t>(1, room);
    // A client the node carries takes its entities as snapshots (q2_native_ents.hpp), save on the
    // extended limits' second level, whose relative origins only the classic list carries.
    c.wire.entities_elsewhere = s.native == nullptr && s.native_ents.on && c.wire.opt.ext < 2 &&
                                gn::tunnel_carried(*s.tunnel, c.address);
    if (s.native != nullptr)
      sv::q2_frame_raw(c.wire, s.native->raw, static_cast<int32_t>(frame), block, rel);
    else
      sv::q2_frame(c.wire, **s.rules, static_cast<int32_t>(frame), &s.game->players[i].move, block,
                   &rel);
    Q2NetClient::SentFrame& kept = c.sent_frames[c.wire.last_frame & 15];
    kept.number = c.wire.last_frame;
    size_t upto = c.wire.last.size();  // kept up to the last one shown; no allocation once grown
    while (upto > 0 && !c.wire.last[upto - 1].present) upto--;
    kept.entities.assign(c.wire.last.begin(), c.wire.last.begin() + ptrdiff_t(upto));
    kept.player = c.wire.last_player;
    if (c.told_moves && s.native == nullptr) {
      const size_t taken = (c.wire.room_grows ? rel.size() : 0) + (c.native_moves ? 5 : 0);
      write_moves(s, i, block, c.ch.fragments ? kMovesBlockMost : room - std::min(room, taken));
      c.moves_sent = s.now;
    }
    if (c.native_moves) {  // the newest of his moves through the node this frame has run
      block.push_back(kSvcGeMoved);
      for (int k = 0; k < 4; k++) block.push_back(static_cast<uint8_t>(c.moved >> (8 * k)));
    }
    std::vector<uint8_t> told;
    if (watching(i) && c.watched.packet(told)) {  // what the player he follows did since
      const size_t taken = (c.wire.room_grows ? rel.size() : 0) + 3;

      if (c.ch.fragments || block.size() + told.size() + taken <= room) {
        block.push_back(kSvcWatched);
        block.push_back(static_cast<uint8_t>(told.size() & 255));
        block.push_back(static_cast<uint8_t>(told.size() >> 8));
        block.insert(block.end(), told.begin(), told.end());
      }
    }
    reliable_parts(c, rel, c.wire.reliable_ends);
    reliable_parts(c, extra, extra_ends);
    size = static_cast<int>(block.size());
    transmit(s, c, block.data(), block.size());
    for (int k = 0; k < c.packet_dup; k++) {  // `packetdup`: the same datagram again
      send_to(s, c.address, c.last_out.data(), c.last_out.size());
      size += static_cast<int>(c.last_out.size());
    }
    const int32_t number = c.wire.last_frame;  // as the client acknowledges it (they start at 1)
    c.sent_frame[number & 63] = number;
    c.sent_at[number & 63] = s.now;
    c.frames++;
  }
}

// Where `target`'s player was as `shooter`'s screen showed him, and his box then (our rules'
// `lag_place`); false when the shooter is not rewound (a bot, or `cl_antilag 0`).
bool lag_place(void* ctx, int shooter, int target, sh::Vec3f& at, sh::Vec3f& mins,
               sh::Vec3f& maxs) {
  const Q2NetServer& s = *static_cast<const Q2NetServer*>(ctx);
  if (shooter < 0 || shooter >= sh::kMaxClients || target < 0 || target >= sh::kMaxClients ||
      shooter == target)
    return false;
  const Q2NetClient& sc = s.clients[shooter];
  const Q2NetClient& tc = s.clients[target];
  // A bot aims at where players are; a bot is never moved.
  if (sc.stage != Q2Slot::active || tc.stage != Q2Slot::active || tc.spectator) return false;
  if (!sh::antilag_wanted(info_get(sc.userinfo, "cl_antilag"))) return false;
  const bool known = sc.acked > 0 && sc.sent_frame[sc.acked & 63] == sc.acked;
  const double acked = known ? sc.sent_at[sc.acked & 63] : s.now;
  const double when =
      sh::antilag_target(acked, sc.ping_s, 77, s.now, s.cfg.antilag_exact,
                         s.cfg.antilag_max_ms / 1000.0, s.cfg.antilag_interp ? s.game->step : 0.0);
  const int32_t* v = s.game->players[target].move.velocity;
  const sh::Vec3f velocity{float(v[0]) * 0.125f, float(v[1]) * 0.125f, float(v[2]) * 0.125f};
  sh::AntilagPlace p;
  if (!sh::antilag_place(sh::antilag_ring(s.antilag, target), when, velocity, p)) return false;
  at = p.origin;
  mins = p.mins;
  maxs = p.maxs;
  return true;
}

}  // namespace detail::q2_net_server

int64_t q2_net_frame(const Q2NetServer& s) { return frame_of(s); }

int q2_net_slots(const Q2NetServer& s) {
  return std::min(sh::kMaxClients, s.cfg.max_clients + std::max(0, s.cfg.max_spectators));
}

int q2_net_clients(const Q2NetServer& s) {
  int n = 0;
  for (const Q2NetClient& c : s.clients) n += q2_held(c) ? 1 : 0;
  return n;
}

namespace detail::q2_net_server {

// The multiview recorder's turn (q2_mvd_server.hpp): its viewers each tick, a level's game state
// and a block each 10 Hz rules frame (our rules only: a hosted library's world is its own).
void record_multiview(Q2NetServer& s) {
  if (s.mvd.cfg.enable <= 0) return;
  q2_mvd_pump(s.mvd, s.now);
  if (s.game == nullptr) return;
  sv::Mvd2Capture cap;
  for (int i = 0; i < sh::kMaxClients; i++) cap.moves[i] = &s.game->players[i].move;
  const int64_t frame = frame_of(s);
  const bool level = s.mvd_level;
  if (!level && frame == s.mvd_frame) return;
  s.mvd_level = false;
  s.mvd_frame = frame;
  q2_mvd_dummy_before(s, level, cap);  // the recorder's spectator first (q2_mvd_dummy.hpp)
  if (level)
    q2_mvd_level(s.mvd, **s.rules, s.cfg.wire, cap, s.now);
  else
    q2_mvd_frame(s.mvd, **s.rules, s.cfg.wire, cap, s.now);
  q2_mvd_dummy_after(s);
}

}  // namespace detail::q2_net_server

void q2_ran_commands(const sv::RulesRunner& rules, std::vector<ge::replay::PlayerCommand>& out) {
  const size_t first = out.size();
  sv::ran_commands((*rules).sv, out);
  const sv::Q2Server* q = sv::q2_of(rules);
  if (q == nullptr) return;
  for (size_t i = first; i < out.size(); i++)
    if (out[i].player < static_cast<uint32_t>(sh::kMaxClients))
      out[i].weapon = static_cast<uint32_t>(q->players[out[i].player].hand.weapon + 1);
}

}  // namespace shooters_edge::net
