// THE POOR CONNECTION'S SIGN (`scr_netgraph 2`, If Poor in the menus): nothing at all on a good
// link, and a small plate in the top-right corner while the link is poor, which says what is
// wrong and how much: packets lost, a high delay, a delay that jumps, a link that is full (the
// server holds packets back to keep within the player's rate), or a server gone silent.
//
// THE JUDGE reads the same `NetHistory` the net graph draws (net_graph.hpp), by the clock rather
// than by the packet: it keeps the last `kNetWatchS` seconds in slices, so ten packets a second
// and seventy are judged alike. Losses come in bursts, so they are counted over all of it; the
// delay is read off the last `kNetDelayS` seconds, so a sudden one is named at once. A trouble
// shows when it passes its limit, and goes once everything has stayed well under the limits for
// `good_s`, so a link on the edge does not blink. The one named is the worst by how far it is past
// its limit, and it keeps its place until another is clearly worse.
//
// A SLOW SERVER IS NOT A POOR LINK: a move waits for the server's next frame, so the round trip
// wanders over one packet's interval on a perfect link. The limit for a jumping delay grows by
// what such a wander measures, 0.29 of the interval between two packets.
//
// THE LIMITS are measured on the simulated network (the `net-link` lab's "connection sign" table,
// engine/lab/labs/net_sign_trial.hpp): quiet on a cable, on broadband and on wireless at home,
// shown nearly all the time on a bad link.
//
// A GAME keeps a `NetWatch` beside its `NetHistory`, calls `watch_net` once a frame while it is
// playing on a server, and clears it (`w = {}`) with its history when it leaves or changes level.
//
// ge:summary The poor connection's sign (scr_netgraph 2): what is wrong with the link, only then
// ge:keywords hud net-sign connection-warning poor-connection if-poor scr_netgraph packet-loss
// ge:keywords high-ping jitter jumping-delay choke full-link lagometer net-watch watch_net
// ge:keywords draw_net_sign
// ge:skill ui net
// ge:test tests/hud_net_sign_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "hud/hud.hpp"
#include "hud/net_graph.hpp"
#include "ui/draw.hpp"

namespace ge::hud {

enum class NetTrouble : uint8_t {
  none,
  loss,    // packets that never came
  delay,   // the round trip is long
  jumps,   // the round trip changes from packet to packet
  choked,  // the server holds packets back: the player's rate is used up
  silent,  // nothing comes at all
};

struct NetLimits {
  double loss = 5;        // % of the packets
  double delay_ms = 200;  // the mean round trip
  double jump_ms = 25;    // how far the round trips stand from their mean (standard deviation)
  double choked = 10;     // % of the packets
  double silent_s = 1.5;  // since the last packet
  double good = 0.7;      // a trouble is over under this share of its limit
  double good_s = 2;      // and the sign goes once all have been over this long
  uint32_t few_lost = 8;  // fewer lost in the whole window are no trouble, whatever their share
  double settle_s = 3;    // packets count from this long after the first: joining is rough
};

inline constexpr int kNetSlices = 21;  // twenty looked back over and the one being filled
inline constexpr double kNetSliceS = 0.5;
inline constexpr double kNetWatchS = (kNetSlices - 1) * kNetSliceS;  // losses, seconds back
inline constexpr int kNetDelaySlices = 6;
inline constexpr double kNetDelayS = kNetDelaySlices * kNetSliceS;  // the delay, seconds back

// What the sign knows. Zero is a fresh one. Allocation-free.
struct NetWatch {
  NetLimits limits;
  struct Slice {
    uint32_t came = 0, lost = 0, choked = 0;
    uint32_t timed = 0;             // packets with a round trip
    double ms_sum = 0, sq_sum = 0;  // those round trips, and their squares
  };
  Slice slices[kNetSlices];
  int64_t slice = 0;                      // the slice being filled, counted from the clock's zero
  double from_s = 0;                      // since when packets count: `settle_s` after the first
  double packet_s = 0;                    // when the last came
  double good_since = 0;                  // since when nothing is wrong, while the sign still shows
  double amount = 0;                      // the trouble's number: %, ms or s
  uint32_t read = 0;                      // the history's packets taken in so far
  bool begun = false;                     // a packet has come
  NetTrouble trouble = NetTrouble::none;  // what the sign says
  bool severe = false;                    // twice past its limit, or silent
};

// Takes in the packets recorded since the last call and judges the link at `now_s` (any steady
// clock that stands still when the game is paused).
void watch_net(NetWatch& w, const NetHistory& h, double now_s);

// "PACKET LOSS 8%", "HIGH DELAY 240 MS", "UNEVEN DELAY 45 MS", "LINK FULL 25%",
// "NO ANSWER 3 S"; empty when nothing is wrong.
std::string net_sign_words(const NetWatch& w);

// Draws the sign in the top-right corner `top` px below the safe area's top when `mode` is 2 and
// something is wrong; returns its box's height in px (0 when nothing is drawn).
float draw_net_sign(ui::DrawList& dl, const Frame& frame, const Style& style, const NetWatch& w,
                    int mode, float top = 0);

}  // namespace ge::hud
