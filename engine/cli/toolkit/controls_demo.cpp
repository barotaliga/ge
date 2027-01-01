// The controls rows over a demo (controls_demo.hpp).
//
// ge:summary The controls cut and find rows: a demo's player to a file, ways between two places
// ge:keywords toolkit controls cut find controls_demo_rows quickest-way next-command
// ge:skill agent-interface input
// ge:test tests/toolkit_controls_demo_test.cpp
#include "cli/toolkit/controls_demo.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "input/controls_demo.hpp"

namespace ge::toolkit {
namespace {

constexpr size_t kListed = 20;

template <class... A>
std::string words(const char* format, A... a) {
  std::array<char, 400> out{};
  std::snprintf(out.data(), out.size(), format, a...);
  return out.data();
}

std::string json_words(std::string_view s) {
  std::string out = "\"";
  for (const char c : s) {
    if (c == '"' || c == '\\') out += '\\';
    out += static_cast<unsigned char>(c) < 32 ? ' ' : c;
  }
  return out + "\"";
}

const input::ControlsDemoReader* reader_of(const Call& call, Outcome& o) {
  const std::string& path = call.words[0];
  std::string reads;
  for (const input::ControlsDemoReader& r : call.controls_readers) {
    if (path.ends_with(r.ending)) return &r;
    reads += (reads.empty() ? "" : ", ") + std::string(r.ending);
  }
  o.findings.push_back(
      {Severity::error, "nothing here reads the controls in " + path, path,
       reads.empty() ? "a game's own CLI reads its demos" : "the demos it reads end in " + reads});
  return nullptr;
}

// A number a flag gives; false, with the finding, when it is none.
bool number(const Call& call, std::string_view name, double& to, Outcome& o) {
  const std::string v = flag_value(call, name);
  if (v.empty()) return true;
  char* end = nullptr;
  to = std::strtod(v.c_str(), &end);
  if (*end == '\0' && to >= 0) return true;
  o.exit = 2;
  o.findings.push_back({Severity::error, "--" + std::string(name) + "=" + v + " is no number",
                        call.words[0], "give seconds or units: --" + std::string(name) + "=12.5"});
  return false;
}

Outcome run_cut(const Call& call) {
  Outcome o;
  input::ControlsCut cut{flag_value(call, "player"), 0, 0};
  if (!number(call, "from", cut.from, o) || !number(call, "to", cut.to, o)) return o;
  if (cut.player.empty() || !(cut.to > cut.from)) {
    o.exit = 2;
    o.findings.push_back({Severity::error,
                          "it takes --player=<name or number>, --from=<s> and a later --to=<s>",
                          call.words[0],
                          call.program + " controls cut " + call.words[0] +
                              " way.controls --player=0 --from=10 "
                              "--to=15"});
    return o;
  }
  const input::ControlsDemoReader* reader = reader_of(call, o);
  if (reader == nullptr) return o;
  input::ControlsCutResult r;
  std::string error;
  if (!input::cut_controls(*reader, call.words[0], cut, r, error)) {
    o.findings.push_back({Severity::error, call.words[0] + ": " + error, call.words[0],
                          "--player takes a name, a part of one or a number, --from and --to the "
                          "times the play bar shows"});
    return o;
  }
  r.file.start.set_fact("demo", std::filesystem::path(call.words[0]).filename().string());
  r.file.start.set_fact("stretch", words("%.2f to %.2f seconds", cut.from, cut.from + r.seconds));
  std::ofstream out(call.words[1], std::ios::binary | std::ios::trunc);
  out << input::write_controls(r.file);
  out.close();
  if (!out) {
    o.findings.push_back({Severity::error, "cannot write " + call.words[1], call.words[1],
                          "name a file in a folder that can be written"});
    return o;
  }
  o.written.push_back(call.words[1]);
  o.summary = words("%.2f s of ", r.seconds) + r.name +
              (r.exact ? ", his own keys and mouse"
                       : ", his keys worked out from how he moved, " +
                             std::string(r.file.start.fact("strays")));
  o.result =
      words("{\"seconds\":%.3f,\"exact\":%s,\"player\":", r.seconds, r.exact ? "true" : "false") +
      json_words(r.name) + ",\"map\":" + json_words(r.file.start.fact("map")) + "}";
  if (!r.ended.empty())
    o.findings.push_back({Severity::note, "it ends before --to: " + r.ended, call.words[1], ""});
  if (const auto& p = r.file.start.place)
    if (const double speed = std::hypot(p->velocity[0], p->velocity[1]); speed > 50)
      o.findings.push_back(
          {Severity::note,
           words("he is already moving at %.0f units a second as it starts: from a standstill it "
                 "goes another way",
                 speed),
           call.words[1], "an earlier --from, where he stands or runs straight, starts better"});
  o.next = "play it in the game: +controls_play " + call.words[1] +
           " log, or controls_play_here from its start";
  return o;
}

Outcome run_find(const Call& call) {
  Outcome o;
  input::ControlsSearch s;
  s.start = flag_value(call, "start");
  s.end = flag_value(call, "end");
  s.player = flag_value(call, "player");
  if (!number(call, "near", s.near, o) || !number(call, "within", s.within, o)) return o;
  if (s.start.empty() || s.end.empty()) {
    o.exit = 2;
    o.findings.push_back(
        {Severity::error, "it takes --start and --end, each x,y,z or an item", call.words[0],
         call.program + " controls find " + call.words[0] + " --start=quad --end=\"red armor\""});
    return o;
  }
  const input::ControlsDemoReader* reader = reader_of(call, o);
  if (reader == nullptr) return o;
  std::vector<input::ControlsStretch> found;
  std::string error;
  if (!input::find_controls(*reader, call.words[0], s, found, error)) {
    o.findings.push_back({Severity::error, call.words[0] + ": " + error, call.words[0],
                          "getpos or the game's own command tells where one stands"});
    return o;
  }
  o.summary = words("%zu times someone went that way", found.size());
  if (found.empty()) {
    o.next = words("a wider --near (now %g) or a longer --within (now %g)", s.near, s.within);
    o.result = "{\"stretches\":[]}";
    return o;
  }
  o.text = "   took      from        to  starts at  player\n";
  o.result = "{\"stretches\":[";
  for (size_t i = 0; i < std::min(found.size(), kListed); i++) {
    const input::ControlsStretch& f = found[i];
    o.text += words("%7.2f  %8.2f  %8.2f  %5.0f u/s  %d ", f.to - f.from, f.from, f.to, f.speed,
                    f.player) +
              f.name + "\n";
    o.result += words(
                    "%s{\"seconds\":%.3f,\"from\":%.3f,\"to\":%.3f,\"speed\":%.0f,\"number\":%d,"
                    "\"player\":",
                    i ? "," : "", f.to - f.from, f.from, f.to, f.speed, f.player) +
                json_words(f.name) + "}";
  }
  o.result += "]}";
  o.next = call.program + " controls cut " + call.words[0] +
           words(" way.controls --player=%d --from=%.2f --to=%.2f", found[0].player, found[0].from,
                 found[0].to);
  return o;
}

constexpr Flag kCutFlags[] = {{"player", "<who>", "his name, a part of it, or his number"},
                              {"from", "<s>", "where it starts, on the play bar's clock"},
                              {"to", "<s>", "where it ends"}};
constexpr Flag kFindFlags[] = {
    {"start", "<place>", "x,y,z, or an item's name where the game knows the map's"},
    {"end", "<place>", "the same, for where it goes"},
    {"player", "<who>", "only his ways"},
    {"near", "<units>", "how close he comes to each (64)"},
    {"within", "<s>", "the longest it may take (30)"}};

constexpr Row kRows[] = {
    {"controls cut",
     "<demo> <out>",
     2,
     2,
     "create",
     "a player's keys and mouse for a stretch of a demo, as a file that moves one's own player the "
     "same way (controls_play)",
     kCutFlags,
     "controls cut match.ged way.controls --player=fifi --from=61.5 --to=68",
     "debug",
     run_cut,
     {},
     "demo-controls"},
    {"controls find",
     "<demo>",
     1,
     1,
     "see",
     "the stretches of a demo in which a player went from one place of the map to another, the "
     "quickest first",
     kFindFlags,
     "controls find match.ged --start=quad --end=\"red armor\"",
     "debug",
     run_find,
     {},
     "demo-controls"},
};

}  // namespace

std::span<const Row> controls_demo_rows() { return kRows; }

}  // namespace ge::toolkit
