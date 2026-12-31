// The controls recording's writer, reader and summary (controls_file.hpp).
//
// ge:summary A controls recording written, read back (cut short or whole) and summed up
// ge:keywords controls-recording ge-controls controls-writer tidy writer reader summary
// ge:keywords read_controls
// ge:skill input
// ge:test tests/input_controls_test.cpp
#include "input/controls_file.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <utility>

#include "input/names.hpp"
#include "input/text.hpp"

namespace ge::input {
namespace {

constexpr DeviceId kKeyboard = 1, kMouse = 2;  // in a file; other devices from 3
constexpr int kRun = 12;                       // pictures in a line
constexpr uint64_t kEvenUs = 10'000;           // a picture written by hand

constexpr std::string_view kHead =
    "# Recorded controls. Delete lines to cut them out: the rest still follows on.\n"
    "#   idle: pictures in which nothing happened, how long each took in ms\n"
    "#   mouse: pictures in which only the mouse moved, length:right,down\n"
    "#   6.9 press w: a picture's length, then what happened in it; wait 500: half a second\n";

std::string escaped(std::string_view s) {
  std::string out;
  for (const char c : s) {
    if (c == '\\')
      out += "\\\\";
    else if (c == '\n')
      out += "\\n";
    else if (c != '\r')
      out += c;
  }
  return out;
}

std::string unescaped(std::string_view s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] != '\\' || i + 1 == s.size()) {
      out += s[i];
    } else {
      i++;
      out += s[i] == 'n' ? '\n' : s[i];
    }
  }
  return out;
}

// The next word of `rest`, taken off it with the one space after it.
std::string_view take_word(std::string_view& rest) {
  const size_t sp = rest.find(' ');
  const std::string_view w = rest.substr(0, sp);
  rest = sp == std::string_view::npos ? std::string_view{} : rest.substr(sp + 1);
  return w;
}

// At most `places` decimals.
std::string rounded(double v, int places) {
  const double k = std::pow(10.0, places), n = std::round(v * k) / k;
  return text::num(n == 0 ? 0.0 : n);
}
std::string ms(uint64_t us) { return text::num(static_cast<double>(us) / 1000.0); }

std::string place_words(const ControlsPlace& p, int places) {
  std::string out;
  for (const double x : p.at) out += " " + rounded(x, places);
  out += " look " + rounded(p.angles[0], places) + " " + rounded(p.angles[1], places);
  if (p.angles[2] != 0) out += " " + rounded(p.angles[2], places);
  out += " move";
  for (const double x : p.velocity) out += " " + rounded(x, places);
  return out;
}

bool read_place(const std::vector<std::string>& w, ControlsPlace& p) {
  std::array<double, 3>* to = &p.at;
  size_t n = 0;
  for (size_t i = 1; i < w.size(); i++) {
    if (w[i] == "look" || w[i] == "move") {
      to = w[i] == "look" ? &p.angles : &p.velocity;
      n = 0;
      continue;
    }
    const auto v = text::number(w[i]);
    if (!v || !std::isfinite(*v) || n >= 3) return false;
    (*to)[n++] = *v;
  }
  return w.size() >= 4;
}

// A typed character: itself, or U+ and its number when a line could not hold it as it is.
std::string char_words(uint32_t c) {
  if (c <= 32 || c == '"' || c == '#' || c == ';' || c == 127 || c > 0x10FFFF) {
    std::array<char, 16> buf{};
    std::snprintf(buf.data(), buf.size(), "U+%04X", c);
    return buf.data();
  }
  std::string out;
  const auto tail = [&](int shift) { out += static_cast<char>(0x80 | ((c >> shift) & 63)); };
  if (c < 0x80) {
    out += static_cast<char>(c);
  } else if (c < 0x800) {
    out += static_cast<char>(0xC0 | (c >> 6));
    tail(0);
  } else if (c < 0x10000) {
    out += static_cast<char>(0xE0 | (c >> 12));
    tail(6), tail(0);
  } else {
    out += static_cast<char>(0xF0 | (c >> 18));
    tail(12), tail(6), tail(0);
  }
  return out;
}

