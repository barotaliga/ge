// A recording of the player's controls (engine/input/controls_file.hpp, controls_tape.hpp): the
// text a person reads and changes, and the player taken down the same path by it.
//
// ge:summary Tests: a controls recording written, read, cut, edited by hand, tidied and played back
// ge:keywords test controls-recording controls-tape ge-controls edit trim tidy cut-short drift
// ge:skill input testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "console/binds.hpp"
#include "input/controls_tape.hpp"
#include "input/sim.hpp"

namespace in = ge::input;

namespace {

constexpr uint16_t kW = 26, kSpace = 44, kGrave = 53, kEnterKey = 40;

// A player on a floor: W runs, the mouse turns, the step is as long as the frame, so another
// split of the same time is another path.
struct Mover {
  in::InputState state;
  double yaw = 0, speed = 0, x = 0, y = 0;
  int shots = 0;
  void step(double dt, const in::Queue& q) {
    in::update(state, q);
    yaw -= static_cast<double>(state.mouse.dx) * 0.022 * 3;
    speed += ((state.keys_held[kW] ? 320.0 : 0.0) - speed) * std::min(1.0, dt * 8);
    x += std::cos(yaw / 57.29577951308232) * speed * dt;
    y += std::sin(yaw / 57.29577951308232) * speed * dt;
    shots += (state.mouse.buttons.pressed & 1) != 0;
  }
  in::ControlsPlace place() const { return {{x, y, 24}, {0, yaw, 0}, {speed, 0, 0}}; }
};

// Three seconds at uneven frame times, one of them half a second: run, turn, shoot.
std::string record(Mover& m) {
  in::ControlsStart start;
  start.set_fact("map", "dm3");
  start.settings.emplace_back("sensitivity", "3");
  start.binds = {{"game", "w", "+forward"},
                 {"game", "g", "say hello"},
                 {"game", "space", "hop"},
                 {"game", "`", "toggleconsole"},
                 {"game", "mouse1", "+attack"}};
  start.aliases = {{"hop", "+jump; later"}, {"later", "wait; -jump"}, {"other", "quit"}};
  start.place = m.place();
  in::ControlsRecorder rec;
  uint64_t now = 5'000'000'000;
  rec.begin(start, m.state, now);
  for (int i = 0; i < 300; i++) {
    const uint64_t dt =
        i == 150 ? 500'000'000 : 6'000'000 + static_cast<uint64_t>(i * 37 % 11) * 300'000;
    now += dt / 1000 * 1000;
    in::Queue q;
    q.read_ns = now + 77;  // the devices' clock is not the game's
    if (i == 10) q.push(in::key_event(q.read_ns - 2'000'000, 9, kW, true));
    if (i > 40 && i < 200)
      for (int k = 0; k < 3; k++)
        q.push(in::motion_event(q.read_ns, 4, static_cast<float>(1 + i % 5), -1, 0, 0, true));
    if (i == 150) q.push(in::button_event(q.read_ns, 4, in::EventType::mouse_button, 0, true));
    if (i == 160) q.push(in::button_event(q.read_ns, 4, in::EventType::mouse_button, 0, false));
    if (i == 170) q.push(in::key_event(q.read_ns, 9, kSpace, true));
    if (i == 171) q.push(in::key_event(q.read_ns, 9, kSpace, false));
    if (i == 280) q.push(in::key_event(q.read_ns, 9, kW, false));
    const in::ControlsPlace at = m.place();
    rec.frame(now, q, {}, &at);
    m.step(static_cast<double>(dt) * 1e-9, q);
  }
  rec.end();
  return rec.take();
}

Mover play(const in::ControlsFile& file, in::ControlsPlayer& p, in::ControlsPace pace,
           uint64_t frame_ns) {
  Mover m;
  in::Queue q;
  in::WindowMoment window;
  uint64_t wall = 1'000'000'000, clock = 70'000'000'000;
  p.begin(file, pace, m.state, clock, wall);
  while (!p.done()) {
    wall = std::max(wall + frame_ns, p.due_ns());
    const in::ControlsPlace at = m.place();
    const uint64_t next = p.frame(wall, q, window, &at);
    m.step(static_cast<double>(next - clock) * 1e-9, q);
    clock = next;
  }
  return m;
}

in::ControlsFile read(const std::string& text) {
  in::ControlsFile f;
  std::string error;
  if (!in::read_controls(text, f, error))
    std::fprintf(stderr, "read_controls: %s\n%s", error.c_str(), text.c_str());
  CHECK(error.empty());
  return f;
}

}  // namespace

