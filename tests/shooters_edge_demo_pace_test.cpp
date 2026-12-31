// The even pace of what moves in a recording (demo_pace.hpp) and the second reader that brings the
// frames it needs (timedemo.hpp's demo_peek).
//
// ge:summary Test: uneven demo movement evened out along its way, never across a break; read ahead
// ge:keywords test demo_pace pace_shift demo_peek read-ahead uneven player rocket teleport seek
// ge:skill shooter testing
#if SE_BUILT_Q1
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_lerp.hpp"
#include "shooters_edge/client/demos/demo_pace.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sh = ge::shooter;

namespace {

constexpr double kFrame = 0.013;

// The commands of 13 ms each that a frame of a client's recording holds: one of them, two or none.
int commands_by(int frame) {
  const int pattern[] = {1, 1, 2, 0, 1, 1, 1, 2, 0, 1};
  int n = 0;
  for (int k = 1; k <= frame; k++) n += pattern[k % 10];
  return n;
}

// Frame `i` of a client's recording: slot 0 runs +x at 320 units a second on his own commands,
// is teleported at frame 100, and turns a square corner at frame 150 (then +y).
cl::DemoState runner(int i, bool uneven) {
  cl::DemoState s;
  s.format = cl::DemoFormat::client;
  s.frames = i + 1;
  s.map = "x";
  s.time = 1 + i * kFrame;
  const float step = static_cast<float>(320 * kFrame);
  const auto gone = static_cast<float>(uneven ? commands_by(i) : i) * step;
  const auto corner = static_cast<float>(commands_by(150)) * step;
  cl::DemoEntity e;
  e.present = true;
  e.origin = {std::min(gone, corner), std::max(gone - corner, 0.0f), 24};
  if (i >= 100) e.origin.x += 1000;
  s.players = {e};
  return s;
}

// The runner's drawn places at 240 pictures a second over frames `from` to `to`.
struct Drawn {
  std::vector<sh::Vec3f> at;
  double worst = 0;  // the largest change of step
};
Drawn draw(int from, int to, bool uneven, bool even) {
  constexpr int kAhead = 9;
  cl::DemoLerp l;
  l.even = even;
  Drawn out;
  int64_t picture = 0;
  int read = 0;
  double step = -1;
  for (int i = from; i < to; i++) {
    const cl::DemoState s = runner(i, uneven);
    cl::lerp_frame(l, s);
    for (read = std::max(read, i + 1); read <= i + kAhead && read < to; read++)
      CHECK(cl::lerp_ahead(l, runner(read, uneven)));
    CHECK(static_cast<int>(l.coming.size()) == std::min(kAhead, to - 1 - i));
    if (i == from) picture = static_cast<int64_t>(std::ceil(s.time * 240));
    for (; static_cast<double>(picture) / 240 < s.time; picture++) {
      const double at = static_cast<double>(picture) / 240;
      const sh::Vec3f p = cl::lerp_at(l, s, at).players[0].origin;
      if (!out.at.empty()) {
        const double x = double{p.x} - double{out.at.back().x};
        const double y = double{p.y} - double{out.at.back().y};
        const double now = std::sqrt(x * x + y * y);
        if (step >= 0 && now < 50 && step < 50 && at > 1 + (from + 12) * kFrame &&
            at < 1 + (to - 12) * kFrame)
          out.worst = std::max(out.worst, std::fabs(now - step));
        step = now;
      }
      out.at.push_back(p);
    }
  }
  return out;
}

}  // namespace

TEST(an_uneven_players_pace_is_evened_out) {
  const Drawn as_read = draw(0, 100, true, false), even = draw(0, 100, true, true);
  CHECK(as_read.worst > 1.2);  // a picture's whole step missing or doubled
  CHECK_MSG(even.worst < 0.1 * as_read.worst, std::to_string(even.worst).c_str());
  for (size_t k = 1; k < even.at.size(); k++)
    CHECK(even.at[k].x >= even.at[k - 1].x);  // never back
}

TEST(an_even_recording_is_left_as_it_is) {
  const Drawn as_read = draw(0, 100, false, false), even = draw(0, 100, false, true);
  CHECK(as_read.at.size() == even.at.size());
  for (size_t k = 0; k < even.at.size(); k++) CHECK(even.at[k].x == as_read.at[k].x);
}

TEST(a_teleport_is_never_evened_across) {
  for (const sh::Vec3f& p : draw(60, 140, true, true).at) {
    const float before = static_cast<float>(commands_by(99) * 320 * kFrame);
    CHECK_MSG(p.x <= before + 0.01f || p.x >= before + 1000 - 0.01f, std::to_string(p.x).c_str());
  }
}

