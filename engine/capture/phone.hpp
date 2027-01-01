// AN UPRIGHT VIDEO (9:16), as Instagram, TikTok and YouTube Shorts show one: its size, what their
// buttons and captions lie over, and how a wide view is turned. Everything a game saves upright, a
// film or a demo, asks here, so they agree.
//
// The camera is TURNED ON ITS SIDE, as a phone is: what was 1080 high is 1080 wide. People keep
// their size in pixels, the sides of the wide picture go, and there is more above and below.
//
// ge:summary Upright (9:16) video: size, the lens turned, the clear area, each site's longest film
// ge:keywords upright vertical portrait phone 9x16 shorts reels tiktok safe-area safe-zone turned
// ge:skill replay movie
// ge:test tests/capture_phone_test.cpp
#pragma once

#include <algorithm>
#include <string>

#include "core/libm/libm.hpp"

namespace ge::capture {

inline constexpr int kPhoneWidth = 1080, kPhoneHeight = 1920;
inline constexpr double kPhoneShape = double(kPhoneWidth) / kPhoneHeight;  // width over height
inline constexpr double kTurned = double(kPhoneHeight) / kPhoneWidth;

constexpr bool upright(int width, int height) { return height > width; }

// The vertical field of view of the camera turned on its side, from the wide picture's.
inline double turned_fov_y(double fov_y) {
  return 2 * core::libm::atan(core::libm::tan(fov_y / 2) * kTurned);
}

// Shares of the picture that words and a status bar keep out of: the widest of what Meta and
// Google publish for their own vertical videos (top 14%, foot 35%, 192 of 1080 at the right). The
// buttons at the right are in the lower half only; above it `side` is enough.
struct Covered {
  double top = 0.14, foot = 0.35, side = 0.06, buttons = 0.18;
};
inline constexpr Covered kCovered;

// A height in the wide picture (0 its top, 1 its foot) in the part nothing covers.
constexpr double clear_y(double y) { return kCovered.top + y * (1 - kCovered.top - kCovered.foot); }

// What a film so long may not be put up as, in a player's words; "" when every site takes it.
inline std::string phone_limits(double seconds) {
  if (seconds > 900)
    return "No site takes it: Instagram's longest is 15 minutes, a YouTube Short's 3.";
  if (seconds > 180)
    return "It is longer than 3 minutes: YouTube does not take it as a Short, nor TikTok from "
           "every "
           "account. Instagram takes 15 minutes.";
  return "";
}

}  // namespace ge::capture