std::optional<uint32_t> char_from(const std::string& w) {
  if (w.size() > 2 && w.starts_with("U+"))
    return static_cast<uint32_t>(std::strtoul(w.c_str() + 2, nullptr, 16));
  if (w.empty()) return std::nullopt;
  const auto b = [&](size_t i) { return static_cast<uint32_t>(static_cast<uint8_t>(w[i])); };
  const size_t n = b(0) < 0x80 ? 1 : b(0) < 0xE0 ? 2 : b(0) < 0xF0 ? 3 : 4;
  if (w.size() != n) return std::nullopt;
  uint32_t c = n == 1 ? b(0) : b(0) & (0xFFu >> (n + 1));
  for (size_t i = 1; i < n; i++) c = (c << 6) | (b(i) & 63);
  return c;
}

// The event log's own lines for one device or one event of the rarer kinds, without its time.
std::string log_line(const Event& e, const std::vector<DeviceInfo>& plugged, bool device) {
  EventLog log;
  log.frames.push_back({0, {}});
  Queue& q = log.frames[0].q;
  if (device)
    q.plug(0, plugged[e.code]);
  else
    q.push(e), q.events[0].t_ns = 0;
  const std::string all = write_events(log);
  for (const auto& [n, line] : text::lines(all)) {
    if (device && line.starts_with("device ")) return std::string(line);
    if (!device && line.starts_with("0 ")) return std::string(line.substr(2));
  }
  return {};
}

// The pictures' lines, read one at a time into `file`.
struct FrameReader {
  ControlsFile& file;
  uint64_t us = 0;
  float x = 0, y = 0;
  std::string devices = {};  // every `device` line so far, for the event log's reader
  std::vector<DeviceInfo> plug = {};
  std::optional<ControlsPlace> place = {};

  ControlsFrame& add(double length_ms) {
    us += static_cast<uint64_t>(std::llround(length_ms * 1000));
    ControlsFrame& f = file.frames.emplace_back();
    f.t_ns = us * 1000;
    if (file.frames.size() == 1) {
      DeviceInfo d;
      d.id = kKeyboard;
      d.kind = DeviceKind::keyboard;
      d.key = "keyboard";
      f.q.plug(0, d);
      d.id = kMouse;
      d.kind = DeviceKind::mouse;
      d.key = "mouse";
      f.q.plug(0, d);
    }
    for (const DeviceInfo& d : plug) f.q.plug(f.t_ns, d);
    plug.clear();
    f.place = std::exchange(place, std::nullopt);
    return f;
  }

  static bool length(std::string_view w, double& out) {
    const auto v = text::number(w);
    if (!v || !(*v >= 0 && *v < 1e8)) return false;
    out = *v;
    return true;
  }

  bool device(std::string_view line) {
    devices += std::string(line) + "\n";
    EventLog log;
    std::string error;
    const auto w = text::split_words(line);
    if (w.size() < 2) return false;
    if (!read_events("ge-events 1\n" + std::string(line) + "\nframe 0\n0 " + w[1] + " " +
                         std::string(event_type_name(EventType::device_added)) + "\n",
                     log, error) ||
        log.frames.empty() || log.frames[0].q.plugged.empty())
      return false;
    plug.push_back(log.frames[0].q.plugged[0]);
    return true;
  }

