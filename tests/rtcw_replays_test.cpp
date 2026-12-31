// RETURN TO CASTLE WOLFENSTEIN'S ACTION REPLAYS, from recordings a small stage writes: soldiers are
// put on it, missiles sent across it and deaths told on it as the game's own notices, one scene a
// test, always through the eyes of Lena (slot 0). A man blown apart in the air is shown from before
// the shot that threw him; her four quick kills, watched through her own eyes, are found but not
// shown again, and a kill of somebody else's is not shown at all.
//
// ge:summary Return to Castle Wolfenstein's action replays: an air gib, a streak seen
// ge:keywords test rtcw action-replay air-gib launch streak watched panzerfaust moment-word stage
// ge:skill shooter replay testing
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "rtcw_tape.hpp"
#include "shooter/match_highlights.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_moments.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge_replay_watch.hpp"

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
using ge::shooter::Launch;

namespace {

constexpr int kFlies = 3;  // a missile's entity type
constexpr float kPull = 800;

// What one recording shows. Everything is asked for in seconds and stands until `play` has run.
class Stage {
 public:
  Stage() {
    tape_.now.player.weapon = gc::kRtcwMpWeaponPanzerfaust;
    tape_.now.player.origin[0] = -300;
    tape_.now.player.origin[2] = kFloor;
    enlist(0, "Lena", 1);
  }

  void enlist(int slot, std::string_view name, int side) {
    tape_.game.strings[size_t(gc::rtcw_mp_text(544)) + size_t(slot)] =
        "n\\" + std::string(name) + "\\t\\" + std::to_string(side);
    if (slot == 0) return;
    cn::RtcwEntityState body;
    body.number = body.client = slot;
    body.type = gc::kRtcwTypePlayer;
    body.weapon = gc::kRtcwMpWeaponMp40;
    body.pos.base[0] = 300;
    body.pos.base[1] = float(slot) * 150;
    men_.push_back({.body = body});
  }

  // Lena's rocket, there in `takes` seconds at the height `up` in front of `slot`.
  void rocket(int slot, float up, double takes) {
    flights_.push_back({.to = slot, .up = up, .began = now_, .takes = takes});
  }
  void throw_up(int slot, float speed) { man(slot).climb = speed; }

  void dies(int slot, int by, bool torn = false) {
    Man& m = man(slot);
    m.risen = now_ + 1.5;
    if (torn) {
      constexpr int kBlownApart = 90;
      m.body.events[0] = gc::rtcw_mp_event(kBlownApart);
      m.body.event_sequence = 1;
    }
    notices_.push_back({.victim = slot, .killer = by, .until = now_ + 0.3});
  }

  // The scene runs for `seconds`.
  void play(double seconds) {
    if (!rolling_) tape_.begin();
    rolling_ = true;
    for (const double end = now_ + seconds; now_ < end - kTick / 2; now_ += kTick) {
      tape_.now.entities.clear();
      for (Man& m : men_) stand(m);
      for (const Flight& f : flights_) fly(f);
      for (size_t n = 0; n < notices_.size(); ++n) tell(notices_[n], int(n));
      tape_.tick();
    }
  }
  const std::vector<uint8_t>& cut() {
    cl::rtcw_demo_end(tape_.file);
    return tape_.file;
  }

 private:
  static constexpr double kTick = 0.05;
  static constexpr float kFloor = 24;
  struct Man {
    cn::RtcwEntityState body;
    float climb = 0, height = 0;
    double risen = 0;
  };
  struct Flight {
    int to;
    float up;
    double began, takes;
  };
  struct Notice {
    int victim, killer;
    double until;
  };

  Man& man(int slot) {
    for (Man& m : men_)
      if (m.body.number == slot) return m;
    return men_.front();
  }

  void stand(Man& m) {
    m.height += m.climb * float(kTick);
    m.climb = m.height > 0 ? m.climb - kPull * float(kTick) : 0;
    if (m.height < 0) m.height = 0;
    m.body.pos.base[2] = kFloor + m.height;
    m.body.flags = now_ < m.risen ? gc::kRtcwFlagDead : 0;
    tape_.now.entities.push_back(m.body);
  }
  void fly(const Flight& f) {
    const double gone = (now_ - f.began) / f.takes;
    if (gone >= 1) return;
    const cn::RtcwEntityState& target = man(f.to).body;
    cn::RtcwEntityState shot;
    shot.number = 100 + int(&f - flights_.data());
    shot.type = kFlies;
    shot.weapon = gc::kRtcwMpWeaponPanzerfaust;
    for (int axis = 0; axis < 3; ++axis) {
      const float from = tape_.now.player.origin[axis];
      const float to = axis == 2 ? f.up : target.pos.base[axis];
      shot.pos.base[axis] = from + (to - from) * float(gone);
    }
    tape_.now.entities.push_back(shot);
  }
  void tell(const Notice& n, int place) {
    constexpr int kAtAPlace = 40, kDied = 86;
    if (now_ >= n.until) return;
    cn::RtcwEntityState word;
    word.number = 300 + place;
    word.type = kAtAPlace + gc::rtcw_mp_event(kDied);
    word.event_parm = gc::kRtcwDeathRocketSplash;
    word.other_entity = n.victim;
    word.other_entity2 = n.killer;
    tape_.now.entities.push_back(word);
  }