TEST(a_recording_played_back_takes_the_same_path) {
  Mover m;
  const std::string text = record(m);
  const in::ControlsFile f = read(text);
  CHECK(f.complete && f.frames.size() == 300);
  CHECK(f.start.fact("map") == "dm3" && f.start.place);
  CHECK(in::write_controls(f) == text);  // nothing lost by the text

  in::ControlsPlayer p;
  const Mover back = play(f, p, in::ControlsPace::frames, 3'000'000);
  CHECK(std::fabs(back.x - m.x) < 1e-6 && std::fabs(back.y - m.y) < 1e-6);
  CHECK(back.shots == 1 && !back.state.keys_held[kW]);
  CHECK(p.drift().places > 8 && p.drift().worst < 0.01 && p.drift().left_at < 0);
  in::ControlsPlayer slow, fast, clock;
  CHECK(play(f, slow, in::ControlsPace::frames, 30'000'000).x == back.x);  // a slower machine
  CHECK(play(f, fast, in::ControlsPace::fast, 1).x == back.x);
  const Mover other = play(f, clock, in::ControlsPace::clock, 16'000'000);
  CHECK(other.shots == 1);
  CHECK(std::hypot(other.x - m.x, other.y - m.y) < 40);  // near, and it says how near
  CHECK(clock.drift().worst > 0.01);
}

TEST(what_is_held_as_it_begins_and_ends_is_pressed_and_let_go) {
  Mover m;
  in::Queue q;
  q.push(in::key_event(0, 9, kW, true));
  m.step(0, q);
  in::ControlsRecorder rec;
  rec.begin({}, m.state, 0);
  rec.frame(8'000'000, {}, {}, nullptr);
  rec.end();
  const in::ControlsFile f = read(rec.take());
  Mover live;  // the player holds SPACE as it starts
  q.clear();
  q.push(in::key_event(0, 9, kSpace, true));
  live.step(0, q);
  in::ControlsPlayer p;
  in::WindowMoment window;
  p.begin(f, in::ControlsPace::fast, live.state, 0, 0);
  p.frame(1, q, window, nullptr);
  live.step(0.008, q);
  CHECK(live.state.keys_held[kW] && !live.state.keys_held[kSpace]);
  q.clear();
  p.end(2, q);
  live.step(0.008, q);
  CHECK(!live.state.keys_held[kW]);
}

TEST(a_recording_is_written_and_changed_by_hand) {
  const in::ControlsFile f = read(
      "  # my own\r\n```\nge-controls 1\nmap: dm3\nbind w +forward\n"
      "press w\nwait 500\npress mouse_left; mouse 12 -3\n20 release mouse_left ; type h;\n"
      "release w\nend\n```\n");
  Mover m;
  in::ControlsPlayer p;
  CHECK(f.complete && f.frames.size() == 54);
  CHECK(f.frames.back().t_ns == 550'000'000);
  m = play(f, p, in::ControlsPace::fast, 1);
  CHECK(m.shots == 1 && m.x > 100);

  // A line taken out takes its time with it.
  Mover whole;
  std::string text = record(whole);
  const size_t at = text.find("\nmouse ") + 1, before = read(text).frames.size();
  text.erase(at, text.find('\n', at) + 1 - at);
  const in::ControlsFile cut = read(text);
  CHECK(cut.frames.size() < before);
  CHECK(cut.frames.back().t_ns < read(record(whole)).frames.back().t_ns);

  in::ControlsFile bad;
  std::string error;
  CHECK(!in::read_controls("ge-controls 1\npress nothing\n", bad, error));
  CHECK(error == "line 2 does not read: press nothing");
  CHECK(!in::read_controls("hello\n", bad, error) && !in::read_controls("", bad, error));
}

