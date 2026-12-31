// Columns of snow and bubbles: read off the level's text, kept between their ends, straying only
// where stirred, and turned to the eye.
//
// ge:summary Tests: snow and bubble columns read, falling round and round, seen near only
// ge:keywords rtcw rtcw_snow snow bubble column test
// ge:skill render testing
#include <cmath>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_snow.hpp"

namespace cl = shooters_edge::client;

TEST(rtcw_a_columns_text_says_what_falls_and_how_far) {
  const cl::RtcwColumn snow = cl::rtcw_column("1 10.00 20.00 240.00 10.00 20.00 -8.00 32 1 77");
  CHECK(!snow.bubbles && snow.stirred && snow.half == 128 && snow.count == 32);
  CHECK(snow.at[2] == 240 && snow.to == -8);
  const cl::RtcwColumn bubbles = cl::rtcw_column("4 0 0 0 0 0 100 16 0 5");
  CHECK(bubbles.bubbles && !bubbles.stirred && bubbles.half == 8 && bubbles.count == 16);
  CHECK(cl::rtcw_column("").count == 0);
  CHECK(cl::rtcw_column("9 0 0 0 0 0 100 16 0 5").count == 0);
  CHECK(cl::rtcw_column("1 0 0 0 0 0 100 16 0 5").count == 0);  // it would fall up
}

TEST(rtcw_flakes_go_round_between_their_ends) {
  const std::vector<cl::RtcwColumn> columns = {cl::rtcw_column("2 0 0 200 0 0 0 20 0 1"),
                                               cl::rtcw_column("0 0 0 200 0 0 0 20 1 2"),
                                               cl::rtcw_column("5 0 0 0 0 0 100 20 0 3")};
  cl::RtcwSnow snow;
  ge::core::Rng dice = ge::core::make_rng(4);
  cl::step_rtcw_snow(snow, columns, 1000, dice);
  CHECK(snow.flakes.size() == size_t{60});
  const float x = snow.flakes[0].at[0], z = snow.flakes[0].at[2];
  cl::step_rtcw_snow(snow, columns, 1100, dice);
  const float fell = z - snow.flakes[0].at[2];
  CHECK(std::fabs(fell - 5) < 0.01f || fell < 0);
  bool strayed = false;
  for (int32_t now = 1150; now < 30000; now += 50) cl::step_rtcw_snow(snow, columns, now, dice);
  for (const cl::RtcwSnow::Flake& f : snow.flakes) {
    const float top = f.bubble ? 100.0f : 200.0f, foot = f.bubble ? -4.0f : 0.0f;
    CHECK(f.at[2] >= foot && f.at[2] <= top);
    if (f.column == 1 && std::fabs(f.at[0]) > 256) strayed = true;
  }
  CHECK(snow.flakes[0].at[0] == x);
  CHECK(strayed);
  cl::step_rtcw_snow(snow, {}, 31000, dice);
  CHECK(snow.flakes.empty());
}

TEST(rtcw_a_flake_faces_the_eye_and_is_seen_near_alone) {
  cl::RtcwGlowEye eye;
  eye.axes[0][0] = 1, eye.axes[1][1] = 1, eye.axes[2][2] = 1;
  cl::RtcwSnow::Flake f;
  f.at[0] = 100;
  cl::RtcwPuffLook look;
  CHECK(cl::rtcw_flake_look(f, eye, &look));
  CHECK(look.corners[0][0] == 100 && look.corners[0][1] == 1 && look.corners[0][2] == -1);
  f.at[0] = 1100;
  CHECK(!cl::rtcw_flake_look(f, eye, &look));
  f.at[0] = -10;
  CHECK(!cl::rtcw_flake_look(f, eye, &look));
}
