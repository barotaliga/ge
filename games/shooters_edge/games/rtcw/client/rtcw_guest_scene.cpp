// The older games' monsters as the server tells them (rtcw_guest_scene.hpp).
//
// ge:summary A guest monster read off its entity, eased between frames, and its lines laid once
// ge:keywords rtcw classic-remix sv_monsters guest scene frame-between rail bolt streak
// ge:skill classic render
// ge:test tests/rtcw_guest_scene_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_guest_scene.hpp"

#include <algorithm>
#include <iterator>

#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

constexpr int32_t kEventTypes = 40;  // a told event's entity is of this type and its number

}  // namespace

int32_t rtcw_told_guest(const gc::RtcwEntityState& s) {
  const bool body = s.type == gc::kRtcwTypePlayer && s.number > 0;
  return body && gc::rtcw_guest(s.model2).health > 0 ? s.model2 : 0;
}

void rtcw_guest_line(const gc::RtcwEntityState& s, std::vector<RtcwGuestLine>* out) {
  if (s.type != kEventTypes + gc::kRtcwEventGuestLine) return;
  RtcwGuestLine& l = out->emplace_back();
  l.entity = s.number;
  l.owner = s.other_entity;
  l.strand = s.frame;
  std::copy_n(s.origin2, 3, l.from.begin());
  std::copy_n(s.pos.base, 3, l.to.begin());
}

RtcwSceneModel RtcwGuestPaces::place(const RtcwSceneFigure& told, int32_t now_ms) {
  constexpr int32_t kFrameMs = 100;
  constexpr float kFeet = -24;
  const auto [at, fresh] = paces_.try_emplace(told.entity);
  Pace& p = at->second;
  if (fresh || now_ms < p.since_ms) p = {told.guest_frame, told.guest_frame, now_ms, now_ms};
  if (p.frame != told.guest_frame) p = {told.guest_frame, p.frame, now_ms, now_ms};
  p.seen_ms = now_ms;
  RtcwSceneModel m;
  m.entity = told.entity;
  m.frame = p.frame, m.before = p.before;
  const float on = static_cast<float>(now_ms - p.since_ms) / static_cast<float>(kFrameMs);
  m.back = 1 - std::clamp(on, 0.0F, 1.0F);
  std::ranges::copy(told.origin, std::begin(m.origin));
  m.origin[2] += kFeet - gc::rtcw_guest(told.guest).floor;
  const float turned[3] = {0, told.angles[1], 0};
  m.axes = ge::gen3::figure_axes(turned);
  m.casts = true;
  return m;
}

void RtcwGuestPaces::forget(int32_t now_ms) {
  const int32_t since = now_ms - 1000;
  std::erase_if(paces_, [now_ms, since](const auto& p) {
    return now_ms < p.second.seen_ms || p.second.seen_ms < since;
  });
}

void rtcw_lay_guest_lines(RtcwWornLines& lines, const std::vector<RtcwGuestLine>& told,
                          int32_t now_ms) {
  for (const RtcwGuestLine& l : told) {
    if (l.strand == 0) continue;
    const auto same = [&l](const RtcwWornLines::Strand& s) { return s.owner == l.owner; };
    const auto last = std::ranges::find_if(lines.strands, same);
    if (last == lines.strands.end())
      lines.strands.push_back({l.owner, l.strand, l.entity, l.from, l.to, now_ms});
    else if (last->entity != l.entity || last->from != l.from || last->to != l.to)
      *last = {l.owner, l.strand, l.entity, l.from, l.to, now_ms};
  }
}

}  // namespace shooters_edge::client
