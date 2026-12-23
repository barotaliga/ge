// THE BOT'S SENSES AND AIM (kits/shooterbots/senses.hpp, aim.hpp, bot.hpp) on the server's
// arena: a client is sent the other players and the brush entities, never itself; sight needs the
// view's cone and a clear line (the shut door hides the east room; a water's surface hides what is
// under it from the air, and the air from under it); a sound is heard within its reach; the axes
// turned under another view keep the wish in the world; and on a watched run the seer sees the
// runner nearly whenever a line joins them (a late view loses it from its cone), aims better the
// better its skill (perfect, expert, average, novice by the median error over three runs: one run's
// path can keep a better hand out of sight), reacts as late as its hands, keeps running its route
// while it looks, looks at a spot it is set to watch while nobody is in sight, and replays to the
// bit (tests/golden/shooterbots_senses.txt, GE_GOLDEN_WRITE=1 rewrites it; the PR says why).
//
// ge:summary Tests: what a client is sent, sight in a cone by trace, hearing, aim by skill, bits
// ge:keywords test senses client-view sight cone trace hearing aim skill turn_axes duel reaction
// ge:keywords golden
// ge:skill shooter bots testing
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "bot/runs/duel_run.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "shooter/hull.hpp"
#include "shooter/server.hpp"
#include "shooter_loop_bench.hpp"
#include "shooterbots/aim.hpp"

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
namespace pr = shooters_edge::bots;

namespace {

constexpr const char* kGolden = "tests/golden/shooterbots_senses.txt";

bool env_set(const char* name) {
  const char* v = std::getenv(name);
  return v != nullptr && v[0] != '\0' && v[0] != '0';
}

float median(std::vector<float> v) {
  if (v.empty()) return -1;
  std::sort(v.begin(), v.end());
  return v[v.size() / 2];
}

uint64_t fold(uint64_t h, sh::Vec3f v) {
  for (int i = 0; i < 3; i++) {
    const float f = v[i];
    uint32_t b;
    std::memcpy(&b, &f, 4);
    h = (h ^ b) * 1099511628211ull;
  }
  return h;
}

}  // namespace

TEST(a_client_is_sent_the_other_players_and_the_movers_never_itself) {
  pr::Duel d;
  CHECK(pr::make_duel(d, sb::AimSkill::perfect));
  pr::run_duel(d, 2);
  sb::ClientView v;
  const int me = d.seer_slot + 1, him = d.runner_slot + 1;
  sb::client_view(d.host.sv, me, v);
  bool runner = false, door = false, plat = false, self = false;
  for (const sb::ViewEntity& e : v.entities) {
    runner |= e.ent == him;
    door |= e.ent == d.host.rules.door;
    plat |= e.ent == d.host.rules.plat;
    self |= e.ent == me;
  }
  CHECK_MSG(runner, "the other player was not sent: read client_view's player rule");
  CHECK_MSG(door && plat, "the door or the plat was not sent");
  CHECK_MSG(!self, "a client was sent its own player");
}

TEST(sight_needs_the_cone_and_a_clear_line) {
  pr::Duel d;
  CHECK(pr::make_duel(d, sb::AimSkill::perfect));
  pr::run_duel(d, 2);
  const sh::Server& sv = d.host.sv;
  const sb::SenseSettings set;
  const int me = d.seer_slot + 1;
  const sh::Vec3f eye{-300, 0, 46};
  CHECK_MSG(sb::sees_player(sv, set, me, eye, {0, 0, 0}, {-100, 30, 24}),
            "a player ahead in the open was not seen");
  CHECK_MSG(!sb::sees_player(sv, set, me, eye, {0, 180, 0}, {-100, 30, 24}),
            "a player behind the view was seen");
  CHECK_MSG(!sb::sees_player(sv, set, me, eye, {0, 0, 0}, {400, 0, 24}),
            "a player behind the shut door was seen");
  CHECK_MSG(!sb::sees_player(sv, set, me, eye, {0, 0, 0}, {300, 300, 24}),
            "a player behind the dividing wall was seen");
}

