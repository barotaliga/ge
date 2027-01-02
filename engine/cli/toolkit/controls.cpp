// The controls group's rows and bodies (controls.hpp).
//
// ge:summary The controls show and tidy rows: a recording's events by time, one stretch kept
// ge:keywords toolkit controls controls_rows show tidy presses longest-pictures
// ge:skill agent-interface input
// ge:test tests/toolkit_controls_test.cpp
#include "cli/toolkit/controls.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "console/binds.hpp"
#include "input/controls_file.hpp"
#include "input/move_script.hpp"
#include "input/names.hpp"

namespace ge::toolkit {
namespace {

constexpr size_t kLongest = 5;

template <class... A>
std::string words(const char* format, A... a) {
  std::array<char, 200> out{};
  std::snprintf(out.data(), out.size(), format, a...);
  return out.data();
}

bool read(const std::string& path, input::ControlsFile& file, Outcome& o) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    o.findings.push_back({Severity::error, "cannot read " + path, path, "check the path"});
    return false;
  }
  const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  std::string error;
  if (input::read_controls(text, file, error)) return true;
  o.findings.push_back({Severity::error, path + ": " + error, path,
                        "the format is in engine/input/controls_file.hpp"});
  return false;
}

double seconds(uint64_t ns) { return static_cast<double>(ns) * 1e-9; }

// A movement script checked: its steps counted, or its mistake.
bool show_moves(const Call& call, Outcome& o) {
  std::ifstream in(call.words[0], std::ios::binary);
  const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  if (!input::is_moves(text)) return false;
  input::MoveScript script;
  std::string error;
  if (!input::read_moves(text, script, error)) {
    o.findings.push_back({Severity::error, call.words[0] + ": " + error, call.words[0],
                          "the steps are in engine/input/move_script.hpp"});
    return true;
  }
  for (const input::MoveStep& s : script.steps) o.text += words("%5d  ", s.line) + s.words + "\n";
  o.result = words("{\"steps\":%zu}", script.steps.size());
  o.summary = words("a movement script of %zu steps, and it reads", script.steps.size());
  o.next = "play it in the game: +controls_play " + call.words[0] + " log quit";
  return true;
}

Outcome run_show(const Call& call) {
  Outcome o;
  if (show_moves(call, o)) return o;
  input::ControlsFile f;
  if (!read(call.words[0], f, o)) return o;
  const input::ControlsSummary s = input::summarize(f);
  for (const auto& [name, value] : f.start.facts) {
    o.text += name;
    o.text += ": ";
    o.text += value;
    o.text += '\n';
  }
  if (f.start.place) {
    const auto& p = *f.start.place;
    o.text += words("start: %g %g %g looking %g %g\n", p.at[0], p.at[1], p.at[2], p.angles[0],
                    p.angles[1]);
  }
  o.text += words("%zu settings, %zu binds\n\n", f.start.settings.size(), f.start.binds.size());

  // Presses and releases by time, and the pictures that took the longest.
  std::vector<std::pair<uint64_t, size_t>> longest;
  uint64_t before = 0;
  for (size_t i = 0; i < f.frames.size(); i++) {
    const input::ControlsFrame& fr = f.frames[i];
    longest.emplace_back(fr.t_ns - before, i);
    before = fr.t_ns;
    for (const input::Event& e : fr.q.events) {
      std::string what;
      if (e.aux != 0) continue;
      if (e.type == input::EventType::key)
        what = input::key_name(e.code);
      else if (e.type == input::EventType::mouse_button)
        what = "mouse " +
               std::string(input::mouse_button_name(static_cast<input::MouseButton>(e.code)));
      if (!what.empty())
        o.text += words("%8.3f  %s %s\n", seconds(e.t_ns), e.v[0] != 0 ? "press  " : "release",
                        what.c_str());
    }
  }
  std::ranges::stable_sort(longest, [](const auto& a, const auto& b) { return a.first > b.first; });
  longest.resize(std::min(longest.size(), kLongest));
  o.text += "\nthe longest pictures (ms, when it began, what came in during it)\n";
  o.result = words("{\"seconds\":%.3f,\"frames\":%d,\"keys\":%d,\"clicks\":%d,\"complete\":%s,",
                   s.seconds, s.frames, s.keys, s.clicks, f.complete ? "true" : "false") +
             "\"longest\":[";
  for (size_t i = 0; i < longest.size(); i++) {
    const auto& [took, at] = longest[i];
    bool moved = false, pressed = false;
    for (const input::Event& e : f.frames[at].q.events) {
      moved |= e.type == input::EventType::mouse_motion;
      pressed |= e.type != input::EventType::mouse_motion && e.v[0] != 0;
    }
    const double began = seconds(f.frames[at].t_ns - took);
    o.text += words("%8.1f  at %.3f  %s%s\n", seconds(took) * 1e3, began, moved ? "mouse " : "",
                    pressed ? "press" : "");
    o.result +=
        words("%s{\"ms\":%.3f,\"at\":%.3f,\"mouse\":%s,\"press\":%s}", i ? "," : "",
              seconds(took) * 1e3, began, moved ? "true" : "false", pressed ? "true" : "false");
  }
  o.result += "]}";
  o.summary = words("%.1f s in %d pictures, %d keys and %d clicks, the longest picture %.0f ms",
                    s.seconds, s.frames, s.keys, s.clicks, s.longest * 1e3);
  if (!f.complete)
    o.findings.push_back(
        {Severity::note, "it was cut short: the game stopped while recording", call.words[0], ""});
  o.next = "play it in the game: +controls_play " + call.words[0] + " quit";
  return o;
}

