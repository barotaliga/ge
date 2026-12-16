// The breathing head (engine/camera/breath.hpp): at rest about 14 breaths a minute that lift and
// tip the eye by a millimetre and a tenth of a degree; a half-minute run takes the effort, the
// rate, the depth and the heart up; stopping brings them back over a minute or two, quickly at
// first; the waveform fills and empties within 0..1; a gasp lifts the head far more than a rest
// breath; the same steps give the same bits; v_breath registers only when a game asks.
//
// ge:summary Tests: the breathing head's effort, rate, recovery, waveform and offset, and v_breath
// ge:keywords test camera breath breathing effort recovery gasp heart-rate v_breath
// ge:skill camera testing
#include <cmath>

#include "camera/breath.hpp"
#include "camera/cvars.hpp"
#include "check.hpp"
#include "console/console.hpp"

namespace cam = ge::camera;
namespace con = ge::console;

namespace {

constexpr double kDt = 1.0 / 60;

// Breaths begun over `seconds` at `speed`, and the largest lift seen.
int run_for(const cam::BreathRow& row, cam::BreathState& st, double speed, double seconds,
            double* most_up = nullptr) {
  int breaths = 0;
  const int frames = static_cast<int>(seconds * 60);
  for (int f = 0; f < frames; ++f) {
    const double was = st.phase;
    cam::step_breath(row, st, speed, true, false, kDt);
    if (st.phase < was) ++breaths;
    if (most_up) *most_up = std::fmax(*most_up, cam::breath_offset(row, st, 1).up);
  }
  return breaths;
}

}  // namespace

TEST(at_rest_the_head_breathes_slowly_and_barely) {
  const cam::BreathRow row;
  cam::BreathState st;
  double up = 0;
  const int breaths = run_for(row, st, 0, 60, &up);
  CHECK_MSG(breaths >= 13 && breaths <= 15, "breaths a minute at rest: " + std::to_string(breaths));
  CHECK_MSG(up > 0.0009 && up < 0.0016, "rest lift: " + std::to_string(up));
  CHECK(st.effort == 0);
  CHECK(std::fabs(st.heart_bpm - row.heart_rest) < 1e-9);
}

TEST(a_run_takes_the_breath_up_and_stopping_brings_it_back) {
  const cam::BreathRow row;
  cam::BreathState st;
  run_for(row, st, 8, 30);
  const double ran = st.effort;
  CHECK_MSG(ran > 0.6 && ran < 0.8, "effort after 30 s of running: " + std::to_string(ran));
  CHECK(st.heart_bpm > 140);
  double gasp = 0;
  const int fast = run_for(row, st, 0, 10, &gasp);
  CHECK_MSG(fast >= 5, "breaths in the first 10 s after: " + std::to_string(fast));
  CHECK_MSG(gasp > 0.008, "a gasp's lift: " + std::to_string(gasp));
  // Quickly at first, then slowly: most of it gone in a minute, some left.
  run_for(row, st, 0, 50);
  CHECK_MSG(st.effort < 0.45 * ran && st.effort > 0.1 * ran,
            "effort a minute after: " + std::to_string(st.effort));
  run_for(row, st, 0, 600);
  CHECK(st.effort < 0.01);
}

TEST(the_breath_fills_and_empties) {
  const cam::BreathRow row;
  for (const double e : {0.0, 0.5, 1.0}) {
    CHECK(std::fabs(cam::breath_volume(row, e, 0)) < 1e-12);
    double most = 0;
    for (int k = 0; k < 1000; ++k) {
      const double v = cam::breath_volume(row, e, k / 1000.0);
      CHECK(v >= 0 && v <= 1);
      most = std::fmax(most, v);
    }
    CHECK(most > 0.999);
    CHECK(cam::breath_volume(row, e, 0.999) < 0.01);
  }
}

TEST(the_offset_lifts_tips_back_and_moves_back) {
  const cam::BreathRow row;
  cam::BreathState st;
  st.volume = 1;
  const cam::BreathOffset o = cam::breath_offset(row, st, 1);
  CHECK(o.up > 0 && o.back > 0 && o.tip > 0);
  cam::Pose p;
  p.yaw = 0;  // looking along +z: back is -z
  cam::place_breath(o, p);
  CHECK(p.eye.y > 0 && p.eye.z < 0 && p.pitch > 0);
  CHECK(cam::breath_offset(row, st, 0).up == 0);
}

TEST(the_same_steps_give_the_same_bits) {
  const cam::BreathRow row;
  cam::BreathState a, b;
  for (int f = 0; f < 3000; ++f) {
    const double speed = (f / 300) % 2 ? 8 : 0;
    cam::step_breath(row, a, speed, true, f % 97 == 0, kDt);
    cam::step_breath(row, b, speed, true, f % 97 == 0, kDt);
  }
  CHECK_BITS(a.effort, b.effort);
  CHECK_BITS(a.slow, b.slow);
  CHECK_BITS(a.phase, b.phase);
  CHECK_BITS(a.volume, b.volume);
  CHECK_BITS(a.depth, b.depth);
  CHECK_BITS(a.heart_bpm, b.heart_bpm);
}

TEST(v_breath_registers_only_when_asked) {
  con::Console none;
  cam::CameraCvars w;
  cam::add_camera_cvars(none.cvars(), w, {});
  CHECK(none.cvars().find("v_breath") == nullptr);
  con::Console console;
  cam::CameraCvars v;
  cam::CameraDefaults d;
  d.breath_rows = true;
  d.breath = 1;
  cam::add_camera_cvars(console.cvars(), v, d);
  CHECK(v.breath == 1);
  console.execute("v_breath 0.5");
  CHECK(v.breath == 0.5);
}
