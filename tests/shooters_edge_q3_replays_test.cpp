// QUAKE III ARENA'S ACTION REPLAYS: a short match written as one player's own recording. Ann (0,
// whose recording it is) throws Bo (3) up with a rocket and kills him in the air with the next;
// later she kills four in nine seconds, each told by the game's own notices. Both moments are found
// and the replay opens before the shot that threw him; Bo's kill of somebody is not hers, and is
// not shown in her recording.
//
// ge:summary Quake III Arena's action replays: an air gib from the launching shot, a hot streak
// ge:keywords test action-replay q3 dm_68 air-gib launch streak watched
// ge:skill shooter replay testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/match_highlights.hpp"
#include "shooters_edge/client/demo_highlights.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/client/q3_demo_play.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/net/q3_server_message.hpp"
#include "shooters_edge_replay_watch.hpp"

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
using replay_watch::of_kind;

namespace {

// Twenty snapshots a second; the times are snapshots.
constexpr int kFired = 190, kThrown = 200, kGibbed = 220, kEnd = 800;
struct Told {
  int at, victim, killer;
};
constexpr Told kTold[] = {{kGibbed, 3, 0}, {360, 5, 0}, {420, 3, 0},
                          {480, 5, 0},     {540, 3, 0}, {680, 5, 3}};

const std::vector<uint8_t>& match_bytes() {
  static const std::vector<uint8_t> bytes = [] {
    std::vector<uint8_t> file, buffer(ge::gen3::kMaxMessage);
    cn::Q3GameState game;
    game.strings[cn::kQ3CsServerInfo] = "\\mapname\\q3dm6";
    game.strings[cn::kQ3CsSystemInfo] = "\\sv_serverid\\80";
    game.strings[size_t(cl::kQ3CsPlayers) + 0] = "n\\Ann\\t\\0\\model\\sarge";
    game.strings[size_t(cl::kQ3CsPlayers) + 3] = "n\\Bo\\t\\0\\model\\visor/blue";
    int32_t sequence = 20;
    {
      ge::gen3::BitWriter w{buffer};
      w.write_long(0);
      cn::q3_write_game_state(w, game);
      w.write_byte(ge::gen3::kSvcEnd);
      cl::q3_demo_append(file, sequence++, {buffer.data(), w.size()});
    }
    for (int k = 0; k < kEnd; k++, sequence++) {
      cn::Q3PlayerState me = {};
      me.view_height = 26;
      me.origin[0] = -300;
      me.origin[2] = 24;
      me.stats[gc::kQ3StatHealth] = 100;
      me.weapon = gc::kQ3RocketLauncher;
      const float up = float(k - kThrown) * 0.05f;
      const bool thrown = k >= kThrown && k <= kGibbed;
      std::vector<cn::Q3EntityState> entities;
      for (const int c : {3, 5}) {
        cn::Q3EntityState e = {};
        e.number = e.client = c;
        e.type = gc::kQ3KindPlayer;
        e.weapon = gc::kQ3Machinegun;
        e.pos.base[0] = 300;
        e.pos.base[1] = c == 5 ? 600.0f : 0.0f;
        e.pos.base[2] = 24 + (c == 3 && thrown ? 620 * up - 400 * up * up : 0);
        for (const Told& t : kTold)
          if (t.victim == c && k >= t.at && k < t.at + 30) e.flags |= gc::kQ3EfDead;
        entities.push_back(e);
      }
      const auto rocket = [&](int number, int from, int to, float z) {
        if (k < from || k >= to) return;
        const float u = float(k - from) / float(to - from);
        cn::Q3EntityState r = {};
        r.number = number;
        r.type = gc::kQ3KindMissile;
        r.weapon = gc::kQ3RocketLauncher;
        r.pos.base[0] = -280 + 580 * u;
        r.pos.base[2] = 40 + (z - 40) * u;
        entities.push_back(r);
      };
      rocket(90, kFired, kThrown, 10);
      rocket(91, kGibbed - 9, kGibbed, 230);
      for (size_t i = 0; i < std::size(kTold); i++) {
        const Told& t = kTold[i];
        if (k < t.at || k > t.at + 5) continue;  // an event's entity is sent for a while
        cn::Q3EntityState notice = {};
        notice.number = 200 + int(i);
        notice.type = int32_t(gc::kQ3KindEvents) + int32_t(gc::kQ3EvObituary);
        notice.other_entity = t.victim;
        notice.other_entity2 = t.killer;
        notice.event_parm = gc::kQ3MeansRocket;
        entities.push_back(notice);
      }
      ge::gen3::BitWriter w{buffer};
      w.write_long(0);
      cn::Q3SnapshotOut to{5000 + k * 50, 0, {}, &me, entities};
      cn::q3_write_snapshot(w, to, nullptr, 0, game.baselines);
      w.write_byte(ge::gen3::kSvcEnd);
      cl::q3_demo_append(file, sequence, {buffer.data(), w.size()});
    }
    cl::q3_demo_end(file);
    return file;
  }();
  return bytes;
}

}  // namespace

TEST(her_air_gib_is_shown_from_before_the_shot_that_threw_him_and_the_match_goes_on) {
  replay_watch::Watched w(match_bytes(), -1);
  CHECK(w.to_replay());
  if (!w.on()) return;
  CHECK_MSG(of_kind(w.moment(), "air-kill") && w.moment().subject == 0, w.moment().text);
  const double left = w.p.replays.view.back_to_s, fired = kFired * 0.05;
  CHECK_MSG(std::fabs(w.moment().from_s - (fired - ge::shooter::kStoryLeadS)) < 0.15,
            "opens at " + std::to_string(w.moment().from_s));
  CHECK(w.t.timeline.t < fired && left > kGibbed * 0.05);
  while (w.on() && !w.ended) w.step();
  CHECK_MSG(std::fabs(w.t.timeline.t - left) < 0.11,
            "left at " + std::to_string(left) + ", back at " + std::to_string(w.t.timeline.t));
  CHECK(w.to_replay() && of_kind(w.moment(), "streak"));
  while (w.on() && !w.ended) w.step();
  CHECK(!w.to_replay());  // the last kill is Bo's
}