  // One thing of a picture: `w` its words.
  bool item(ControlsFrame& f, std::vector<std::string> w) {
    uint64_t age = 0;
    if (w.size() > 1 && w.back().size() > 1 && w.back()[0] == '@') {
      double v = 0;
      if (!length(std::string_view(w.back()).substr(1), v)) return false;
      age = static_cast<uint64_t>(std::llround(v * 1e6));
      w.pop_back();
    }
    const uint64_t t = f.t_ns > age ? f.t_ns - age : 0;
    const std::string kind = w.empty() ? "" : w[0];
    const auto n = [&](size_t i, float& out) {
      const auto v = i < w.size() ? text::number(w[i]) : std::nullopt;
      if (v) out = static_cast<float>(*v);
      return v && std::isfinite(*v);
    };
    if (kind == "press" || kind == "release" || kind == "repeat") {
      if (w.size() != 2) return false;
      const bool down = kind != "release";
      if (w[1].starts_with("mouse_")) {
        const auto b = mouse_button_from_name(std::string_view(w[1]).substr(6));
        if (!b) return false;
        f.q.push(button_event(t, kMouse, EventType::mouse_button, static_cast<uint16_t>(*b), down));
        return true;
      }
      const auto key = key_from_name(w[1]);
      if (!key) return false;
      f.q.push(key_event(t, kKeyboard, *key, down, kind == "repeat"));
      return true;
    }
    if (kind == "mouse") {
      float dx = 0, dy = 0;
      if (!n(1, dx) || !n(2, dy)) return false;
      const bool at = w.size() == 6 && w[3] == "at";
      if (w.size() != 3 && !(at && n(4, x) && n(5, y))) return false;
      f.q.push(motion_event(t, kMouse, dx, dy, x, y, !at));
      return true;
    }
    if (kind == "wheel") {
      Event e{t, kMouse, EventType::mouse_wheel, 0, 0, {}};
      if (w.size() != 3 || !n(1, e.v[0]) || !n(2, e.v[1])) return false;
      f.q.push(e);
      return true;
    }
    if (kind == "type") {
      const auto c = w.size() == 2 ? char_from(w[1]) : std::nullopt;
      if (!c) return false;
      f.q.push({t, kKeyboard, EventType::text, 0, 0, {static_cast<float>(*c)}});
      return true;
    }
    if (kind == "focus" && w.size() == 2 && (w[1] == "lost" || w[1] == "back")) {
      (w[1] == "lost" ? f.window.focus_lost : f.window.focus_gained) = true;
      return true;
    }
    if (kind == "size") {
      float a = 0, b = 0;
      if (w.size() != 3 || !n(1, a) || !n(2, b) || !(a > 0 && a < 1e6f && b > 0 && b < 1e6f))
        return false;
      f.window.width = static_cast<int>(a);
      f.window.height = static_cast<int>(b);
      return true;
    }
    if (kind == "event") {
      std::string line = "ge-events 1\n" + devices + "frame 0\n0";
      for (size_t i = 1; i < w.size(); i++) line += " " + w[i];
      EventLog log;
      std::string error;
      if (!read_events(line + "\n", log, error) || log.frames[0].q.events.size() != 1) return false;
      f.q.push(log.frames[0].q.events[0]);
      f.q.events.back().t_ns = t;
      return true;
    }
    return false;
  }

  bool line(std::string_view text_line) {
    const auto w = text::split_words(text_line);
    if (w.empty()) return true;
    if (w[0] == "device") return device(text_line);
    if (w[0] == "player") {
      ControlsPlace p;
      if (!read_place(w, p)) return false;
      place = p;
      return true;
    }
    if (w[0] == "idle") {
      double d = 0;
      for (size_t i = 1; i < w.size(); i++) {
        if (!length(w[i], d)) return false;
        add(d);
      }
      return true;
    }
    if (w[0] == "wait") {
      double d = 0;
      if (w.size() != 2 || !length(w[1], d)) return false;
      auto left = static_cast<uint64_t>(std::llround(d * 1000));
      for (; left > kEvenUs * 3 / 2; left -= kEvenUs) add(static_cast<double>(kEvenUs) / 1000);
      if (left > 0) add(static_cast<double>(left) / 1000);
      return true;
    }
    if (w[0] == "mouse" && w.size() > 1 && w[1].find(':') != std::string::npos) {
      for (size_t i = 1; i < w.size(); i++) {
        const size_t colon = w[i].find(':'), comma = w[i].find(',');
        double d = 0;
        if (colon == std::string::npos || comma == std::string::npos || comma < colon ||
            !length(std::string_view(w[i]).substr(0, colon), d))
          return false;
        if (!item(add(d),
                  {"mouse", w[i].substr(colon + 1, comma - colon - 1), w[i].substr(comma + 1)}))
          return false;
      }
      return true;
    }
    double d = static_cast<double>(kEvenUs) / 1000;
    size_t i = length(w[0], d) ? 1 : 0;
    ControlsFrame& f = add(d);
    std::vector<std::string> one;
    for (; i <= w.size(); i++) {
      // `press w;` and `press w ;` both end the thing.
      const bool last = i == w.size();
      std::string word = last ? ";" : w[i];
      const bool ends = word.ends_with(';');
      if (ends) word.pop_back();
      if (!word.empty()) one.push_back(word);
      if (ends && !one.empty() && !item(f, std::exchange(one, {}))) return false;
    }
    // The mouse has no time of its own: no later than what came after it.
    for (size_t k = f.q.events.size(); k-- > 1;)
      f.q.events[k - 1].t_ns = std::min(f.q.events[k - 1].t_ns, f.q.events[k].t_ns);
    return true;
  }
};

}  // namespace

double apart(const ControlsPlace& a, const ControlsPlace& b) {
  double sum = 0;
  for (size_t i = 0; i < 3; i++) sum += (a.at[i] - b.at[i]) * (a.at[i] - b.at[i]);
  return std::sqrt(sum);
}