TEST(a_recording_cut_short_reads_to_where_it_was_cut) {
  Mover m;
  const std::string text = record(m);
  const size_t shot = text.find("press mouse_left");
  const in::ControlsFile f = read(text.substr(0, shot + 7));
  CHECK(!f.complete && f.frames.size() >= 150);
}

TEST(every_kind_of_event_comes_back) {
  in::SimInput sim;
  const auto pad = in::sim_plug(sim, in::sim_pad(in::Family::xbox));
  in::InputState plugged;
  in::Queue q;
  in::sim_frame(sim, plugged, &q);
  const auto id = pad;
  q.read_ns = 1'000'000;
  q.push(in::axis_event(900'000, id, in::EventType::pad_axis, 0, 0.25f));
  q.push(in::button_event(900'000, id, in::EventType::pad_button, 0, true));
  for (const int c : {int{'h'}, int{'"'}, int{' '}, int{';'}, 0xE5, 0x20AC, 0x1F600})
    q.push({900'000, 9, in::EventType::text, 0, 0, {static_cast<float>(c)}});
  q.push(in::key_event(900'000, 9, kW, true, true));
  q.push(in::motion_event(900'000, 4, 0, 0, 640, 360, false));
  in::ControlsRecorder rec;
  rec.begin({}, {}, 0);
  rec.frame(1'000'000, q, {true, true, 1280, 720}, nullptr);
  rec.end();
  const std::string text = rec.take();
  const in::ControlsFile f = read(text);
  CHECK(in::write_controls(f) == text);
  in::InputState s;
  in::update(s, f.frames[0].q);
  CHECK(s.text_n == 7 && s.text[1] == '"' && s.text[5] == 0x20AC && s.text[6] == 0x1F600);
  CHECK(s.mouse.x == 640 && s.mouse.y == 360);
  CHECK(in::count_kind(s, in::DeviceKind::gamepad) == 1);
  bool axis = false;
  for (const in::Slot& slot : s.slots) axis |= slot.active && slot.axes[0] == 0.25f;
  CHECK(axis);
  CHECK(f.frames[0].window.width == 1280 && f.frames[0].window.focus_lost);
}

TEST(the_noise_goes_and_nothing_plays_differently) {
  Mover m;
  in::ControlsFile f = read(record(m));
  const auto type = [&](uint16_t key, char c) {
    in::ControlsFrame fr;
    fr.t_ns = f.frames.back().t_ns + 10'000'000;
    fr.q.push(in::key_event(fr.t_ns, 1, key, true));
    if (c != 0) fr.q.push({fr.t_ns, 1, in::EventType::text, 0, 0, {static_cast<float>(c)}});
    f.frames.push_back(fr);
  };
  type(kGrave, 0);
  for (const char c : std::string("controls_stop")) type(4, c);
  type(kEnterKey, 0);
  in::tidy_controls(f, ge::console::usage_key);
  CHECK(f.frames.size() == 300);       // the console and what was typed in it are gone
  CHECK(f.start.aliases.size() == 2);  // `hop` and what it calls
  CHECK(f.start.binds.size() == 3);    // w, space, and the mouse's
  in::ControlsPlayer p;
  CHECK(std::fabs(play(f, p, in::ControlsPace::fast, 1).x - m.x) < 1e-6);
}

TEST(a_password_is_never_kept) {
  CHECK(in::secret_setting("rcon_password") && in::secret_setting("sv_adminPass"));
  CHECK(!in::secret_setting("sensitivity"));
}
