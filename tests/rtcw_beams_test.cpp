// Searchlights (shooters_edge/rtcw/client/rtcw_beams.cpp): the sweep along a path and round again,
// the beam's reach and its disc, its sheets' ends, and who is dazzled.
//
// ge:summary Searchlights: sweep along a path, stop when broken, beam ends where it strikes, glare
// ge:keywords rtcw rtcw_beams searchlight spotlight beam sweep dazzle disc test
// ge:skill testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/rtcw/client/rtcw_beams.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

// From one place to another in ten seconds, five degrees wide.
gc::RtcwCameraPath sweep() {
  constexpr const char* kText =
      "cameraPathDef { time 10 camera_Spline { time 0 type 2 name position baseVelocity 100 "
      "target { granularity 0.025 ( 1000 -500 0 ) ( 1000 -250 0 ) ( 1000 0 0 ) ( 1000 250 0 ) "
      "( 1000 500 0 ) } } fov { fov 5 startFOV 0 endFOV 0 time 0 } }";
  gc::RtcwCameraPath path;
  std::string error;
  CHECK_MSG(gc::rtcw_camera_read(kText, path, error), error);
  return path;
}

cl::RtcwSceneBeam ahead() {
  cl::RtcwSceneBeam lamp;
  lamp.aim[0] = 100;
  return lamp;
}

cl::RtcwGlowEye eye_at(float x, float y) {
  cl::RtcwGlowEye eye;
  eye.at[0] = x, eye.at[1] = y;
  return eye;
}

TEST(rtcw_a_searchlight_sweeps_its_path_and_begins_again) {
  const gc::RtcwCameraPath path = sweep();
  const cl::RtcwSceneBeam lamp = ahead();
  const cl::RtcwBeamWay first = cl::rtcw_beam_way(lamp, &path, 500, 500);
  const cl::RtcwBeamWay later = cl::rtcw_beam_way(lamp, &path, 500, 500 + path.ends_ms / 2);
  const cl::RtcwBeamWay round = cl::rtcw_beam_way(lamp, &path, 500, 500 + path.ends_ms);
  CHECK(first.points);
  CHECK(later.way[1] > first.way[1] + 0.2f);
  CHECK_BITS(static_cast<double>(round.way[1]), static_cast<double>(first.way[1]));
  CHECK(std::abs(first.spread - 5) < 0.01f);
}

TEST(rtcw_a_broken_searchlight_stays_as_it_pointed) {
  const gc::RtcwCameraPath path = sweep();
  cl::RtcwSceneBeam lamp = ahead();
  const cl::RtcwBeamWay then = cl::rtcw_beam_way(lamp, &path, 0, 3000);
  lamp.broken_ms = 3000;
  const cl::RtcwBeamWay now = cl::rtcw_beam_way(lamp, &path, 0, 9000);
  CHECK_BITS(static_cast<double>(now.way[1]), static_cast<double>(then.way[1]));
}

TEST(rtcw_a_searchlight_without_a_path_points_at_its_aim) {
  const cl::RtcwBeamWay aim = cl::rtcw_beam_way(ahead(), nullptr, 0, 700);
  CHECK(aim.points);
  CHECK(aim.way[0] > 0.999f);
  CHECK(!cl::rtcw_beam_way({}, nullptr, 0, 700).points);
}

TEST(rtcw_a_beam_ends_where_it_strikes_and_leaves_a_disc) {
  const cl::RtcwBeamWay aim{.points = true, .way = {1, 0, 0}, .spread = 5};
  const cl::RtcwBeam near = cl::rtcw_beam_of(ahead(), aim, 500);
  const cl::RtcwBeam far = cl::rtcw_beam_of(ahead(), aim, 1000);
  const cl::RtcwBeam open = cl::rtcw_beam_of(ahead(), aim, -1);
  CHECK(std::abs(near.hit[0] - 500) < 0.01f);
  CHECK(near.at[0] < near.hit[0]);
  CHECK(far.disc > near.disc && near.disc > 0);
  CHECK(open.disc <= 0 && open.length > far.length);
}

TEST(rtcw_a_beam_is_bright_at_the_lamp_and_gone_at_its_end) {
  const cl::RtcwBeamWay aim{.points = true, .way = {1, 0, 0}, .spread = 5};
  const cl::RtcwBeam beam = cl::rtcw_beam_of(ahead(), aim, 500);
  std::vector<cl::RtcwBeamSheet> sheets;
  cl::rtcw_beam_sheets(beam, eye_at(200, 300), &sheets);
  CHECK(sheets.size() == cl::kRtcwBeamSheets);
  for (const cl::RtcwBeamSheet& s : sheets)
    for (size_t v = 0; v < 4; ++v) CHECK((s.strength[v] > 0) == (s.corners[v][0] < 100));
}

TEST(rtcw_only_one_who_looks_into_the_light_is_dazzled) {
  const cl::RtcwBeamWay aim{.points = true, .way = {1, 0, 0}, .spread = 5};
  const cl::RtcwBeam beam = cl::rtcw_beam_of(ahead(), aim, 1500);
  const float straight = cl::rtcw_beam_dazzle(beam, eye_at(1000, 0));
  CHECK(std::abs(straight - 1) < 0.01f);
  CHECK(cl::rtcw_beam_dazzle(beam, eye_at(1000, 300)) < straight);
  CHECK(cl::rtcw_beam_dazzle(beam, eye_at(300, 0)) > straight);
  CHECK(cl::rtcw_beam_dazzle(beam, eye_at(1000, 900)) <= 0);
  CHECK(cl::rtcw_beam_dazzle(beam, eye_at(-1000, 0)) <= 0);
}

}  // namespace
