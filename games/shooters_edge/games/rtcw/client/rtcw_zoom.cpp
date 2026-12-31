// Return to Castle Wolfenstein's scopes and binoculars (rtcw_zoom.hpp).
//
// ge:summary Return to Castle Wolfenstein's zoom: each lens's range, the view's width and turn
// ge:keywords rtcw rtcw_zoom zoom scope binoculars fov zoom-step zoom-sway mouse-sensitivity
// ge:skill shooter camera classic
// ge:test tests/rtcw_select_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_zoom.hpp"

#include "core/libm/libm.hpp"
#include "shooter/lens.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

#include <algorithm>
#include <iterator>

namespace shooters_edge::client {

namespace gc = ge::classic;
namespace libm = ge::core::libm;
namespace sh = ge::shooter;

namespace {

constexpr int32_t kEntityBinoculars = 0x400000;  // the player state's: held to the eyes
constexpr double kOpenS = 0.15;                  // the binoculars up or down
constexpr float kMountedWidth = 55;              // behind a mounted gun
constexpr double kPi = 3.14159265358979323846;

struct Glass {
  sh::Lens lens;
  int32_t flash_ms;
};
constexpr Glass kGlasses[] = {
    {.lens = {.widest = 0, .narrowest = 0}, .flash_ms = 0},
    {.lens = {.widest = 36, .narrowest = 8}, .flash_ms = 0},  // the binoculars
    {.lens = {.widest = 20, .narrowest = 4}, .flash_ms = 900},
    {.lens = {.widest = 60, .narrowest = 20}, .flash_ms = 800},
    {.lens = {.widest = 55, .narrowest = 55}, .flash_ms = 1},
};

float within(RtcwLens lens, float width) {
  const sh::Lens& l = kGlasses[size_t(lens)].lens;
  return std::clamp(width, float(l.narrowest), float(l.widest));
}

bool multi(const RtcwZoom& zoom) { return zoom.release == gc::RtcwRelease::kMulti; }

// The width a glass opens at: in multiplayer every one at the sniper's, so none sees further.
float opens(const RtcwZoom& zoom, const RtcwZoomSettings& set, RtcwLens lens) {
  if (!multi(zoom) || lens == RtcwLens::kNone) return set.open[size_t(lens)];
  return within(RtcwLens::kSniper, set.open[size_t(RtcwLens::kSniper)]);
}

// The binoculars go up and down with the player state, and a dead man drops everything.
void follow(RtcwZoom& zoom, const RtcwZoomSettings& set, const gc::RtcwPlayerState& ps,
            int32_t now_ms) {
  const bool up = (ps.entity_flags & kEntityBinoculars) != 0;
  if (up != zoom.binoculars) {
    zoom.binoculars = up;
    zoom.since = now_ms;
    zoom.width = opens(zoom, set, up ? RtcwLens::kBinoculars : rtcw_lens(zoom.release, ps.weapon));
  }
  if (ps.stats[gc::kRtcwStatHealth] > 0) return;
  zoom.binoculars = false;
  zoom.since = 0;
  zoom.width = 0;
}

float width_of(RtcwZoom& zoom, float fov, int32_t now_ms) {
  const double since = double(now_ms - zoom.since) / 1000;
  if (zoom.width == 0) return float(sh::lens_ease(zoom.last_width, fov, since, kOpenS));
  const float to = std::clamp(zoom.width, 1.0f, 160.0f);
  zoom.last_width = zoom.binoculars ? float(sh::lens_ease(fov, to, since, kOpenS)) : to;
  return zoom.last_width;
}

// The picture's height in degrees for its width.
float height_of(float width, float aspect) {
  const double edge = libm::tan(double(width) * kPi / 360) * double(aspect);
  return float(2 * libm::atan(edge) * 180 / kPi);
}

// How fast the mouse turns the view: by the picture's height through the binoculars, by its width
// through a scope, the night scope half as fast as the others.
float turn_of(const RtcwZoom& zoom, RtcwLens scope, float height) {
  constexpr double kPlainHeight = 75, kPlainWidth = 90;
  if (zoom.binoculars) return float(sh::lens_slow(height, kPlainHeight));
  if (zoom.width == 0) return 1;
  constexpr double kDay = 0.6, kNight = kDay / 2;
  return float(sh::lens_slow(zoom.width, kPlainWidth) *
               (scope == RtcwLens::kSnooper ? kNight : kDay));
}

}  // namespace

RtcwLens rtcw_lens(gc::RtcwRelease release, int32_t weapon) {
  const bool single = release == gc::RtcwRelease::kSingle;
  const int32_t scoped[] = {
      single ? int32_t{gc::kRtcwWeaponSniperrifle} : int32_t{gc::kRtcwMpWeaponSniperrifle},
      single ? int32_t{gc::kRtcwWeaponSnooperscope} : int32_t{gc::kRtcwMpWeaponSnooperscope},
      single ? int32_t{gc::kRtcwWeaponFg42scope} : int32_t{gc::kRtcwMpWeaponFg42scope}};
  constexpr RtcwLens kEach[] = {RtcwLens::kSniper, RtcwLens::kSnooper, RtcwLens::kFg42};
  for (size_t n = 0; n < std::size(kEach); ++n) {
    if (scoped[n] == weapon) return kEach[n];
  }
  return RtcwLens::kNone;
}

void rtcw_zoom_weapon(RtcwZoom& zoom, const RtcwZoomSettings& set, int32_t from, int32_t to,
                      int32_t now_ms) {
  if (from == to) return;
  const RtcwLens lens = rtcw_lens(zoom.release, to);
  zoom.flash_ms = kGlasses[size_t(lens)].flash_ms;
  zoom.width = 0;
  if (lens == RtcwLens::kNone) return;
  zoom.width = multi(zoom) ? opens(zoom, set, lens) : within(lens, set.open[size_t(lens)]);
  zoom.since = now_ms;
}

void rtcw_zoom_key(RtcwZoom& zoom, const RtcwZoomSettings& set, int32_t weapon, bool closer) {
  RtcwLens lens = rtcw_lens(zoom.release, weapon);
  if (lens == RtcwLens::kNone && zoom.binoculars) lens = RtcwLens::kBinoculars;
  if (lens == RtcwLens::kNone) return;
  const float step = set.step[size_t(lens)];
  zoom.width = within(lens, zoom.width + (closer ? -step : step));
}

RtcwZoomView rtcw_zoom_view(RtcwZoom& zoom, const RtcwZoomSettings& set,
                            const gc::RtcwPlayerState& ps, float fov, float aspect,
                            int32_t now_ms) {
  follow(zoom, set, ps, now_ms);
  const bool mounted = (ps.entity_flags & gc::kRtcwFlagMountedGun) != 0;
  RtcwZoomView view;
  if (ps.move_type != gc::kRtcwMoveIntermission) {
    const float least = multi(zoom) ? 90.0f : 1.0f;  // no narrow view beside others
    view.fov_x = width_of(zoom, std::clamp(fov, least, 160.0f), now_ms);
  }
  if (mounted) view.fov_x = kMountedWidth;
  view.fov_y = height_of(view.fov_x, aspect);
  view.turn = turn_of(zoom, rtcw_lens(zoom.release, ps.weapon), view.fov_y);
  if (zoom.width != 0 && !mounted) {
    const ge::shooter::Vec3f sway = gc::rtcw_sp_sway({}, ps.aim_spread, now_ms);
    view.sway_pitch = sway.x;
    view.sway_yaw = sway.y;
  }
  return view;
}

}  // namespace shooters_edge::client