std::string_view ControlsStart::fact(std::string_view name) const {
  for (const auto& [n, v] : facts)
    if (n == name) return v;
  return {};
}

void ControlsStart::set_fact(std::string_view name, std::string_view value) {
  for (auto& [n, v] : facts) {
    if (n == name) {
      v = value;
      return;
    }
  }
  facts.emplace_back(name, value);
}

std::string ControlsWriter::begin(const ControlsStart& s) {
  *this = {};
  std::string out = std::string(kHead) + "ge-controls 1\n";
  for (const auto& [n, v] : s.facts) out += n + ": " + escaped(v) + "\n";
  for (const auto& [n, v] : s.settings) out += "set " + n + " " + escaped(v) + "\n";
  for (const ControlsBind& b : s.binds)
    out += "bind " + (b.mode == "game" ? "" : "-" + b.mode + " ") + b.key +
           (b.command.empty() ? "" : " " + escaped(b.command)) + "\n";
  for (const auto& [n, v] : s.aliases) out += "alias " + n + " " + escaped(v) + "\n";
  if (s.place) out += "start" + place_words(*s.place, 6) + "\n";
  return out + "\n";
}

std::string ControlsWriter::close_run() {
  const bool open = std::exchange(run_, '\0') != '\0';
  in_run_ = 0;
  return open ? "\n" : "";
}

DeviceId ControlsWriter::number(const Event& e) {
  if (e.type == EventType::key || e.type == EventType::text) return kKeyboard;
  if (e.type == EventType::mouse_motion || e.type == EventType::mouse_button ||
      e.type == EventType::mouse_wheel)
    return kMouse;
  const auto [it, fresh] =
      numbers_.try_emplace(e.device, static_cast<DeviceId>(3 + numbers_.size()));
  return it->second;
}

std::string ControlsWriter::frame(const ControlsFrame& f) {
  const uint64_t us = std::max(last_us_, (f.t_ns + 500) / 1000);
  const std::string length = ms(us - std::exchange(last_us_, us));
  std::string out, devices;
  std::vector<std::string> items;
  double dx = 0, dy = 0;
  bool moved = false, pointer = false;
  const auto end_motion = [&] {
    if (!moved) return;
    items.push_back("mouse " + rounded(dx, 3) + " " + rounded(dy, 3) +
                    (pointer ? " at " + rounded(x_, 2) + " " + rounded(y_, 2) : ""));
    dx = dy = 0;
    moved = pointer = false;
  };
  for (Event e : f.q.events) {
    if (e.type == EventType::mouse_motion) {
      if (e.aux == 0 && (e.v[2] != x_ || e.v[3] != y_)) {
        x_ = e.v[2];
        y_ = e.v[3];
        pointer = moved = true;
      }
      dx += static_cast<double>(e.v[0]);
      dy += static_cast<double>(e.v[1]);
      moved |= e.v[0] != 0 || e.v[1] != 0;
      continue;
    }
    if (e.type == EventType::battery) continue;
    end_motion();
    if (e.type == EventType::device_added) {
      if (e.code >= f.q.plugged.size()) continue;
      DeviceInfo d = f.q.plugged[e.code];
      if (d.kind == DeviceKind::keyboard || d.kind == DeviceKind::mouse) continue;
      d.id = number(e);
      devices += log_line({0, d.id, EventType::device_added, 0, 0, {}}, {d}, true) + "\n";
      continue;
    }
    if (e.type == EventType::device_removed && !numbers_.contains(e.device)) continue;
    e.device = number(e);
    const uint64_t age = f.t_ns > e.t_ns ? f.t_ns - e.t_ns : 0;
    const std::string before = rounded(static_cast<double>(age) * 1e-6, 2);
    const std::string when = before == "0" ? "" : " @" + before;
    const char* does = e.v[0] == 0 ? "release " : e.aux != 0 ? "repeat " : "press ";
    if (e.type == EventType::key) {
      items.push_back(does + key_name(e.code) + when);
    } else if (e.type == EventType::mouse_button) {
      items.push_back((e.v[0] != 0 ? "press mouse_" : "release mouse_") +
                      std::string(mouse_button_name(static_cast<MouseButton>(e.code))) + when);
    } else if (e.type == EventType::mouse_wheel) {
      items.push_back("wheel " + rounded(static_cast<double>(e.v[0]), 3) + " " +
                      rounded(static_cast<double>(e.v[1]), 3) + when);
    } else if (e.type == EventType::text) {
      items.push_back("type " + char_words(static_cast<uint32_t>(e.v[0])) + when);
    } else {
      items.push_back("event " + log_line(e, {}, false) + when);
    }
  }
  const bool only_mouse = moved && !pointer && items.empty() && !f.window.any();
  end_motion();
  if (f.window.focus_lost) items.emplace_back("focus lost");
  if (f.window.focus_gained) items.emplace_back("focus back");
  if (f.window.width > 0)
    items.push_back("size " + std::to_string(f.window.width) + " " +
                    std::to_string(f.window.height));

  if (f.place) out += close_run() + "player" + place_words(*f.place, 2) + "\n";
  if (!devices.empty()) out += close_run() + devices;
  const char kind = only_mouse ? 'm' : items.empty() ? 'i' : '\0';
  if (kind == 0) {
    out += close_run() + length;
    for (size_t i = 0; i < items.size(); i++) out += (i ? "; " : " ") + items[i];
    return out + "\n";
  }
  if (run_ != kind || in_run_ >= kRun) {
    out += close_run() + (kind == 'm' ? "mouse" : "idle");
    run_ = kind;
  }
  in_run_++;
  out += " " + length;
  if (kind == 'm') {
    std::string by = items[0].substr(6);
    by[by.find(' ')] = ',';
    out += ":" + by;
  }
  return out;
}