// How far along his way he stands is evened, not the way: a square corner stays square.
TEST(a_corner_is_not_cut) {
  const auto corner = static_cast<float>(commands_by(150) * 320 * kFrame) + 1000;
  bool turned = false;
  for (const sh::Vec3f& p : draw(110, 190, true, true).at) {
    CHECK_MSG(std::fabs(p.x - corner) < 0.01f || std::fabs(p.y) < 0.01f,
              (std::to_string(p.x) + " " + std::to_string(p.y)).c_str());
    turned = turned || p.y > 20;
  }
  CHECK(turned);
}

// What is not drawn on is as if never there: no frame to come, a spot not there, one that stands.
TEST(a_thing_without_a_stretch_has_no_shift) {
  cl::DemoPace p;
  CHECK(cl::pace_shift(p, 0, 1).reach == 0);
  for (int i = 0; i < 20; i++) {
    cl::pace_push(p, i * kFrame, 2);
    cl::pace_put(p, 0, {5, 6, 7}, {}, i > 0);  // stands; spot 1 is never there
  }
  CHECK(cl::pace_shift(p, 0, 0.1).reach == 0);
  CHECK(cl::pace_shift(p, 1, 0.1).reach == 0);
  CHECK(cl::pace_shift(p, 2, 0.1).reach == 0);
  CHECK(cl::pace_shift(p, 0, 99).reach == 0);
  cl::pace_trim(p, 0.2);
  CHECK(p.frames.size() < 20 && p.frames.front().time < 0.1);
}

namespace {

// Two players for 6 s at 77 frames a second: one runs, one stands.
std::vector<uint8_t> match() {
  cl::MatchScript m;
  m.frame_s = 0.013f;
  m.frames = 460;
  m.players.resize(2);
  m.players[0].name = "runner";
  m.players[1].name = "stander";
  for (int f = 0; f < m.frames; f++) {
    m.players[0].origins.push_back({static_cast<float>(f % 200) * 4, 0, 24});
    m.players[1].origins.push_back({0, 256, 24});
  }
  return cl::write_multiview_match(m);
}

cl::Timedemo opened(std::vector<uint8_t> bytes) {
  cl::Timedemo t;
  std::string error;
  CHECK_MSG(cl::open_demo(std::move(bytes), t.demo, error), error.c_str());
  t.start = t.demo;
  t.active = t.paced = t.smooth = true;
  t.demo.track = 0;
  return t;
}

// The frames held ahead are the ones that come: a copy of the reader reads the same.
void check_ahead(const cl::Timedemo& t) {
  cl::Demo d = t.demo;
  std::string error;
  for (const cl::DemoPose& p : t.lerp.coming) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    CHECK(p.time == d.state.time && p.players[0].origin.x == d.state.players[0].origin.x);
  }
}

}  // namespace

TEST(the_second_reader_brings_the_frames_that_come_through_seeks_and_another_player) {
  cl::Timedemo t = opened(match());
  t.snap_every_s = 1;
  std::string error;
  int full = 0;
  for (int i = 0; i < 200; i++) {
    if (i == 60) CHECK(cl::demo_seek(t, 4, error) != cl::TimedemoStep::error);
    if (i == 100) CHECK(cl::demo_seek(t, 1, error) != cl::TimedemoStep::error);
    if (i == 130) t.demo.track = 1;
    CHECK(cl::playdemo_step(t, 1.0 / 60, 1, error) != cl::TimedemoStep::error);
    check_ahead(t);
    if (!t.lerp.coming.empty() && t.lerp.coming.back().time >= t.time + cl::kPaceLook) full++;
  }
  CHECK_MSG(full > 170, std::to_string(full).c_str());
}

// A broadcast's bytes come a few at a time: what is there is read ahead, no frame is lost.
TEST(the_second_reader_waits_for_a_broadcasts_next_bytes) {
  const std::vector<uint8_t> whole = match();
  cl::Timedemo t = opened({whole.begin(), whole.begin() + 4000});
  t.demo.growing = t.start.growing = true;
  std::string error;
  size_t come = t.demo.bytes.size();
  int64_t last = 0;
  double at = 0;
  for (int i = 0; i < 600; i++) {
    const size_t more = std::min<size_t>(whole.size() - come, 700);
    t.demo.bytes.insert(t.demo.bytes.end(), whole.begin() + static_cast<std::ptrdiff_t>(come),
                        whole.begin() + static_cast<std::ptrdiff_t>(come + more));
    come += more;
    CHECK(cl::playdemo_step(t, 1.0 / 60, 1, error) != cl::TimedemoStep::error);
    CHECK(t.demo.state.frames >= last && t.demo.state.time >= at);
    last = t.demo.state.frames, at = t.demo.state.time;
  }
  CHECK_MSG(at > 5.8, std::to_string(at).c_str());
}

#endif  // SE_BUILT_Q1
