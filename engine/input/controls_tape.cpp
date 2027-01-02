// The controls tape's recorder and player (controls_tape.hpp).
//
// ge:summary The controls recorder and player: frames written, frames given in the devices' place
// ge:keywords controls-tape recorder player held-keys drift pace
// ge:skill input
// ge:test tests/input_controls_test.cpp
#include "input/controls_tape.hpp"

#include <algorithm>
#include <utility>

namespace ge::input {
namespace {

// A frame this late starts the schedule again from now, so a slow stretch is not then run through
// at once.
constexpr uint64_t kLateNs = 100'000'000;

template <class Bits, class Fn>
void each_bit(Bits bits, int n, Fn fn) {
  for (int i = 0; i < n; i++)
    if ((bits >> i) & 1u) fn(static_cast<uint16_t>(i));
}

void buttons_as(const InputState& s, bool down, uint64_t t, Queue& q) {
  for (size_t k = 0; k < s.keys_held.size(); k++)
    if (s.keys_held[k]) q.push(key_event(t, s.keyboard, static_cast<uint16_t>(k), down));
  each_bit(s.mouse.buttons.held, kMouseButtons, [&](uint16_t b) {
    q.push(button_event(t, s.mouse_id, EventType::mouse_button, b, down));
  });
  for (const Slot& slot : s.slots) {
    if (!slot.active) continue;
    const bool pad = slot.info.kind == DeviceKind::gamepad;
    each_bit(slot.buttons.held, kMaxButtons, [&](uint16_t b) {
      q.push(button_event(t, slot.info.id, pad ? EventType::pad_button : EventType::joy_button, b,
                          down));
    });
    for (size_t a = 0; a < slot.axes.size(); a++)
      if (slot.axes[a] != 0)
        q.push(axis_event(t, slot.info.id, pad ? EventType::pad_axis : EventType::joy_axis,
                          static_cast<uint16_t>(a), down ? slot.axes[a] : 0));
    for (size_t h = 0; h < slot.hats.size(); h++)
      if (slot.hats[h] != 0)
        q.push(axis_event(t, slot.info.id, EventType::joy_hat, static_cast<uint16_t>(h),
                          down ? static_cast<float>(slot.hats[h]) : 0.0f));
  }
  for (const Finger& f : s.fingers)
    if (f.active)
      q.push(touch_event(t, s.touch_id, EventType::touch, f.id,
                         down ? TouchPhase::down : TouchPhase::up, f.x, f.y, f.force));
}

}  // namespace

void press_held(const InputState& s, uint64_t t, Queue& q) {
  for (const Slot& slot : s.slots)
    if (slot.active) q.plug(t, slot.info);
  if (s.mouse_id != 0) q.push(motion_event(t, s.mouse_id, 0, 0, s.mouse.x, s.mouse.y, false));
  buttons_as(s, true, t, q);
}

void release_held(const InputState& s, uint64_t t, Queue& q) { buttons_as(s, false, t, q); }

void ControlsRecorder::begin(const ControlsStart& start, const InputState& held, uint64_t t0_ns) {
  text_ = writer_.begin(start);
  held_ = held;
  t0_ns_ = t0_ns;
  last_ns_ = next_place_ns_ = 0;
  first_ = true;
  typed_ = false;
}

void ControlsRecorder::frame(uint64_t now_ns, const Queue& q, const WindowMoment& window,
                             const ControlsPlace* place) {
  ControlsFrame f;
  f.t_ns = std::max(last_ns_, now_ns > t0_ns_ ? now_ns - t0_ns_ : 0);
  f.window = window;
  if (first_) press_held(held_, 0, f.q);
  first_ = false;
  for (const Event& e : q.events) {
    // An event's age on the backend's clock puts it on the recording's.
    const uint64_t age = q.read_ns > e.t_ns ? q.read_ns - e.t_ns : 0;
    const uint64_t t = f.t_ns > age ? f.t_ns - age : 0;
    if (e.type == EventType::device_added && e.code < q.plugged.size()) {
      f.q.plug(t, q.plugged[e.code]);
      continue;
    }
    typed_ |= e.type == EventType::text;
    f.q.push(e);
    f.q.events.back().t_ns = t;
  }
  if (place != nullptr && f.t_ns >= next_place_ns_) {
    f.place = *place;
    next_place_ns_ = f.t_ns + kPlaceEveryNs;
  }
  last_ns_ = f.t_ns;
  text_ += writer_.frame(f);
}

void ControlsRecorder::end(const ControlsPlace* last) {
  if (last != nullptr && !first_) {
    ControlsFrame f;  // a place is where the picture before left the player
    f.t_ns = last_ns_ + 1'000'000;
    f.place = *last;
    text_ += writer_.frame(f);
  }
  text_ += writer_.end();
}

std::string ControlsRecorder::take() { return std::exchange(text_, {}); }

void ControlsPlayer::begin(const ControlsFile& file, ControlsPace pace, const InputState& live,
                           uint64_t clock_ns, uint64_t wall_ns) {
  *this = {};
  file_ = &file;
  pace_ = pace;
  live_ = live;
  clock0_ns_ = clock_ns;
  wall0_ns_ = wall_ns;
}

uint64_t ControlsPlayer::due_ns() const {
  if (pace_ != ControlsPace::frames || done()) return 0;
  return wall0_ns_ + file_->frames[next_].t_ns;
}

void ControlsPlayer::take_frame(const ControlsFrame& f, uint64_t wall_ns, uint64_t age_ns, Queue& q,
                                WindowMoment& window, const ControlsPlace* place) {
  for (const Event& e : f.q.events) {
    const uint64_t age = age_ns + (f.t_ns > e.t_ns ? f.t_ns - e.t_ns : 0);
    const uint64_t t = wall_ns > age ? wall_ns - age : 0;
    if (e.type == EventType::device_added && e.code < f.q.plugged.size()) {
      DeviceInfo info = f.q.plugged[e.code];
      info.id += kTapeDevice;
      q.plug(t, info);
    } else {
      q.push(e);
      q.events.back().t_ns = t;
      q.events.back().device += kTapeDevice;
    }
  }
  window.focus_lost |= f.window.focus_lost;
  window.focus_gained |= f.window.focus_gained;
  if (!f.place || place == nullptr) return;
  const double d = apart(*f.place, *place), at = static_cast<double>(f.t_ns) * 1e-9;
  drift_.places++;
  drift_.last = d;
  if (d > drift_.worst) {
    drift_.worst = d;
    drift_.worst_at = at;
  }
  if (d > kOffPath && drift_.left_at < 0) drift_.left_at = at;
}

uint64_t ControlsPlayer::frame(uint64_t wall_ns, Queue& q, WindowMoment& window,
                               const ControlsPlace* place, int pictures) {
  q.clear();
  q.read_ns = wall_ns;
  if (first_) release_held(live_, wall_ns, q);
  first_ = false;
  const auto& frames = file_->frames;
  uint64_t clock = clock0_ns_ + at_ns_;
  if (pace_ == ControlsPace::clock) {
    const uint64_t now = wall_ns - wall0_ns_;
    for (; next_ < frames.size() && frames[next_].t_ns <= now; next_++)
      take_frame(frames[next_], wall_ns, now - frames[next_].t_ns, q, window, place);
    at_ns_ = now;
    clock = clock0_ns_ + now;
  } else if (next_ < frames.size() && pictures == 0) {
    const uint64_t length = frames[next_].t_ns - at_ns_;
    clock0_ns_ += length;
    wall0_ns_ += length;
    clock = clock0_ns_ + at_ns_;
  } else if (next_ < frames.size()) {
    for (; pictures > 1 && next_ + 1 < frames.size(); pictures--) {
      const ControlsFrame& more = frames[next_++];
      take_frame(more, wall_ns, 0, q, window, place);
      clock0_ns_ -= more.t_ns - at_ns_;
      wall0_ns_ -= more.t_ns - at_ns_;
      at_ns_ = more.t_ns;
    }
    const ControlsFrame& f = frames[next_++];
    take_frame(f, wall_ns, 0, q, window, place);
    at_ns_ = f.t_ns;
    clock = clock0_ns_ + f.t_ns;
    if (wall_ns > wall0_ns_ + f.t_ns + kLateNs) wall0_ns_ = wall_ns - f.t_ns;
  }
  update(tape_, q);
  return clock;
}

void ControlsPlayer::end(uint64_t wall_ns, Queue& q) {
  release_held(tape_, wall_ns, q);
  for (const Slot& slot : tape_.slots)
    if (slot.active && slot.info.id >= kTapeDevice) q.unplug(wall_ns, slot.info.id);
  next_ = file_->frames.size();
}

}  // namespace ge::input