std::string ControlsWriter::end() { return close_run() + "end\n"; }

std::string write_controls(const ControlsFile& file) {
  ControlsWriter w;
  std::string out = w.begin(file.start);
  for (const ControlsFrame& f : file.frames) out += w.frame(f);
  return file.complete ? out + w.end() : out + "\n";
}

bool read_controls_start(std::string_view line, ControlsStart& start, bool& mine) {
  std::string_view rest = line;
  const std::string_view kind = take_word(rest);
  mine = true;
  if (kind == "start") {
    ControlsPlace p;
    if (!read_place(text::split_words(line), p)) return false;
    start.place = p;
  } else if (kind == "set" || kind == "alias") {
    const std::string name(take_word(rest));
    if (name.empty()) return false;
    (kind == "set" ? start.settings : start.aliases).emplace_back(name, unescaped(rest));
  } else if (kind == "bind") {
    std::string mode = "game", key(take_word(rest));
    if (key.size() > 1 && key[0] == '-') {
      mode = key.substr(1);
      key = take_word(rest);
    }
    if (key.empty()) return false;
    start.binds.push_back({mode, key, unescaped(rest)});
  } else if (kind.size() > 1 && kind.back() == ':') {
    start.set_fact(kind.substr(0, kind.size() - 1), unescaped(rest));
  } else {
    mine = false;
  }
  return true;
}

bool read_controls(std::string_view src, ControlsFile& file, std::string& error) {
  file = {};
  const bool whole = src.empty() || src.back() == '\n';
  const auto all = text::lines(src);
  FrameReader frames{file};
  bool header = false;
  for (size_t i = 0; i < all.size(); i++) {
    auto [n, line] = all[i];
    // A line pasted out of a chat: its indent, its fence, its line ending.
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
    while (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty() || line.front() == '#' || line.starts_with("```")) continue;
    if (!header) {
      if (!line.starts_with("ge-controls 1")) {
        error = "it is no recording of controls: its first line should be \"ge-controls 1\".";
        return false;
      }
      header = true;
      continue;
    }
    if (line == "end") {
      file.complete = true;
      break;
    }
    bool mine = false, ok = true;
    if (file.frames.empty()) ok = read_controls_start(line, file.start, mine);
    const size_t before = file.frames.size();
    if (!mine) ok = frames.line(line);
    for (size_t f = before; f < file.frames.size(); f++) file.frames[f].line = n;
    if (ok) continue;
    if (!whole && i + 1 == all.size()) break;  // cut in the middle of its last line
    error = "line " + std::to_string(n) + " does not read: " + std::string(line.substr(0, 60));
    return false;
  }
  if (!header) error = "it is empty.";
  return header;
}