TEST(a_water_surface_hides_the_other_side) {
  using ge::test::loop::box;
  ge::test::loop::Bench b;
  // A floor at z 0 with a pool of water x 200..600 down to z -320.
  sh::Brush water = box({200, -1024, -320}, {600, 1024, 0});
  water.contents = sh::kContentsWater;
  b.start({box({-1024, -1024, -64}, {200, 1024, 0}), box({600, -1024, -64}, {1024, 1024, 0}),
           box({-1024, -1024, -400}, {1024, 1024, -320}), water});
  const sb::SenseSettings set;
  const sh::Vec3f eye{0, 0, 46}, ahead{0, 0, 0};
  // Looking down into the pool past the bank's edge (the view pitched down 12 degrees).
  const sh::Vec3f down{12, 0, 0}, swimmer{400, 0, -60};
  CHECK_MSG(!sb::sees_player(b.sv, set, 1, eye, down, swimmer),
            "a swimmer under the water was seen from the air: read clear_line's contents rule");
  sb::SenseSettings glass = set;
  glass.water_opaque = false;
  CHECK_MSG(sb::sees_player(b.sv, glass, 1, eye, down, swimmer),
            "with the water clear, the swimmer under it was not seen: the line is not clear");
  // A swimmer with his head out is seen from the air; one under sees another under.
  CHECK_MSG(sb::sees_player(b.sv, set, 1, eye, ahead, {400, 0, -10}),
            "a swimmer with his head over the surface was not seen");
  const sh::Vec3f under{300, 0, -150};
  CHECK_MSG(sb::sees_player(b.sv, set, 1, under, ahead, {500, 0, -200}),
            "two swimmers in one pool did not see each other");
  // Just under the surface, looking up at a player on the bank.
  const sh::Vec3f shallow{250, 0, -20}, up{-24, 180, 0}, bank{100, 0, 24};
  CHECK_MSG(!sb::sees_player(b.sv, set, 1, shallow, up, bank),
            "a player in the air was seen from under the water");
  CHECK_MSG(sb::sees_player(b.sv, glass, 1, shallow, up, bank),
            "with the water clear, the player on the bank was not seen: the line is not clear");
}

TEST(a_sound_is_heard_within_its_reach) {
  pr::Duel d;
  CHECK(pr::make_duel(d, sb::AimSkill::perfect));
  pr::run_duel(d, 2);
  sh::Server& sv = d.host.sv;
  const int me = d.seer_slot + 1, him = d.runner_slot + 1;
  sv.sound_count = 0;
  sh::start_sound(sv, him, 1, "weapon/rocket_fire", 1, 1);
  sb::ClientView v;
  sb::client_view(sv, me, v);
  CHECK_MSG(v.sounds.size() == 1, "a shot in the same room was not sent");
  sb::Senses s;
  sb::sense(s, sv, v, me, {0, 0, 0}, sv.time);
  bool heard = false;
  for (const sb::Contact& c : s.contacts)
    if (c.ent == him && ge::ai::known(c.heard)) heard = true;
  CHECK_MSG(heard, "the shot was sent but not heard");
  sv.sound_count = 0;
  sh::start_sound(sv, him, 1, "weapon/rocket_fire", 1, 1000);  // reaches one unit
  sb::client_view(sv, me, v);
  CHECK_MSG(v.sounds.empty(), "a sound past its reach was sent");
  sv.sound_count = 0;
}

TEST(axes_turned_under_another_view_keep_the_wish_in_the_world) {
  int16_t f = 320, s = 0;
  sb::turn_axes(f, s, 0, 90);  // meant along +x, the view along +y: +x is the view's right
  CHECK_MSG(f == 0 && s == 320, "forward along +x pressed from a +y view is not a full right: " +
                                    std::to_string(f) + " " + std::to_string(s));
  f = 200;
  s = -100;
  sb::turn_axes(f, s, 30, 30);
  CHECK(f == 200 && s == -100);
}

TEST(the_seer_sees_aims_by_skill_and_keeps_its_route) {
  const sb::AimSkill order[4] = {sb::AimSkill::perfect, sb::AimSkill::expert, sb::AimSkill::average,
                                 sb::AimSkill::novice};
  // Each skill's aim error, the mean of its six runs' medians, and its reactions pooled: one run's
  // path can keep a better hand out of sight (a single seed does not order the skills; since the
  // runner rides the arena's plat, an average seer's two runs of six take him out of sight half the
  // time and three seeds did not either). A run counts once however long its line lasts: pooled by
  // frames, the novice's median fell under the average hand's over six runs and over twelve, though
  // his runs' mean was over a quarter worse over six, twelve and twenty-four.
  std::vector<float> reactions[4];
  float error[4] = {};
  int64_t seen[4] = {}, lines[4] = {};
  for (uint32_t seed = 1; seed <= 6; seed++) {
    for (const sb::AimSkill k : order) {
      pr::Duel d;
      CHECK(pr::make_duel(d, k, seed));
      const pr::DuelResult r = pr::run_duel(d, 2400);
      const std::string name = std::string(sb::aim_skill_name(k)) + " seed " + std::to_string(seed);
      CHECK_MSG(r.line_frames > 300, name + ": the two were rarely in sight of each other");
      const auto i = static_cast<size_t>(k);
      seen[i] += r.seen_frames;
      lines[i] += r.line_frames;
      error[i] += median(r.error_deg) / 6;
      reactions[i].insert(reactions[i].end(), r.reaction_s.begin(), r.reaction_s.end());
      if (env_set("GE_DUEL_PRINT"))
        std::printf("%s: median error %.2f, reactions %zu (median %.3f), seen %lld of %lld\n",
                    name.c_str(), median(r.error_deg), r.reaction_s.size(), median(r.reaction_s),
                    static_cast<long long>(r.seen_frames), static_cast<long long>(r.line_frames));
      if (env_set("GE_DUEL_PRINT"))
        std::printf("  hand: strokes %lld lifts %lld lifted %.2f s; aiming %lld holding %lld\n",
                    static_cast<long long>(d.seer.hand.stats.strokes),
                    static_cast<long long>(d.seer.hand.stats.lifts), d.seer.hand.stats.lifted_s,
                    static_cast<long long>(r.bot.aiming), static_cast<long long>(r.bot.holding));
      CHECK_MSG(d.seer.pilot.arrivals >= 3,
                name + " reached " + std::to_string(d.seer.pilot.arrivals) +
                    " goals while looking: read turn_axes in kits/shooterbots/aim.cpp");
    }
  }
  float last = -1;
  for (const sb::AimSkill k : order) {
    const auto i = static_cast<size_t>(k);
    const std::string name = sb::aim_skill_name(k);
    // Behind the view it is not seen until it comes into the cone; a late view loses it too.
    const int64_t share = k == sb::AimSkill::perfect ? 8 : 5;
    CHECK_MSG(seen[i] * 10 >= lines[i] * share,
              name + " saw the runner on " + std::to_string(seen[i]) + " of " +
                  std::to_string(lines[i]) + " frames a line joined them");
    const float m = error[i];
    CHECK_MSG(m > last, name + "'s aim error " + std::to_string(m) +
                            " is not worse than the better skill's " + std::to_string(last));
    last = m;
    // A sighting timed (he came back into sight, the view off him) waited a reaction drawn for
    // it: never quicker than a hand.
    if (k != sb::AimSkill::perfect) {
      CHECK_MSG(!reactions[i].empty(), name + "'s seer timed no sighting over three runs");
      CHECK_MSG(median(reactions[i]) >= 0.08f,
                name + " turned onto the runner faster than a hand can");
    }
  }
}