Outcome run_tidy(const Call& call) {
  Outcome o;
  input::ControlsFile f;
  if (!read(call.words[0], f, o)) return o;
  const size_t had = f.frames.size();
  const auto at = [&](std::string_view name, double fallback) {
    const std::string v = flag_value(call, name);
    return v.empty() ? fallback : std::strtod(v.c_str(), nullptr);
  };
  const double from = at("from", 0), to = at("to", 1e9);
  if (!(from >= 0 && to > from)) {
    o.exit = 2;
    o.findings.push_back({Severity::error, "--from must come before --to, in seconds",
                          call.words[0], call.program + " controls show " + call.words[0]});
    return o;
  }
  // A stretch from later on starts where the player had come to by then.
  std::vector<input::ControlsFrame> kept;
  uint64_t start = 0;
  for (input::ControlsFrame& fr : f.frames) {
    if (seconds(fr.t_ns) <= from && from > 0) {
      if (fr.place) f.start.place = fr.place;
      start = fr.t_ns;
      continue;
    }
    if (seconds(fr.t_ns) > to) break;
    fr.t_ns -= start;
    for (input::Event& e : fr.q.events) e.t_ns -= std::min(e.t_ns, start);
    kept.push_back(std::move(fr));
  }
  f.frames = std::move(kept);
  input::tidy_controls(f, console::usage_key);
  f.complete = true;
  std::ofstream out(call.words[1], std::ios::binary | std::ios::trunc);
  out << input::write_controls(f);
  out.close();
  if (!out) {
    o.findings.push_back({Severity::error, "cannot write " + call.words[1], call.words[1],
                          "name a file in a folder that can be written"});
    return o;
  }
  o.written.push_back(call.words[1]);
  o.summary = words("%zu of %zu pictures kept", f.frames.size(), had);
  if (from > 0)
    o.findings.push_back({Severity::note,
                          "keys already held at --from are not pressed in what is left",
                          call.words[1], "add a line `press <key>` at its start"});
  return o;
}

constexpr Flag kTidyFlags[] = {{"from", "<s>", "leave out what came before this time"},
                               {"to", "<s>", "leave out what came after it"}};

constexpr Flag kFilmFlags[] = {
    {"from", "<s>", "begin here in the recording"},
    {"to", "<s>", "and end here"},
    {"again", "<s>", "a shot this often while fire is held (0.8)"},
    {"game", "<name>", "the film's game, when the recording names none"}};

constexpr Row kRows[] = {
    {"controls show",
     "<file>",
     1,
     1,
     "see",
     "a recording of a player's controls: where it starts, every press with its time, and the "
     "pictures that took the longest with what came in during them; or a movement script read "
     "through, its mistake at its line",
     {},
     "controls show dm3-20261231-101500.controls",
     "debug",
     run_show},
    {"controls tidy", "<file> <out>", 2, 2, "build",
     "the same recording without the binds it never presses and the console it was stopped from; "
     "--from and --to keep one stretch",
     kTidyFlags, "controls tidy run.controls short.controls --from=2 --to=5", "debug", run_tidy},
    {"controls film", "<file> <out>", 2, 2, "build",
     "a recording as a movement an actor in a film performs (`rook acts run.motion`): the way, "
     "the jumps, where they looked and when they fired. Out ends in .motion, or in .ges for a "
     "first film that plays it with the movement beside it",
     kFilmFlags, "controls film run.controls run.ges", "movie", run_controls_film},
};

}  // namespace

std::span<const Row> controls_rows() { return kRows; }

}  // namespace ge::toolkit
