// THE OLDER GAMES' MONSTERS IN THE CAMPAIGN'S PICTURE (classic remix's `cr_monsters`, the server's
// `sv_monsters`; defs/rtcw_worn_casts.hpp has the monsters): what the served entities tell of them,
// and where each one's model stands. No GPU here and no files.
//
//   if (const int32_t guest = rtcw_told_guest(entity)) ...       // a body that is one
//   rtcw_guest_line(entity, &scene.guest_lines);                 // a rail, its lightning or tongue
//   RtcwGuestPaces paces;
//   RtcwSceneModel m = paces.place(figure, now_ms);              // its model, between two frames
//
// - **Its frames** come ten a second and are drawn between: `paces` keeps the frame before.
// - **Where it stands**: its model's own middle over the feet of the box it has here, turned the
//   way it looks and never tipped.
//
// ge:summary Guest monsters told by the server: whose body, the line it fired, its model placed
// ge:keywords rtcw classic-remix cr_monsters sv_monsters guest scene frame-between rail bolt
// ge:skill classic render
// ge:test tests/rtcw_guest_scene_test.cpp
#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_lines.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"

namespace shooters_edge::client {

// The campaign's: the guest a body is, 0 none.
int32_t rtcw_told_guest(const ge::classic::RtcwEntityState& s);
void rtcw_guest_line(const ge::classic::RtcwEntityState& s, std::vector<RtcwGuestLine>* out);

class RtcwGuestPaces {
 public:
  RtcwSceneModel place(const RtcwSceneFigure& told, int32_t now_ms);
  void forget(int32_t now_ms);  // those not seen for a while

 private:
  struct Pace {
    int32_t frame = 0, before = 0;
    int32_t since_ms = 0, seen_ms = 0;
  };
  std::unordered_map<int32_t, Pace> paces_;
};

// The lightning and tongues told this frame, among the lines the worn weapons draw: each is laid
// once, in the place of its owner's last. A rail is thrown as Quake II's own (rtcw_worn_fx.hpp).
void rtcw_lay_guest_lines(RtcwWornLines& lines, const std::vector<RtcwGuestLine>& told,
                          int32_t now_ms);

}  // namespace shooters_edge::client