TEST(a_bot_set_to_watch_a_spot_looks_there_and_keeps_its_route) {
  pr::Duel d;
  CHECK(pr::make_duel(d, sb::AimSkill::expert, 1));
  // A spot far off along +x: its bearing from anywhere on the arena is about 0 degrees.
  d.seer.look = true;
  d.seer.look_at = {100000, 0, 0};
  const pr::DuelResult r = pr::run_duel(d, 2400);
  CHECK_MSG(r.bot.looking > 0, "the seer never looked at the spot it was set to watch");
  int64_t unseen = 0, on_spot = 0;
  for (size_t i = 100; i < r.view_yaw.size(); i++) {
    if (r.seen[i] || (i >= 1 && r.seen[i - 1])) continue;
    unseen++;
    float off = std::fmod(r.view_yaw[i], 360.f);
    if (off > 180) off -= 360;
    if (off < -180) off += 360;
    if (off < 10 && off > -10) on_spot++;
  }
  CHECK_MSG(unseen > 0 && on_spot * 10 >= unseen * 7,
            "the view was on the watched spot " + std::to_string(on_spot) + " of " +
                std::to_string(unseen) + " frames with nobody in sight");
  CHECK_MSG(d.seer.pilot.arrivals >= 3, "the seer reached " +
                                            std::to_string(d.seer.pilot.arrivals) +
                                            " goals while watching: read turn_axes in aim.cpp");
}

TEST(a_watched_run_replays_to_the_bit_and_matches_its_golden) {
  uint64_t h = 1469598103934665603ull;
  for (const sb::AimSkill k : {sb::AimSkill::novice, sb::AimSkill::expert}) {
    uint64_t a = 1469598103934665603ull, b = a;
    for (int run = 0; run < 2; run++) {
      pr::Duel d;
      CHECK(pr::make_duel(d, k, 3));
      const pr::DuelResult r = pr::run_duel(d, 1200);
      uint64_t& x = run == 0 ? a : b;
      for (size_t i = 0; i < r.seer.size(); i++) {
        x = fold(fold(x, r.seer[i]), r.runner[i]);
        x = fold(x, {r.view_yaw[i], static_cast<float>(r.seen[i]), 0});
      }
    }
    CHECK_MSG(a == b, std::string("two watched runs with ") + sb::aim_skill_name(k) + " differ");
    h = (h ^ a) * 1099511628211ull;
  }
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# bot/brain/bot.hpp watched on the arena, novice and expert aim, seed 3, "
           "1200 "
           "frames: both players' origins, the seer's view and its sight folded "
           "(tests/shooterbots_senses_test.cpp)\n";
    char line[32];
    std::snprintf(line, sizeof line, "%016llx\n", static_cast<unsigned long long>(h));
    out << line;
    std::printf("wrote %s\n", kGolden);
    return;
  }
  const auto rows = ge::test::golden_rows(kGolden);
  CHECK_MSG(rows.size() == 1 && rows[0].size() == 1,
            std::string(kGolden) + " is missing or malformed: write it with GE_GOLDEN_WRITE=1");
  if (rows.size() == 1 && rows[0].size() == 1)
    CHECK_MSG(rows[0][0] == h,
              "the watched runs moved off their golden bits: if the senses, the aim, the pilot or "
              "the move changed on purpose, rewrite with GE_GOLDEN_WRITE=1 and say why in the PR");
}
