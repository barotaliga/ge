// QUAKE II'S ACTION REPLAYS: a short match written as its multiview recording. Alpha (0) throws
// Bravo (1) up with a rocket and kills him in the air with the next; later he kills four in nine
// seconds. Both moments are found, the replay opens before the shot that threw him, through Alpha's
// own view, and the picture and the camera come back to where they were.
//
// ge:summary Quake II's action replays: an air gib from the launching shot and a hot streak
// ge:keywords test action-replay q2 mvd2 air-gib launch streak watched
// ge:skill shooter replay testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/match_highlights.hpp"
#include "shooters_edge/games/q2/server/q2_mvd2.hpp"
#include "shooters_edge_replay_watch.hpp"

namespace sv = shooters_edge::server;
using replay_watch::of_kind;

namespace {

// Ten frames a second; the times are frames.
constexpr int kFired = 95, kThrown = 100, kGibbed = 110, kEnd = 420;
constexpr int kKills[] = {kGibbed, 180, 210, 240, 270};
constexpr int kVictims[] = {1, 2, 1, 2, 1};

sv::Mvd2Frame match_at(int k) {
  sv::Mvd2Frame f;
  f.players.assign(4, sv::Mvd2Player{});
  f.entities.assign(sv::kQ2Entities, sv::Q2EntityState{});
  const float up = static_cast<float>(k - kThrown) * 0.1f;
  const bool thrown = k >= kThrown && k <= kGibbed;
  const float height = thrown ? 620 * up - 400 * up * up : 0;
  int frags = 0;
  for (const int at : kKills) frags += k >= at ? 1 : 0;
  for (int c = 0; c < 3; c++) {
    bool dead = false;
    for (int i = 0; i < 5; i++)
      dead = dead || (kVictims[i] == c && k >= kKills[i] && k < kKills[i] + 15);
    sv::Mvd2Player& p = f.players[static_cast<size_t>(c)];
    p.in = true;
    p.s.origin[0] = static_cast<int16_t>((c == 0 ? -300 : 300) * 8);
    p.s.origin[1] = static_cast<int16_t>((c == 2 ? 600 : 0) * 8);
    p.s.origin[2] = static_cast<int16_t>((24 + (c == 1 ? height : 0)) * 8);
    p.s.gun_index = 4;  // the rocket launcher's view model
    p.s.fov = 90;
    p.s.stats[1] = static_cast<int16_t>(dead ? -60 : 100);
    p.s.stats[3] = 20;
    p.s.stats[14] = static_cast<int16_t>(c == 0 ? frags : 0);
    p.s.type = dead ? 3 : 0;
    sv::Q2EntityState& e = f.entities[static_cast<size_t>(c) + 1];
    e.present = true;
    e.model[0] = 255;
    e.solid = 31;
  }
  const auto rocket = [&](size_t entity, int from, int to, float z) {
    if (k < from || k >= to) return;
    const float u = static_cast<float>(k - from) / static_cast<float>(to - from);
    sv::Q2EntityState& r = f.entities[entity];
    r.present = true;
    r.model[0] = 3;
    r.origin[0] = static_cast<int16_t>((-280 + 580 * u) * 8);
    r.origin[2] = static_cast<int16_t>((40 + (z - 40) * u) * 8);
  };
  rocket(20, kFired, kThrown, 10);
  rocket(21, kGibbed - 5, kGibbed, 230);
  return f;
}

const std::vector<uint8_t>& match_bytes() {
  static const std::vector<uint8_t> bytes = [] {
    sv::Mvd2Level level;
    level.config_strings.assign(sv::kQ2ConfigStrings, "");
    level.config_strings[30] = "4";
    level.config_strings[33] = "maps/q2dm1.bsp";
    level.config_strings[35] = "models/objects/rocket/tris.md2";
    level.config_strings[36] = "models/weapons/v_rocket/tris.md2";
    level.config_strings[1312] = "Alpha\\male/grunt";
    level.config_strings[1313] = "Bravo\\female/athena";
    level.config_strings[1314] = "Charlie\\male/grunt";
    level.base = match_at(0);
    std::vector<sv::Mvd2Frame> frames;
    for (int k = 1; k < kEnd; k++) frames.push_back(match_at(k));
    return sv::mvd2_write(level, frames);
  }();
  return bytes;
}

}  // namespace

TEST(the_air_gib_is_shown_from_before_the_shot_that_threw_him_and_the_match_goes_on) {
  replay_watch::Watched w(match_bytes(), 1);
  CHECK(w.to_replay());
  if (!w.on()) return;
  CHECK_MSG(of_kind(w.moment(), "air-kill") && w.moment().subject == 0, w.moment().text);
  const double left = w.p.replays.view.back_to_s;
  CHECK_MSG(std::fabs(w.moment().from_s - (kFired * 0.1 - ge::shooter::kStoryLeadS)) < 0.25,
            "opens at " + std::to_string(w.moment().from_s));
  CHECK(w.t.timeline.t < kFired * 0.1 && left > kGibbed * 0.1);
  while (w.on() && !w.ended) {
    CHECK(w.t.demo.state.player == 0);
    w.step();
  }
  CHECK_MSG(std::fabs(w.t.timeline.t - left) < 0.21,
            "left at " + std::to_string(left) + ", back at " + std::to_string(w.t.timeline.t));
  CHECK(w.t.demo.track == 1 && w.t.demo.state.player == 1);
  CHECK(w.to_replay() && of_kind(w.moment(), "streak"));
}
