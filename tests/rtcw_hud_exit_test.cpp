// Return to Castle Wolfenstein's exit board (rtcw_hud_exit.hpp) and the texts it is written in
// (rtcw_words.hpp).
//
// ge:summary Tests: Return to Castle Wolfenstein's exit board and its packs' texts by name
// ge:keywords rtcw hud exit-board mission-stats words translation pickupnames test
// ge:skill ui testing
#include "shooters_edge/games/rtcw/hud/rtcw_hud_exit.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_words.hpp"

namespace gc = ge::classic;
namespace hud = shooters_edge::hud;
using hud::RtcwHudOp;
using Kind = RtcwHudOp::Kind;

namespace {

// Texts that each tell their place in the file.
std::string numbered_texts() {
  std::string out = "// what is said\n";
  for (int i = 0; i < 49; ++i) out += "\"text " + std::to_string(i) + "\"\n";
  return out;
}

struct AtTheExit {
  gc::RtcwPlayerState ps;
  hud::RtcwHudMemory m;
  hud::RtcwHudInput in;
  hud::RtcwWords words = hud::read_rtcw_words(numbered_texts(), "");
  AtTheExit() {
    in.on.alpha = 0.5F;
    m.exit_numbers = "s=,1,2,33,3,4,1,5,6,6,2";
    look(10000, gc::RtcwHint::kExit);
    in.time = 11000;
    look(11000, gc::RtcwHint::kNone);
  }
  void look(int32_t time, gc::RtcwHint at) {
    ps.cursor_hint = int32_t(at);
    hud::rtcw_hud_watch(ps, time, m);
  }
  hud::RtcwHudOps ops(int32_t time) {
    in.player = &ps, in.memory = &m, in.words = &words, in.time = time;
    hud::RtcwHudOps out;
    hud::rtcw_hud_exit(in, out);
    return out;
  }
};

const RtcwHudOp* line(const hud::RtcwHudOps& ops, const std::string& text) {
  const auto it = std::find_if(ops.begin(), ops.end(), [&](const RtcwHudOp& op) {
    return op.kind == Kind::line && op.text == text;
  });
  return it == ops.end() ? nullptr : &*it;
}
bool near(float a, float b) { return std::abs(a - b) < 0.001F; }

}  // namespace

TEST(rtcw_words_by_name_place_and_item) {
  const hud::RtcwWords w = hud::read_rtcw_words(numbered_texts(), "\"---\" \"---\" \"Loot\"");
  struct Case {
    const char *name, *want;
  };
  const Case cases[] = {{"end_time", "text 0"},
                        {"missionfail0", "text 5"},
                        {"secretarea", "text 6"},
                        {"gamesaved", "text 10"},
                        {"missionfail1", "text 11"},
                        {"missionfail16", "text 26"},
                        {"end_title", "text 27"},
                        {"dynamitetimer", "text 35"},
                        {"seconds", "text 37"},
                        {"or", "text 48"},
                        {"missionfail17", "missionfail17"},
                        {"missionfail01", "missionfail01"},
                        {"Hello there", "Hello there"}};
  for (const Case& c : cases) CHECK(hud::rtcw_words_for(w, c.name) == c.want);
  CHECK(hud::rtcw_words_for({}, "end_time") == "end_time");
  CHECK(hud::rtcw_item_words(w, 2) == "Loot");
  CHECK(hud::rtcw_item_words(w, 1) == gc::rtcw_sp_items()[1].pickup_name);
  CHECK(hud::rtcw_item_words(w, 3) == gc::rtcw_sp_items()[3].pickup_name);
  CHECK(hud::rtcw_item_words(w, -1).empty());
}

TEST(rtcw_exit_numbers_are_read_or_refused) {
  hud::RtcwExitNumbers n;
  CHECK(hud::rtcw_exit_numbers("s=,0,12,5,1,2,3,4,5,6,7", n));
  CHECK(n.clock[1] == 12 && n.clock[2] == 5);
  CHECK(n.objectives.have == 1 && n.objectives.all == 2);
  CHECK(n.treasure.have == 5 && n.treasure.all == 6);
  CHECK(n.attempts == 7);
  CHECK(!hud::rtcw_exit_numbers("s=,0,12,5", n));
  CHECK(!hud::rtcw_exit_numbers("", n));
}

TEST(rtcw_exit_board_tells_the_level) {
  AtTheExit s;
  s.look(12000, gc::RtcwHint::kExit);
  const hud::RtcwHudOps ops = s.ops(12250);
  CHECK(line(ops, "01:02:33") != nullptr);
  CHECK(line(ops, "6/6") != nullptr);
  const RtcwHudOp* met = line(ops, "text 1:");
  CHECK(met != nullptr && met->tint.r == 1 && met->tint.g == 0);  // one is missing: red
  const RtcwHudOp* secrets = line(ops, "text 2:");
  CHECK(secrets != nullptr && secrets->tint.g == 1);
  const RtcwHudOp* treasure = line(ops, "text 3:");
  CHECK(treasure != nullptr && near(treasure->tint.r, 0.62F));  // all of it: gold
  const RtcwHudOp* title = line(ops, "text 27");
  const RtcwHudOp* last = line(ops, "text 28");
  CHECK(title != nullptr && near(title->tint.a, 0.5F));
  CHECK(last != nullptr && near(last->tint.a, 0.25F));
  CHECK(ops[0].kind == Kind::fill && near(ops[0].tint.a, 0.3F));
}

TEST(rtcw_exit_board_comes_up_and_leaves) {
  AtTheExit s;
  s.look(12000, gc::RtcwHint::kNoExit);
  CHECK(near(line(s.ops(12000 + 125), "text 27")->tint.a, 0.25F));
  for (int32_t t = 12050; t <= 13000; t += 50) s.look(t, gc::RtcwHint::kNoExit);
  CHECK(s.m.exit_since == 12000);  // still the same look
  const hud::RtcwHudOps ops = s.ops(13000);
  CHECK(near(line(ops, "text 27")->tint.a, 0.5F));
  CHECK(line(ops, "text 29") != nullptr);  // shut
  CHECK(line(ops, "text 28") == nullptr);
  CHECK(near(line(s.ops(13400), "text 27")->tint.a, 0.25F));
  CHECK(s.ops(13500).empty());
  s.in.paused = true;
  CHECK(s.ops(13000).empty());
}

TEST(rtcw_exit_board_needs_its_numbers_and_the_exit_near) {
  AtTheExit s;
  s.look(12000, gc::RtcwHint::kExitFar);
  CHECK(s.ops(12250).empty());
  s.look(12300, gc::RtcwHint::kExit);
  CHECK(!s.ops(12600).empty());
  s.m.exit_numbers.clear();
  CHECK(s.ops(12600).empty());
}
