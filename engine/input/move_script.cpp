// Movement scripts read (move_script.hpp); the runner is in move_runner.cpp.
//
// ge:summary A movement script's lines read into steps, each mistake named with its line
// ge:keywords move-script read_moves ge-moves parse steps until check repeat is_moves
// ge:skill input
// ge:test tests/input_move_script_test.cpp
#include "input/move_script.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "input/names.hpp"
#include "input/text.hpp"

namespace ge::input {
namespace {

using Kind = MoveStep::Kind;
using Words = std::vector<std::string>;

constexpr size_t kMostSteps = 20'000;
constexpr double kTapMs = 50, kTurnMs = 200;

std::string_view line_of(std::string_view line) {
  while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
  while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
  return line;
}

bool skipped(std::string_view line) {
  return line.empty() || line.front() == '#' || line.starts_with("```");
}

bool num(const Words& w, size_t i, double& out) {
  const auto v = i < w.size() ? text::number(w[i]) : std::nullopt;
  if (!v || !std::isfinite(*v)) return false;
  out = *v;
  return true;
}

std::string button(const std::string& name, MoveButton& b) {
  b.name = name;
  if (name.starts_with("mouse_")) {
    const auto m = mouse_button_from_name(std::string_view(name).substr(6));
    if (!m) return "there is no mouse button \"" + name + "\" (mouse_left, mouse_right).";
    b.mouse = true;
    b.code = static_cast<uint16_t>(*m);
    return {};
  }
  const auto k = key_from_name(name);
  if (!k) return "there is no key \"" + name + "\" (w, space, left_shift, mouse_left).";
  b.code = *k;
  return {};
}

constexpr std::string_view kTests =
    "it takes x, y, z, speed, up, health, pitch or yaw with > or < and a number; near x y [z] "
    "within r; ground, air, still, dead, dry, in water|slime|lava; joined with and.";

std::string tests(const Words& w, size_t i, size_t end, std::vector<MoveTest>& out) {
  constexpr std::array<std::pair<std::string_view, char>, 8> kOf = {{{"x", 'x'},
                                                                     {"y", 'y'},
                                                                     {"z", 'z'},
                                                                     {"speed", 's'},
                                                                     {"up", 'u'},
                                                                     {"health", 'h'},
                                                                     {"pitch", 'p'},
                                                                     {"yaw", 'w'}}};
  constexpr std::array<std::pair<std::string_view, MoveTest::Kind>, 5> kIs = {
      {{"ground", MoveTest::Kind::ground},
       {"air", MoveTest::Kind::air},
       {"still", MoveTest::Kind::still},
       {"dead", MoveTest::Kind::dead},
       {"dry", MoveTest::Kind::dry}}};
  while (i < end) {
    MoveTest t;
    const std::string& word = w[i];
    const auto* of = std::ranges::find(kOf, word, &std::pair<std::string_view, char>::first);
    const auto* is =
        std::ranges::find(kIs, word, &std::pair<std::string_view, MoveTest::Kind>::first);
    if (of != kOf.end()) {
      if (i + 2 >= end || (w[i + 1] != ">" && w[i + 1] != "<") || !num(w, i + 2, t.than))
        return std::string(kTests);
      t.kind = w[i + 1] == ">" ? MoveTest::Kind::more : MoveTest::Kind::less;
      t.of = of->second;
      i += 3;
    } else if (is != kIs.end()) {
      t.kind = is->second;
      i++;
    } else if (word == "in" && i + 1 < end) {
      t.kind = MoveTest::Kind::in;
      t.liquid = w[i + 1];
      i += 2;
    } else if (word == "near") {
      t.kind = MoveTest::Kind::near;
      size_t n = 0;
      for (i++; i < end && n < 3 && num(w, i, t.at[n]); i++) n++;
      t.flat = n == 2;
      if (n < 2 || i + 1 >= end || w[i] != "within" || !num(w, i + 1, t.than))
        return std::string(kTests);
      i += 2;
    } else {
      return std::string(kTests);
    }
    out.push_back(std::move(t));
    if (i == end) return {};
    if (w[i++] != "and") return std::string(kTests);
  }
  return std::string(kTests);
}

// One step; what is wrong with it, or "".
std::string read_step(std::string_view line, MoveStep& s) {
  s.words = line;
  Words w = text::split_words(line);
  const std::string kind = w[0];
  if (kind == "say" || kind == "run") {
    s.kind = kind == "say" ? Kind::say : Kind::run;
    s.text = line_of(line.substr(3));
    return s.text.empty() ? kind + " what?" : "";
  }
  if (kind == "hold" || kind == "release" || kind == "tap") {
    s.kind = kind == "hold" ? Kind::hold : kind == "tap" ? Kind::tap : Kind::release;
    s.ms = kTapMs;
    if (s.kind == Kind::tap && w.size() > 2 && w.back().size() > 1 && num(w, w.size() - 1, s.ms))
      w.pop_back();
    if (s.kind == Kind::release && w.size() == 2 && w[1] == "all") return {};
    for (size_t i = 1; i < w.size(); i++) {
      MoveButton b;
      if (std::string no = button(w[i], b); !no.empty()) return no;
      s.buttons.push_back(std::move(b));
    }
    return s.buttons.empty() ? kind + " which keys?" : "";
  }
  if (kind == "wait" || kind == "pictures") {
    s.kind = kind == "wait" ? Kind::wait : Kind::pictures;
    if (w.size() != 2 || !num(w, 1, s.ms) || s.ms < 0 || s.ms > 1e7)
      return kind + " takes a time in ms.";
    if (s.kind == Kind::pictures && (s.ms < 1 || s.ms > 100))
      return "a picture is 1 to 100 ms long.";
    return {};
  }
  if (kind == "until" || kind == "check") {
    s.kind = kind == "until" ? Kind::until : Kind::check;
    size_t end = w.size();
    if (s.kind == Kind::until && end > 3 && w[end - 2] == "for") {
      if (!num(w, end - 1, s.limit) || s.limit <= 0) return "for takes seconds.";
      end -= 2;
    }
    return tests(w, 1, end, s.tests);
  }
  if (kind == "turn" || kind == "look" || kind == "face" || kind == "track") {
    s.kind = kind == "turn"   ? Kind::turn
             : kind == "look" ? Kind::look
             : kind == "face" ? Kind::face
                              : Kind::track;
    s.ms = kTurnMs;
    if (w.back() == "meanwhile") {
      s.meanwhile = true;
      w.pop_back();
    }
    if (w.size() > 3 && w[w.size() - 2] == "over") {
      if (!num(w, w.size() - 1, s.ms) || s.ms < 0) return "over takes a time in ms.";
      w.resize(w.size() - 2);
    }
    size_t n = 0;
    while (n < 3 && num(w, n + 1, s.to[n])) n++;
    const bool point = s.kind == Kind::face || s.kind == Kind::track;
    s.flat = n == 2;
    const bool right = n + 1 == w.size() && (point                  ? n >= 2
                                             : s.kind == Kind::turn ? n >= 1
                                                                    : n == 2);
    if (n > 2 && !point) return kind + " takes two angles.";
    return right            ? ""
           : point          ? kind + " takes a point: x y, or x y z."
           : kind == "turn" ? "turn takes degrees to the right, and down: turn 90, turn 90 -10."
                            : "look takes a pitch (down) and a yaw: look 0 90.";
  }
  return "\"" + kind +
         "\" is no step: hold, release, tap, wait, until, check, turn, look, face, track, say, "
         "run, repeat, next, pictures, end.";
}

}  // namespace

bool is_moves(std::string_view src) {
  for (const auto& [n, raw] : text::lines(src))
    if (const auto line = line_of(raw); !skipped(line)) return line.starts_with("ge-moves");
  return false;
}

bool read_moves(std::string_view src, MoveScript& script, std::string& error) {
  script = {};
  struct Loop {
    size_t from;
    int times, line;
  };
  std::vector<Loop> loops;
  bool header = false;
  const auto wrong = [&](int n, const std::string& why) {
    error = "line " + std::to_string(n) + ": " + why;
    return false;
  };
  for (const auto& [n, raw] : text::lines(src)) {
    const std::string_view line = line_of(raw);
    if (skipped(line)) continue;
    if (!header) {
      if (!line.starts_with("ge-moves 1"))
        return wrong(n, "a movement script's first line is \"ge-moves 1\".");
      header = true;
      continue;
    }
    if (line == "end") break;
    if (script.steps.empty() && loops.empty()) {
      bool mine = false;
      if (!read_controls_start(line, script.start, mine))
        return wrong(n, "it does not read: " + std::string(line.substr(0, 60)));
      if (mine) continue;
    }
    const Words w = text::split_words(line);
    if (w.empty()) continue;
    if (w[0] == "repeat") {
      double times = 0;
      if (w.size() != 2 || !num(w, 1, times) || times < 1 || times > 1000)
        return wrong(n, "repeat takes how many times, 1 to 1000.");
      loops.push_back({script.steps.size(), static_cast<int>(times), n});
      continue;
    }
    if (w[0] == "next") {
      if (loops.empty()) return wrong(n, "next without a repeat before it.");
      const Loop l = loops.back();
      loops.pop_back();
      const std::vector<MoveStep> body(script.steps.begin() + static_cast<std::ptrdiff_t>(l.from),
                                       script.steps.end());
      if (script.steps.size() + body.size() * static_cast<size_t>(l.times) > kMostSteps)
        return wrong(n, "it repeats too much: more than 20000 steps.");
      for (int i = 1; i < l.times; i++)
        script.steps.insert(script.steps.end(), body.begin(), body.end());
      continue;
    }
    MoveStep s;
    s.line = n;
    if (const std::string no = read_step(line, s); !no.empty()) return wrong(n, no);
    script.steps.push_back(std::move(s));
  }
  if (!header) {
    error = "it is empty.";
    return false;
  }
  if (!loops.empty()) return wrong(loops.back().line, "this repeat has no next after it.");
  if (script.steps.empty()) {
    error = "it holds no steps.";
    return false;
  }
  return true;
}

}  // namespace ge::input
