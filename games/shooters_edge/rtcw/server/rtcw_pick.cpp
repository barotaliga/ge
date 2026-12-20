// What a Return to Castle Wolfenstein client is sent: the game's entities and eye handed to the
// kit's pick (rtcw_pick.hpp).
//
// ge:summary What a Return to Castle Wolfenstein client is sent: entities and eye for the kit's pick
// ge:keywords rtcw rtcw-pick snapshot-entities lean eye sent-unseen
// ge:skill net gen3 classic
// ge:test tests/rtcw_pick_test.cpp
#include "shooters_edge/rtcw/server/rtcw_pick.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

sh::Vec3f rtcw_eye(const gc::RtcwPlayerState& ps) {
  sh::Vec3f eye{ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)};
  if (ps.lean != 0) {
    const sh::Vec3f view{ps.view_angles[0], ps.view_angles[1], ps.view_angles[2] + ps.lean / 2.0f};
    eye = eye + sh::angle_vectors(view).right * ps.lean;
  }
  return eye;
}

g3::PickRules rtcw_pick_rules(bool unseen) {
  g3::PickRules rules;
  rules.flags.to_nobody = kRtcwSvNoClient;
  rules.flags.to_one = kRtcwSvSingleClient;
  rules.flags.to_all_but_one = kRtcwSvNotSingleClient;
  rules.flags.to_everyone = kRtcwSvBroadcast;
  rules.flags.portal = kRtcwSvPortal;
  rules.flags.stand_in = kRtcwSvVisDummy;
  rules.flags.stand_in_many = kRtcwSvVisDummyMultiple;
  rules.portal_range = false;
  rules.unseen = unseen;
  rules.cap = kRtcwSnapshotCap;
  return rules;
}

g3::PickEnt rtcw_pick_ent(const RtcwEnt& e, int32_t server_time) {
  g3::PickEnt p;
  p.linked = e.r.linked;
  p.flags = e.r.sv_flags;
  p.single_client = e.r.single_client;
  p.master = e.s.other_entity;
  p.origin = {e.r.origin.x, e.r.origin.y, e.r.origin.z};
  p.far = {e.s.origin2[0], e.s.origin2[1], e.s.origin2[2]};
  const bool living_player = e.s.type == gc::kRtcwTypePlayer && !(e.s.flags & gc::kRtcwFlagDead);
  p.unseen = e.r.event_time == server_time || living_player;
  return p;
}

void rtcw_pick(const g3::Sight& sight, std::span<const RtcwEnt> ents,
               std::span<const g3::SightReach> reach, const RtcwPickView& view,
               std::span<uint8_t> areas, g3::Picked& out) {
  g3::PickEye eye;
  eye.at = rtcw_eye(*view.ps);
  eye.self = view.self;
  eye.camera = view.self >= 0 && size_t(view.self) < ents.size() &&
               (ents[size_t(view.self)].s.flags & gc::kRtcwFlagViewingCamera) != 0;
  const int32_t count = int32_t(ents.size() < reach.size() ? ents.size() : reach.size());
  const auto read = [&](int32_t n) { return rtcw_pick_ent(ents[size_t(n)], view.server_time); };
  const g3::SightLook look{sight,
                           [&](int32_t n) -> const g3::SightReach& { return reach[size_t(n)]; }};
  g3::sight_pick(rtcw_pick_rules(view.unseen), eye, count, read, look, areas, out);
}

}  // namespace shooters_edge::server
