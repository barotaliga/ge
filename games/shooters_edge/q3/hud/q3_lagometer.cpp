// Quake III Arena's lagometer: q3_lagometer.hpp.
//
// ge:summary Quake III Arena's lagometer laid out: two rings as bars, the interrupted notice
// ge:keywords q3 lagometer q3_lagometer_layout q3_lag_frame q3_lag_snapshot
// ge:skill ui shooter net
// ge:test tests/shooters_edge_q3_lagometer_test.cpp
#include "shooters_edge/q3/hud/q3_lagometer.hpp"

#include <algorithm>

namespace shooters_edge::hud {

namespace {

constexpr float kSide = 48;
constexpr float kLeft = kQ3FieldWidth - kSide, kTop = kQ3FieldHeight - kSide;
constexpr Q3Tint kYellow{1, 1, 0, 1}, kBlue{0, 0, 1, 1}, kGreen{0, 1, 0, 1}, kRed{1, 0, 0, 1};

Q3HudOp& add(std::vector<Q3HudOp>& out, Q3HudOp::Kind kind, float x, float y, float w, float h,
             Q3Tint tint) {
  Q3HudOp& op = out.emplace_back();
  op.kind = kind;
  op.x = x, op.y = y, op.w = w, op.h = h;
  op.tint = tint;
  op.anchor = Q3Anchor::right;  // the graph's corner; the notice in the middle says otherwise
  return op;
}

// The sample `back` places before a ring's newest.
template <class Ring>
auto before(const Ring& ring, uint32_t count, int back) {
  return ring[(count - 1 - static_cast<uint32_t>(back)) & (kQ3LagKept - 1)];
}

void notice(const Q3LagInput& in, std::vector<Q3HudOp>& out) {
  if (!in.interrupted) return;
  constexpr std::string_view kWords = "Connection Interrupted";
  Q3HudOp& line = add(out, Q3HudOp::Kind::text, kQ3FieldWidth / 2 - 8 * kWords.size(), 100, 16, 16,
                      {1, 1, 1, 1});
  line.text = kWords;
  line.shadow = true;
  line.anchor = Q3Anchor::centre;
  // The plug shows for half a second in each second or so (512 ms on, 512 off).
  if (((in.time >> 9) & 1) == 0)
    add(out, Q3HudOp::Kind::picture, kLeft, kTop, kSide, kSide, {1, 1, 1, 1}).name = "gfx/2d/net";
}

}  // namespace

void q3_lag_frame(Q3LagMemory& m, int ahead) {
  m.frames[m.frame_count++ & (kQ3LagKept - 1)] = ahead;
}

void q3_lag_snapshot(Q3LagMemory& m, int ping, bool held_back) {
  const uint32_t at = m.snapshot_count++ & (kQ3LagKept - 1);
  m.snapshots[at] = ping;
  m.held_back[at] = held_back;
}

void q3_lagometer_layout(const Q3LagMemory& m, const Q3LagInput& in, std::vector<Q3HudOp>& out) {
  if (!in.graph) {
    notice(in, out);
    return;
  }
  add(out, Q3HudOp::Kind::picture, kLeft, kTop, kSide, kSide, {1, 1, 1, 1}).name = "lagometer";
  const int columns = std::clamp(in.columns, 1, kQ3LagKept);
  const float wide = kSide / static_cast<float>(columns);  // one screen column, in field units
  // A bar's left edge: the newest sits one column past the graph's right edge and is never seen.
  const auto left_of = [&](int back) { return kQ3FieldWidth - wide * static_cast<float>(back); };

  // Frames: a third of the square each way from a line a third down.
  const float reach = kSide / 3, line = kTop + reach;
  for (int back = 0; back < columns; ++back) {
    const int ahead = before(m.frames, m.frame_count, back);
    if (ahead == 0) continue;
    const float tall =
        std::min(static_cast<float>(ahead < 0 ? -ahead : ahead) * reach / kQ3LagFrameMs, reach);
    if (ahead > 0)
      add(out, Q3HudOp::Kind::fill, left_of(back), line - tall, wide, tall, kYellow);
    else
      add(out, Q3HudOp::Kind::fill, left_of(back), line, wide, tall, kBlue);
  }
  // Snapshots: up from the bottom, half the square at most.
  const float half = kSide / 2, floor = kTop + kSide;
  for (int back = 0; back < columns; ++back) {
    const int ping = before(m.snapshots, m.snapshot_count, back);
    if (ping == 0) continue;
    if (ping < 0) {
      add(out, Q3HudOp::Kind::fill, left_of(back), floor - half, wide, half, kRed);
      continue;
    }
    const float tall = std::min(static_cast<float>(ping) * half / kQ3LagPingMs, half);
    add(out, Q3HudOp::Kind::fill, left_of(back), floor - tall, wide, tall,
        before(m.held_back, m.snapshot_count, back) ? kYellow : kGreen);
  }
  if (in.no_prediction) {
    Q3HudOp& words = add(out, Q3HudOp::Kind::text, kLeft, kTop, 16, 16, {1, 1, 1, 1});
    words.text = "snc";
    words.shadow = true;
  }
  notice(in, out);
}

}  // namespace shooters_edge::hud
