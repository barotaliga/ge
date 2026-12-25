// THE MATCH SCAN AND ITS MOMENTS (genres/shooter/match_scan.hpp, match_highlights.hpp) over short
// matches flown here: a player thrown up by a rocket and killed in the air by the next has his
// story begin at the shot that threw him, through a second blast in the air as well; one who jumped
// by himself has it at the ground he left; a hot streak is kills close together and nothing else;
// a kill comes out of the scan while the match is still being played, the same one the finished
// match gives; a game that tells its deaths has the places and the launch read for it; and
// autotrack goes to the hot player.
//
// ge:summary Tests: launches walked back to the shot, hot streaks, kills settled as they come,
// ge:summary told deaths, autotrack pulled by the moments
// ge:keywords test match-scan launched air-gib juggle hot-streak story since beats tell live
// ge:keywords autotrack moment
// ge:skill shooter replay testing
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/highlights.hpp"
#include "shooter/autotrack.hpp"
#include "shooter/match_highlights.hpp"
#include "shooter/match_scan.hpp"

namespace sh = ge::shooter;
namespace gr = ge::replay;

namespace {

constexpr double kStep = 1.0 / 72;

// A match of three on a flat floor: the players fly as gravity takes them, a rocket flies straight
// and throws whoever it is aimed at.
struct Flown {
  struct Rocket {
    double fired, lands;
    int shooter, target;
    float up;     // the speed it throws him up at, units/s
    float along;  // and along x
    bool kills;
  };
  struct Hop {
    double at;
    int who;
  };
  std::vector<Rocket> rockets;
  std::vector<Hop> hops;
  bool told = false;
  bool gib = true;

  sh::MatchScan scan;
  std::array<sh::Vec3f, 3> at{sh::Vec3f{0, 0, 24}, {600, 0, 24}, {600, 800, 24}};
  std::array<sh::Vec3f, 3> v{};
  std::array<double, 3> dead_until{-1, -1, -1};
  std::array<int32_t, sh::kMatchSlots> frags{};
  double t = 0;

  Flown() { scan.level(frags); }

  void run(double to) {
    for (; t < to; t += kStep) {
      sh::MatchFrame f;
      f.t = t;
      f.players = 3;
      f.entities = 100;
      for (const Hop& h : hops)
        if (h.at > t - kStep && h.at <= t) v[static_cast<size_t>(h.who)].z = 330;
      std::vector<sh::ToldDeath> deaths;
      for (size_t i = 0; i < rockets.size(); i++) {
        const Rocket& r = rockets[i];
        const size_t who = static_cast<size_t>(r.target);
        const auto part = static_cast<float>((t - r.fired) / (r.lands - r.fired));
        const sh::Vec3f from = at[static_cast<size_t>(r.shooter)];
        if (t >= r.fired && t < r.lands)
          f.shots.push_back(
              {static_cast<int>(40 + i), from + (at[who] - from) * part, true, false});
        if (r.lands <= t - kStep || r.lands > t) continue;
        v[who] = v[who] + sh::Vec3f{r.along, 0, r.up};
        if (!r.kills) continue;
        dead_until[who] = t + 1;
        frags[static_cast<size_t>(r.shooter)]++;
        deaths.push_back({.victim = r.target,
                          .killer = r.shooter,
                          .what = "rl",
                          .launch = sh::Launch::rocket,
                          .at = at[who]});
      }
      for (size_t k = 0; k < 3; k++) {
        const bool dead = t < dead_until[k];
        sh::MatchPlayer& p = f.player[k];
        p.present = true;
        p.dead = dead;
        p.gib = dead && gib;
        p.origin = at[k];
        // As a recording keeps it, in eighths.
        for (int a = 0; a < 3; a++) p.origin[a] = std::round(p.origin[a] * 8) / 8;
        p.active = 32;
        p.launch = sh::Launch::rocket;
        if (dead) continue;
        at[k] = at[k] + v[k] * static_cast<float>(kStep);
        v[k].z -= static_cast<float>(800 * kStep);
        if (at[k].z <= 24) {
          at[k].z = 24;
          v[k] = {};
        }
      }
      f.frags = frags;
      if (told)
        for (const sh::ToldDeath& d : deaths) scan.tell(d);
      scan.frame(f, !told);
    }
  }
};

bool near(double a, double b, double tol = 0.06) { return std::fabs(a - b) <= tol; }

std::string who(int slot) { return "p" + std::to_string(slot); }

gr::Highlights moments(const std::vector<sh::MatchKill>& kills, double length = 60) {
  return gr::finish_highlights(gr::run_highlight_rules<sh::MatchKill>(kills, sh::match_rules(who)),
                               sh::match_kinds(), length, {});
}

const gr::Highlight* of_kind(const gr::Highlights& h, const std::string& kind) {
  for (const gr::Highlight& x : h.list)
    if (std::find(x.kinds.begin(), x.kinds.end(), kind) != x.kinds.end()) return &x;
  return nullptr;
}

sh::MatchKill kill_at(double t, int killer, int victim) {
  sh::MatchKill k;
  k.t = t;
  k.killer = killer;
  k.victim = victim;
  return k;
}

}  // namespace

