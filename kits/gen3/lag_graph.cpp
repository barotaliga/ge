// The connection's graph and its interrupted notice: lag_graph.hpp.
//
// ge:summary The connection's graph laid out: two rings as bars, the notice, the join's packets fed
// ge:keywords gen3 lag-graph lagometer lag_graph lag-feed lag_frame lag_snapshot
// ge:skill gen3 ui net
// ge:test tests/gen3_lag_graph_test.cpp
#include "gen3/lag_graph.hpp"

#include <algorithm>
#include <cmath>

namespace ge::gen3 {

namespace {

using Kind = LagMark::Kind;
constexpr ui::Color kYellow{1, 1, 0, 1}, kBlue{0, 0, 1, 1}, kGreen{0, 1, 0, 1}, kRed{1, 0, 0, 1},
    kWhite{1, 1, 1, 1};

// The sample `back` places before a ring's newest.
template <class Ring>
auto before(const Ring& ring, uint32_t count, int back) {
  return ring[(count - 1 - static_cast<uint32_t>(back)) & (kLagKept - 1)];
}

void notice(const LagLook& look, const LagShown& in, std::vector<LagMark>& out) {
  if (!in.interrupted) return;
  constexpr std::string_view kWords = "Connection Interrupted";
  constexpr float kLetter = 16;
  out.push_back({Kind::words,
                 {(kFieldWide - kLetter * kWords.size()) / 2, 100, kLetter, kLetter},
                 kWhite,
                 kWords,
                 FieldSide::middle});
  // The plug shows for half a second in each second or so (512 ms on, 512 off).
  if (((in.time >> 9) & 1) == 0)
    out.push_back({Kind::picture, {look.x, look.y, kLagSquare, kLagSquare}, kWhite, look.plug});
}

}  // namespace

void lag_frame(LagMemory& m, int ahead) { m.frames[m.frame_count++ & (kLagKept - 1)] = ahead; }

void lag_snapshot(LagMemory& m, int ping, bool held_back) {
  const uint32_t at = m.snapshot_count++ & (kLagKept - 1);
  m.snapshots[at] = ping;
  m.held_back[at] = held_back;
}

void LagFeed::restart(const hud::NetHistory* net, int time, double now_s) {
  *this = {};
  taken_ = net != nullptr ? net->count : 0;
  snapshot_time_ = time, snapshot_at_ = now_s;
}

void LagFeed::frame(const hud::NetHistory& net, int time, bool held_back, double now_s) {
  // The snapshots, oldest first.
  if (net.count < taken_) taken_ = net.count, memory = {};
  const uint32_t fresh = std::min<uint32_t>(net.count - taken_, hud::kNetPackets);
  // The frame's snapshot is the newest packet when its time is new: its wait for the rate is
  // that packet's.
  const bool newest_waited = held_back && time != snapshot_time_;
  for (int i = static_cast<int>(fresh) - 1; i >= 0; i--) {
    const hud::PacketMark mark = hud::net_mark(net, i);
    if (mark == hud::PacketMark::lost)
      lag_snapshot(memory, kLagLost);
    else if (mark != hud::PacketMark::none && mark != hud::PacketMark::choked)
      lag_snapshot(memory,
                   static_cast<int>(std::lround(std::max(0.0f, hud::net_round_trip(net, i)))),
                   i == 0 && newest_waited);
  }
  taken_ = net.count;
  if (time != snapshot_time_) {
    snapshot_gap_ms_ = std::clamp(time - snapshot_time_, 0, 1000);
    snapshot_time_ = time, snapshot_at_ = now_s;
  }
  const double since_ms = std::clamp((now_s - snapshot_at_) * 1000.0, 0.0, 10000.0);
  lag_frame(memory, static_cast<int>(std::lround(since_ms)) - snapshot_gap_ms_);
}

void lag_graph(const LagMemory& m, const LagLook& look, const LagShown& in,
               std::vector<LagMark>& out) {
  if (!in.graph) {
    notice(look, in, out);
    return;
  }
  out.push_back({Kind::picture, {look.x, look.y, kLagSquare, kLagSquare}, kWhite, look.ground});
  const int columns = std::clamp(in.columns, 1, kLagKept);
  const float wide = kLagSquare / static_cast<float>(columns);  // one screen column, in field units
  // The newest sits one column past the graph's right edge: it is seen once the next comes.
  const auto bar = [&](int back, float top, float tall, ui::Color tint) {
    const float x = look.x + kLagSquare - wide * static_cast<float>(back);
    out.push_back({Kind::bar, {x, top, wide, tall}, tint, {}});
  };

  // Frames: a third of the square each way from a line a third down.
  const float reach = kLagSquare / 3, line = look.y + reach;
  for (int back = 0; back < columns; ++back) {
    const int ahead = before(m.frames, m.frame_count, back);
    if (ahead == 0) continue;
    const float tall =
        std::min(static_cast<float>(ahead < 0 ? -ahead : ahead) * reach / kLagFrameMs, reach);
    if (ahead > 0)
      bar(back, line - tall, tall, kYellow);
    else
      bar(back, line, tall, kBlue);
  }
  // Snapshots: up from the bottom, half the square at most.
  const float half = kLagSquare / 2, floor = look.y + kLagSquare;
  for (int back = 0; back < columns; ++back) {
    const int ping = before(m.snapshots, m.snapshot_count, back);
    if (ping == 0) continue;
    if (ping < 0) {
      bar(back, floor - half, half, kRed);
      continue;
    }
    const float tall = std::min(static_cast<float>(ping) * half / kLagPingMs, half);
    bar(back, floor - tall, tall, before(m.held_back, m.snapshot_count, back) ? kYellow : kGreen);
  }
  if (in.no_prediction) {
    out.push_back({Kind::words, {look.x, look.y, 16, 16}, kWhite, "snc"});
  }
  notice(look, in, out);
}

}  // namespace ge::gen3
