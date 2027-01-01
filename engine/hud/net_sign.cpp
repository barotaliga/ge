// The poor connection's sign (net_sign.hpp).
//
// ge:summary The link judged by the clock over the last seconds, the sign's words and its plate
// ge:keywords watch_net draw_net_sign net_sign_words net-sign connection-warning
// ge:skill ui net
// ge:test tests/hud_net_sign_test.cpp
#include "hud/net_sign.hpp"

#include <algorithm>
#include <cmath>

#include "core/num_text.hpp"

namespace ge::hud {

namespace {

constexpr int kTroubles = 4;  // loss, delay, jumps, choked: the ones with a limit to be past

struct Link {
  double value[kTroubles] = {};  // as the sign would say it
  double past[kTroubles] = {};   // over its limit: 1 is at it
};

NetTrouble trouble_of(int i) { return static_cast<NetTrouble>(i + 1); }

// The whole slices before the one being filled, added up and held against the limits.
Link judge(const NetWatch& w) {
  NetWatch::Slice all;
  for (int back = 1; back < kNetSlices; back++) {
    if (back > w.slice) break;
    const NetWatch::Slice& s = w.slices[(w.slice - back) % kNetSlices];
    all.came += s.came;
    all.lost += s.lost;
    all.choked += s.choked;
    if (back > kNetDelaySlices) continue;
    all.timed += s.timed;
    all.ms_sum += s.ms_sum;
    all.sq_sum += s.sq_sum;
  }
  Link l;
  const uint32_t packets = all.came + all.lost + all.choked;
  if (packets == 0) return l;
  const NetLimits& lim = w.limits;
  l.value[0] = 100.0 * all.lost / packets;
  l.past[0] = all.lost >= lim.few_lost ? l.value[0] / lim.loss : 0;
  l.value[3] = 100.0 * all.choked / packets;
  l.past[3] = l.value[3] / lim.choked;
  if (all.timed > 0) {
    const double mean = all.ms_sum / all.timed;
    l.value[1] = mean;
    l.past[1] = mean / lim.delay_ms;
    const double seen_s =
        std::min(kNetDelayS, static_cast<double>(w.slice) * kNetSliceS - w.from_s);
    const double interval_ms = 1000 * std::max(seen_s, 0.0) / all.timed;
    l.value[2] = std::sqrt(std::max(all.sq_sum / all.timed - mean * mean, 0.0));
    l.past[2] = l.value[2] / (lim.jump_ms + 0.29 * interval_ms);
  }
  return l;
}

void take_in(NetWatch& w, const NetHistory& h, double now_s) {
  const uint32_t fresh = std::min<uint32_t>(h.count - w.read, kNetPackets);
  w.read = h.count;
  if (fresh == 0) return;
  if (!w.begun) w.from_s = now_s + w.limits.settle_s;
  w.begun = true;
  w.packet_s = now_s;
  if (now_s < w.from_s) return;
  NetWatch::Slice& s = w.slices[w.slice % kNetSlices];
  for (uint32_t i = fresh; i-- > 0;) {
    const PacketMark m = net_mark(h, static_cast<int>(i));
    if (m == PacketMark::lost) {
      s.lost++;
    } else if (m == PacketMark::choked) {
      s.choked++;
    } else if (m != PacketMark::none) {
      s.came++;
      const double ms = static_cast<double>(net_round_trip(h, static_cast<int>(i)));
      if (ms < 0) continue;
      s.timed++;
      s.ms_sum += ms;
      s.sq_sum += ms * ms;
    }
  }
}

// A slice is full: what the sign says from here on.
void decide(NetWatch& w, double now_s) {
  const Link l = judge(w);
  int worst = 0;
  for (int i = 1; i < kTroubles; i++)
    if (l.past[i] > l.past[worst]) worst = i;
  int said = w.trouble == NetTrouble::none || w.trouble == NetTrouble::silent
                 ? -1
                 : static_cast<int>(w.trouble) - 1;
  if (l.past[worst] >= 1 && (said < 0 || l.past[said] < 1 || l.past[worst] > 1.5 * l.past[said]))
    said = worst;
  // The trouble it names must be well over; any other need only be under its limit.
  if (l.past[worst] >= 1 || (said >= 0 && l.past[said] >= w.limits.good)) w.good_since = now_s;
  if (said < 0 || now_s - w.good_since >= w.limits.good_s) {
    w.trouble = NetTrouble::none;
    w.amount = 0;
    w.severe = false;
    return;
  }
  w.trouble = trouble_of(said);
  w.amount = l.value[said];
  w.severe = l.past[said] >= 2;
}

}  // namespace

void watch_net(NetWatch& w, const NetHistory& h, double now_s) {
  const auto slice = static_cast<int64_t>(std::floor(now_s / kNetSliceS));
  if (h.count < w.read || slice < w.slice) {  // a new history, or a clock set back
    const NetLimits kept = w.limits;
    w = NetWatch{};
    w.limits = kept;
  }
  const bool full = slice > w.slice;
  if (full) {
    const int64_t gone = std::min<int64_t>(slice - w.slice, kNetSlices);
    for (int64_t i = 0; i < gone; i++) w.slices[(slice - i) % kNetSlices] = {};
    w.slice = slice;
  }
  take_in(w, h, now_s);
  if (!w.begun || now_s < w.from_s) return;
  const double quiet_s = now_s - w.packet_s;
  if (quiet_s >= w.limits.silent_s) {
    w.trouble = NetTrouble::silent;
    w.amount = std::floor(quiet_s);
    w.severe = true;
    w.good_since = now_s;
  } else if (full || w.trouble == NetTrouble::silent) {
    decide(w, now_s);
  }
}

std::string net_sign_words(const NetWatch& w) {
  const std::string n = core::num::to_fixed(w.amount, 0);
  switch (w.trouble) {
    case NetTrouble::none:
      return "";
    case NetTrouble::loss:
      return "PACKET LOSS " + n + "%";
    case NetTrouble::delay:
      return "HIGH DELAY " + n + " MS";
    case NetTrouble::jumps:
      return "UNEVEN DELAY " + n + " MS";
    case NetTrouble::choked:
      return "LINK FULL " + n + "%";
    case NetTrouble::silent:
      return "NO ANSWER " + n + " S";
  }
  return "";
}

float draw_net_sign(ui::DrawList& dl, const Frame& frame, const Style& style, const NetWatch& w,
                    int mode, float top) {
  if (mode != 2 || w.trouble == NetTrouble::none) return 0;
  const std::string words = net_sign_words(w);
  const float size = frame.px(style.caption_size);
  const float pad = frame.px(5);
  const float gap = frame.px(4);
  // Four bars rising like a receiver's, the weak link's first one or two lit.
  const float bar = std::max(2.0f, std::round(frame.px(3)));
  const float bars_w = 4 * bar + 3 * std::max(1.0f, bar / 3);
  const float line = size * 1.3f;
  const float box_w = text_width(style.caption_face, size, words, 1) + bars_w + 3.6f * pad;
  const float box_h = line + 2 * pad;
  const ui::Rect box = place(frame, Anchor::top_right, box_w, box_h, 0, top > 0 ? top + gap : 0);
  dl.rect(box, style.plate, frame.px(3));
  const ui::Color tone = w.severe ? style.bad : ui::hex(0xf2c94c);
  const int lit = w.trouble == NetTrouble::silent ? 0 : w.severe ? 1 : 2;
  const float base = box.y + pad + size;
  const float foot = base + size * 0.04f;  // the bitmap faces stand a little under their line
  for (int i = 0; i < 4; i++) {
    const float tall = size * (0.3f + 0.2f * static_cast<float>(i));
    const float x = box.x + pad + static_cast<float>(i) * (bar + std::max(1.0f, bar / 3));
    dl.rect({x, foot - tall, bar, tall}, i < lit ? tone : style.track);
  }
  draw_shadowed(dl, style.caption_face, size, box.right() - pad, base, words, tone, style.shadow,
                frame.px(style.shadow_drop) * 0.5f, ui::Align::right, 1);
  return box_h;
}

}  // namespace ge::hud