TEST(an_air_gib_begins_at_the_shot_that_threw_him_up) {
  Flown m;
  m.rockets = {{4.0, 4.5, 0, 1, 600, 0, false}, {5.0, 5.4, 0, 1, 0, 0, true}};
  m.run(8);
  m.scan.finish();
  CHECK(m.scan.kills.size() == 1);
  const sh::MatchKill& k = m.scan.kills[0];
  CHECK(k.airborne && k.gib && k.launched && k.launcher == 0);
  CHECK_MSG(
      near(k.launch_fired, 4.0) && near(k.launched_at, 4.5),
      "fired " + std::to_string(k.launch_fired) + ", landed " + std::to_string(k.launched_at));
  const gr::Highlights h = moments(m.scan.kills);
  const gr::Highlight* gib = of_kind(h, "air-kill");
  CHECK(gib != nullptr);
  CHECK(near(gib->from_s, 4.0 - sh::kStoryLeadS));  // a few seconds before the shot
  CHECK(gib->beats.size() == 2 && near(gib->beats[0], 4.5) && near(gib->beats[1], 5.4));
  CHECK(gib->text.find("air gib: p1, thrown up 0.9 s before") == 0);
  CHECK(gib->replay_worth > gib->track_worth);
}

TEST(a_juggled_player_is_followed_back_to_the_first_shot) {
  Flown m;
  m.rockets = {{4.0, 4.5, 2, 1, 600, 0, false},
               {4.9, 5.3, 0, 1, 500, 200, false},
               {5.7, 6.2, 0, 1, 0, 0, true}};
  m.run(9);
  m.scan.finish();
  const sh::MatchKill& k = m.scan.kills.at(0);
  CHECK(k.killer == 0 && k.launched && k.launcher == 2);
  CHECK(near(k.launch_fired, 4.0) && near(k.launched_at, 4.5));
}

TEST(one_who_jumped_by_himself_was_launched_by_nobody) {
  Flown m;
  m.hops = {{2.5, 1}, {3.45, 1}, {4.4, 1}};
  m.rockets = {{4.2, 4.62, 0, 1, 0, 0, true}};
  m.run(7);
  m.scan.finish();
  const sh::MatchKill& k = m.scan.kills.at(0);
  CHECK(k.airborne && !k.launched);
  CHECK_MSG(near(k.took_off, 4.4, 0.1), "took off at " + std::to_string(k.took_off));
}

TEST(a_kill_on_the_ground_is_no_air_kill) {
  Flown m;
  // Thrown up and landed again, two seconds before.
  m.rockets = {{2.0, 2.5, 0, 1, 500, 0, false}, {5.4, 6.0, 0, 1, 0, 0, true}};
  m.run(8);
  m.scan.finish();
  const sh::MatchKill& k = m.scan.kills.at(0);
  CHECK(!k.airborne && !k.launched);
  CHECK(of_kind(moments(m.scan.kills), "air-kill") == nullptr);
}