void tidy_controls(ControlsFile& file, std::string_view (*name_of)(uint16_t)) {
  std::set<std::string, std::less<>> keyboard, pressed;
  for (int u = 0; u < 512; u++)
    if (const auto n = name_of(static_cast<uint16_t>(u)); !n.empty()) keyboard.emplace(n);
  const auto bound_to = [&](std::string_view key) -> std::string_view {
    for (const ControlsBind& b : file.start.binds)
      if (b.mode == "game" && b.key == key) return b.command;
    return {};
  };

  // The console opened last, and only the command that stopped the recording typed into it.
  size_t opened = file.frames.size();
  std::string typed;
  for (size_t i = 0; i < file.frames.size(); i++) {
    for (const Event& e : file.frames[i].q.events) {
      if (e.type == EventType::text) typed += char_words(static_cast<uint32_t>(e.v[0]));
      if (e.type == EventType::key && e.v[0] != 0 && e.aux == 0 &&
          bound_to(name_of(e.code)) == "toggleconsole") {
        opened = i;
        typed.clear();
      }
    }
  }
  if (opened < file.frames.size() && typed.find("contr") <= 1) file.frames.resize(opened);
  // The keys that started and stopped it: on another player's machine they may do something else.
  for (ControlsFrame& f : file.frames)
    std::erase_if(f.q.events, [&](const Event& e) {
      const std::string_view does = e.type == EventType::key ? bound_to(name_of(e.code)) : "";
      return does.starts_with("controls_") || does.starts_with("+controls_");
    });

  for (const ControlsFrame& f : file.frames)
    for (const Event& e : f.q.events)
      if (e.type == EventType::key && e.v[0] != 0)
        if (const auto n = name_of(e.code); !n.empty()) pressed.emplace(n);
  std::erase_if(file.start.binds, [&](const ControlsBind& b) {
    const std::string_view key = std::string_view(b.key).substr(b.key.rfind('+') + 1);
    return keyboard.contains(key) && !pressed.contains(key);
  });
  for (const std::string& key : pressed)
    if (std::ranges::none_of(file.start.binds, [&](const ControlsBind& b) {
          return b.mode == "game" && b.key == key;
        }))
      file.start.binds.push_back({"game", key, ""});

  // The aliases those reach, and the ones they reach.
  std::set<std::string, std::less<>> reached;
  std::vector<std::string> look;
  look.reserve(file.start.binds.size());
  for (const ControlsBind& b : file.start.binds) look.push_back(b.command);
  while (!look.empty()) {
    std::string text = std::move(look.back());
    look.pop_back();
    for (char& c : text)
      if (c == ';' || c == '"' || c == '{' || c == '}' || c == '(' || c == ')') c = ' ';
    std::string_view rest = text;
    while (!rest.empty()) {
      const std::string_view word = take_word(rest);
      for (const auto& [n, body] : file.start.aliases) {
        const bool other_half = word.starts_with('+') && n.starts_with('-') &&
                                std::string_view(n).substr(1) == word.substr(1);
        if ((n == word || other_half) && reached.insert(n).second) look.push_back(body);
      }
    }
  }
  std::erase_if(file.start.aliases, [&](const auto& a) { return !reached.contains(a.first); });
}

bool secret_setting(std::string_view name) {
  std::string low(name);
  for (char& c : low) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  for (const std::string_view w : {"pass", "secret", "token", "rcon", "stream_key", "streamkey",
                                   "cdkey", "cd_key", "credential", "account", "address"})
    if (low.find(w) != std::string::npos) return true;
  return false;
}

ControlsSummary summarize(const ControlsFile& file) {
  ControlsSummary s;
  s.frames = static_cast<int>(file.frames.size());
  uint64_t last = 0;
  for (const ControlsFrame& f : file.frames) {
    bool moved = false, pressed = false;
    for (const Event& e : f.q.events) {
      const bool down = e.v[0] != 0 && e.aux == 0;
      if (e.type == EventType::key && down) s.keys++, pressed = true;
      if (e.type == EventType::mouse_button && down) s.clicks++, pressed = true;
      if (e.type == EventType::text) s.typed = true;
      if (e.type == EventType::mouse_motion && (e.v[0] != 0 || e.v[1] != 0)) {
        moved = true;
        s.mouse_x += std::fabs(static_cast<double>(e.v[0]));
        s.mouse_y += std::fabs(static_cast<double>(e.v[1]));
      }
    }
    s.motions += moved;
    const double took = static_cast<double>(f.t_ns - last) * 1e-9;
    if (took > s.longest) {
      s.longest = took;
      s.longest_at = static_cast<double>(last) * 1e-9;
      s.longest_moved = moved;
      s.longest_pressed = pressed;
    }
    last = f.t_ns;
  }
  s.seconds = static_cast<double>(last) * 1e-9;
  return s;
}

}  // namespace ge::input
