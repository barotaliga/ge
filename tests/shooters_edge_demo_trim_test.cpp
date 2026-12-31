// One player's recording cut to a stretch of its time (client/demos/demo_trim.hpp), each game's:
// the shorter one plays from its first frame and shows at each moment what the whole one showed
// then.
//
// ge:summary Tests a recording cut to a stretch: every kept frame shows what it did in the whole
// ge:keywords trim cut trim_ged recordings frames equal opening delta start moved
// ge:skill replay shooter testing
#include "shooters_edge/client/demos/demo_trim.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/series.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_convert.hpp"
#include "shooters_edge/client/demos/demo_timeline.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q2/client/q2_demo.hpp"
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"

namespace cl = shooters_edge::client;

namespace {

using Bytes = std::vector<uint8_t>;

bool same(const ge::shooter::Vec3f& a, const ge::shooter::Vec3f& b) {
  return a.x == b.x && a.y == b.y && a.z == b.z;
}
// A thing out of sight keeps what it last was, which nothing draws.
bool same(const cl::DemoEntity& a, const cl::DemoEntity& b) {
  if (a.present != b.present) return false;
  if (!a.present) return true;
  return same(a.origin, b.origin) && same(a.angles, b.angles) && a.model == b.model &&
         a.frame == b.frame && a.skin == b.skin && a.effects == b.effects &&
         a.render_fx == b.render_fx && a.loop == b.loop && a.alpha == b.alpha &&
         a.scale == b.scale && a.weapon_frame == b.weapon_frame && a.dead == b.dead &&
         std::ranges::equal(a.more, b.more);
}
template <class List>
bool same_things(const List& a, const List& b) {
  const cl::DemoEntity none;
  for (size_t k = 0; k < std::max(a.size(), b.size()); k++)
    if (!same(k < a.size() ? a[k] : none, k < b.size() ? b[k] : none)) return false;
  return true;
}

// What of the two states differs, "" for nothing.
std::string differs(const cl::DemoState& a, const cl::DemoState& b) {
  if (a.time != b.time) return "time";
  if (a.map != b.map) return "map";
  if (a.models != b.models) return "models";
  if (a.sounds != b.sounds) return "sounds";
  if (a.names != b.names) return "names";
  if (a.teams != b.teams) return "teams";
  if (a.frags != b.frags) return "frags";
  if (a.top != b.top || a.bottom != b.bottom) return "colours";
  if (a.light_styles != b.light_styles) return "light styles";
  if (a.statics.size() != b.statics.size()) return "statics";
  if (a.static_sounds.size() != b.static_sounds.size()) return "static sounds";
  if (a.status_bar != b.status_bar) return "status bar";
  if (a.layout != b.layout) return "layout";
  if (a.inventory != b.inventory) return "inventory";
  if (a.q2_stats != b.q2_stats) return "status numbers";
  if (a.serverinfo != b.serverinfo) return "server info";
  if (a.intermission != b.intermission) return "intermission";
  if (a.player != b.player || a.view_entity != b.view_entity) return "player";
  if (!same(a.eye, b.eye)) return "eye";
  if (!same(a.angles, b.angles)) return "angles";
  if (!std::ranges::equal(a.stats, b.stats)) return "stats";
  if (!same_things(a.players, b.players)) return "players";
  if (!same_things(a.entities, b.entities)) return "things";
  return "";
}

struct Shown {
  double time = 0;
  cl::DemoState state;
};

// The recording in the middle of its time, and every frame of it against the whole one's.
std::string cut_and_compare(const Bytes& recording, int64_t from_ms, int64_t to_ms) {
  std::string error;
  cl::DemoPackOptions options;
  options.meta = {{"start", "1767092400"}, {"title", "a match"}};
  Bytes ged, shorter, plain;
  if (!cl::pack_demo(recording, ged, error, options)) return "packing: " + error;
  ge::replay::TrimCut cut;
  if (!cl::trim_ged(ged, from_ms, to_ms, shorter, cut, error)) return "cutting: " + error;
  if (cut.from_ms > from_ms || cut.to_ms < to_ms) return "less was kept than asked for";
  for (const auto& [key, value] : ge::replay::ged_meta(shorter))
    if (key == "start" && value != std::to_string(1767092400 + (cut.from_ms + 500) / 1000))
      return "the start is " + value;
  if (!cl::unpack_demo(shorter, plain, error)) return "unpacking: " + error;
  if (plain.size() >= recording.size()) return "it is no shorter";
  std::vector<cl::ViewMarks> marks;
  if (!cl::demo_timelines(plain, marks, error)) return "its timeline: " + error;
  if (marks.size() != 1) return std::to_string(marks.size()) + " levels";
  // Both ends are rounded, each on its own clock.
  if (std::abs(marks[0].end_ms - (cut.to_ms - cut.from_ms)) > 1)
    return "it runs " + std::to_string(marks[0].end_ms) + " ms";

  cl::Demo whole, part;
  if (!cl::open_demo(recording, whole, error) || !cl::open_demo(plain, part, error)) return error;
  int64_t compared = 0;
  bool begun = false;
  for (;;) {
    const cl::DemoRead read = cl::next_frame(part, error);
    if (read == cl::DemoRead::error) return "frame " + std::to_string(compared) + ": " + error;
    if (read == cl::DemoRead::end) break;
    // The opening's own frames show nothing yet.
    if (!begun) {
      while (whole.state.time < part.state.time || whole.state.map.empty())
        if (cl::next_frame(whole, error) != cl::DemoRead::frame) return "no frame at its start";
      if (!differs(whole.state, part.state).empty() && compared++ < 40) continue;
      begun = true;
      compared = 1;
      continue;
    }
    // The opening's last frame may already show all of the first one kept.
    if (compared < 40 && part.state.time == whole.state.time &&
        differs(whole.state, part.state).empty())
      continue;
    do {
      if (cl::next_frame(whole, error) != cl::DemoRead::frame)
        return "it holds more than the whole";
    } while (compared < 40 && whole.state.time <= part.state.time &&
             !differs(whole.state, part.state).empty());
    if (const std::string what = differs(whole.state, part.state); !what.empty())
      return "frame " + std::to_string(compared) + " at " + std::to_string(part.state.time) +
             " s: the " + what;
    compared++;
  }
  return begun && compared > 2 ? "" : "nothing was compared";
}

// Cut in its middle, at its end alone and at its start alone.
void check_cuts(const char* what, const Bytes& recording) {
  std::vector<cl::ViewMarks> marks;
  std::string error;
  CHECK_MSG(cl::demo_timelines(recording, marks, error) && marks.size() == 1, error);
  if (marks.size() != 1) return;
  const int64_t end = marks[0].end_ms;
  for (const auto& [from, to] :
       {std::pair{end / 3, end * 2 / 3}, {int64_t{0}, end / 2}, {end / 2, end}}) {
    const std::string wrong = cut_and_compare(recording, from, to);
    CHECK_MSG(wrong.empty(), std::string(what) + " " + std::to_string(from) + " to " +
                                 std::to_string(to) + " ms: " + wrong);
  }
}

}  // namespace