TEST(a_kill_is_known_while_the_match_goes_on_and_is_the_finished_scans) {
  Flown live, whole;
  live.rockets = whole.rockets = {{4.0, 4.5, 0, 1, 600, 0, false}, {5.0, 5.4, 0, 1, 0, 0, true}};
  live.run(5.9);
  CHECK(live.scan.kills.empty());  // a frag may still come for it
  live.run(5.4 + sh::kKillMatchS + 0.1);
  CHECK(live.scan.kills.size() == 1);
  whole.run(9);
  whole.scan.finish();
  const sh::MatchKill &a = live.scan.kills[0], &b = whole.scan.kills[0];
  CHECK(a.t == b.t && a.killer == b.killer && a.launched_at == b.launched_at &&
        a.launch_fired == b.launch_fired && a.rocket_flight == b.rocket_flight);
}

TEST(a_told_death_has_its_launch_read_off_the_frames) {
  Flown m;
  m.told = true;
  m.rockets = {{4.0, 4.5, 0, 1, 600, 0, false}, {5.0, 5.4, 2, 1, 0, 0, true}};
  m.run(8);
  m.scan.finish();
  CHECK(m.scan.kills.size() == 1 && m.scan.deaths == 1 && m.scan.unmatched == 0);
  const sh::MatchKill& k = m.scan.kills[0];
  CHECK(k.killer == 2 && std::string(k.told) == "rl" && k.launch == sh::Launch::rocket);
  CHECK(k.airborne && k.gib && k.launched && k.launcher == 0 && k.rocket_flight > 0);
}

TEST(a_streak_is_hot_or_it_is_none) {
  // Ten kills, one a minute: nothing.
  std::vector<sh::MatchKill> slow;
  slow.reserve(10);
  for (int i = 0; i < 10; i++) slow.push_back(kill_at(60.0 * i + 5, 0, 1));
  CHECK(moments(slow, 700).list.empty());
  // Four with a few seconds between, a fifth too late.
  const gr::Highlights h = moments({kill_at(10, 0, 1), kill_at(14, 0, 2), kill_at(19.5, 0, 1),
                                    kill_at(24, 0, 2), kill_at(31, 0, 1)});
  CHECK(h.list.size() == 1);
  const gr::Highlight& s = h.list[0];
  CHECK(s.kind == "streak" && s.beats.size() == 4 && s.since_s == 10 && s.at_s == 24);
  CHECK(s.until_s == 24 + sh::kHotGapS);  // it may still grow
  CHECK(s.track_worth > s.replay_worth);
  CHECK(s.text == "4 kills in 14 s");
  // His own death ends it.
  CHECK(moments({kill_at(10, 0, 1), kill_at(12, 0, 2), kill_at(13, 1, 0), kill_at(15, 0, 1)})
            .list.empty());
  // A teammate's death is no kill.
  std::vector<sh::MatchKill> mates{kill_at(10, 0, 1), kill_at(12, 0, 2), kill_at(14, 0, 1)};
  mates[1].mate = true;
  CHECK(moments(mates).list.empty());
}

TEST(autotrack_goes_to_the_hot_player) {
  const std::vector<sh::MatchKill> kills{kill_at(10, 1, 2), kill_at(13, 1, 2), kill_at(16, 1, 2)};
  const gr::Highlights h = moments(kills);
  std::array<sh::TrackPlayer, sh::kMatchSlots> now{};
  for (size_t k = 0; k < 3; k++) now[k] = {.playing = true, .alive = true, .team = "", .kit = 0};
  now[0].kit = 700;  // the best armed, whom the camera starts on
  const auto plan = [&](bool with) {
    sh::AutotrackPlanner p(
        {}, kills,
        with ? std::span<const gr::Highlight>(h.list) : std::span<const gr::Highlight>());
    for (int k = 0; k < 40; k++) p.sample(k * 0.5, now);
    return p.finish(20);
  };
  const sh::AutotrackPlan pulled = plan(true), alone = plan(false);
  CHECK(sh::autotrack_at(pulled, 1) == 0);
  // There before his first kill, and before the kills alone would have it there.
  CHECK(sh::autotrack_at(pulled, 9.9) == 1);
  CHECK(sh::autotrack_at(alone, 9.9) == 0);
}