  rtcw_tape::Tape<cn::RtcwMpRecords> tape_{60};
  std::vector<Man> men_;
  std::vector<Flight> flights_;
  std::vector<Notice> notices_;
  double now_ = 0;
  bool rolling_ = false;
};

bool about(double a, double b) { return a > b - 0.15 && a < b + 0.15; }

}  // namespace

TEST(a_man_blown_apart_in_the_air_replays_from_before_the_shot_that_threw_him) {
  Stage stage;
  stage.enlist(2, "Otto", 2);
  stage.play(8);
  stage.rocket(2, 10, 0.5);
  stage.play(0.5);
  stage.throw_up(2, 600);
  stage.play(0.5);
  stage.rocket(2, 230, 0.4);
  stage.play(0.4);
  stage.dies(2, 0, true);
  stage.play(14);

  replay_watch::Watched seen(stage.cut(), -1);
  CHECK(seen.to_replay());
  if (!seen.on()) return;
  const ge::replay::Highlight gib = seen.moment();
  CHECK_MSG(gib.text.starts_with("air gib: Otto, thrown up"), gib.text);
  CHECK(gib.subject == 0 && about(gib.at_s, 9.4));
  CHECK_MSG(about(gib.from_s, 8 - ge::shooter::kStoryLeadS), std::to_string(gib.from_s));
  const double stopped = seen.p.replays.view.back_to_s;
  while (seen.on() && !seen.ended) seen.step();
  CHECK_MSG(about(seen.t.timeline.t, stopped), std::to_string(seen.t.timeline.t));
}

TEST(quick_kills_watched_through_her_eyes_do_not_replay_and_every_kill_counts) {
  Stage stage;
  for (const auto& [slot, name] : {std::pair{2, "Otto"}, {4, "Emil"}, {6, "Karl"}})
    stage.enlist(slot, name, 2);
  stage.play(6);
  for (const int slot : {4, 6, 2, 4}) {
    stage.dies(slot, 0);
    stage.play(3);
  }
  stage.play(12);
  stage.dies(6, 2);  // his own side's man
  stage.play(12);

  replay_watch::Watched seen(stage.cut(), -1);
  CHECK(!seen.to_replay());
  CHECK(seen.ended);
  const auto& found = seen.p.replays.moments;  // still found, for the replay key
  const auto hers = std::ranges::count_if(found, [](const ge::replay::Highlight& h) {
    return h.subject == 0 && replay_watch::of_kind(h, "streak");
  });
  CHECK_MSG(hers == 1, std::to_string(hers));
  const auto& frags = seen.t.demo.state.frags;
  CHECK_MSG(frags[0] == 4 && frags[2] == -1,
            std::to_string(frags[0]) + " and " + std::to_string(frags[2]));
}

TEST(a_death_and_a_missile_are_told_by_what_they_are_also_with_another_games_weapons) {
  const auto word = [](int32_t cause, const gc::RtcwWorn* worn = nullptr) {
    return std::string_view(cl::rtcw_moment_word(cause, worn));
  };
  CHECK(word(gc::kRtcwDeathRocketSplash) == "rl" && word(gc::kRtcwDeathGrenadeSplash) == "gl");
  CHECK(word(gc::kRtcwDeathMp40) == "gun" && word(gc::kRtcwDeathDynamiteSplash) == "gun");
  CHECK(word(gc::kRtcwMpDeathFalling) == "world" && word(gc::kRtcwDeathUnknown) == "world");
  cn::RtcwEntityState e;
  e.type = kFlies;
  e.weapon = gc::kRtcwMpWeaponPanzerfaust;
  CHECK(cl::rtcw_moment_shot(e, nullptr) == Launch::rocket);
  e.type = 0;  // burst
  CHECK(cl::rtcw_moment_shot(e, nullptr) == Launch::none);
  for (const char* id : {"q1", "q2", "q3"}) {
    const gc::RtcwWorn* worn = gc::rtcw_worn(id, gc::RtcwRelease::kMulti);
    if (worn == nullptr) continue;  // a build without that game
    CHECK_MSG(word(gc::rtcw_mp_weapon(gc::kRtcwMpWeaponPanzerfaust).death, worn) == "rl", id);
    e.type = kFlies;
    e.damage_flags = gc::kRtcwWornMissile;
    CHECK(cl::rtcw_moment_shot(e, worn) == Launch::rocket);
    const bool slug = word(gc::rtcw_mp_weapon(gc::kRtcwMpWeaponMauser).death, worn) == "rg";
    CHECK_MSG(slug == (std::string_view(id) != "q1"), id);
  }
}