TEST(a_single_player_demo_cut_shows_what_the_whole_one_did) {
  check_cuts("dem", cl::write_single_demo(cl::loop_script("halls", {128, 192, 24}, 64, 90)));
}

TEST(a_quakeworld_recording_cut_shows_what_the_whole_one_did) {
  const cl::DemoScript s = cl::loop_script("halls", {128, 192, 24}, 64, 90);
  check_cuts("qwd", cl::write_client_demo(s));
  // One made by the converter, whose entity lists change the ones before them.
  Bytes made;
  cl::ConvertNotes notes;
  std::string error;
  CHECK_MSG(
      cl::convert_demo(cl::write_single_demo(s), cl::DemoFormat::client, {}, made, notes, error),
      error);
  check_cuts("qwd, lists as changes", made);
}

TEST(a_quake2_recording_cut_shows_what_the_whole_one_did) {
  check_cuts("dm2", cl::q2_fixture(12, 7, 3, 24, true, true));
}

TEST(a_quake3_recording_cut_shows_what_the_whole_one_did) {
  cl::Q3DemoScript s;
  s.snapshots = 200;
  s.lose_every = 7;
  s.whole_every = 0;
  s.seats = true;
  s.commands = {{20, "scores 2 0 0 0 5 40 1 0 0 0 0 0 0 0 0 0 0 1 3 50 1 0 0 0 0 0 0 0 0 0 0"}};
  check_cuts("dm_68", cl::write_q3_demo(s));
}
