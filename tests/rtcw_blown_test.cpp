// What a level blows out and spills: smoke by its emitter's word, dust in a line, a shot pipe that
// runs until it is done, oil that spreads and dries.
//
// ge:summary Tests: smoke columns, steam, dust, leaking pipes, oil slicks
// ge:keywords rtcw rtcw_hits smoke-column steam dust leak oil-slick test
// ge:skill render testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_debris.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"

namespace {

namespace cl = shooters_edge::client;
using Kind = cl::RtcwHitKind;
using Puff = cl::RtcwPuffKind;

struct Level {
  cl::RtcwHits hits{};
  cl::RtcwTrails trails{};
  ge::core::Rng dice = ge::core::make_rng(3);
  void step(std::span<const cl::RtcwSceneHit> told, int32_t now) {
    cl::RtcwHitWorld w;
    w.trace = [](const float(&)[3], const float(&to)[3], bool) {
      cl::RtcwHitTrace t;
      std::copy_n(to, 3, t.end);
      return t;
    };
    w.wet = [](const float(&)[3]) { return false; };
    cl::step_rtcw_hits(hits, trails, told, w, now, dice);
  }
};

cl::RtcwSceneHit told(Kind kind, int32_t stuff) {
  cl::RtcwSceneHit h{.entity = 70, .turn = 1, .kind = kind, .stuff = stuff};
  h.at[2] = 60, h.way[2] = 1;
  h.blown = {.size = 24, .grown = 96, .rise = 50, .for_ms = 5000, .holds_ms = 2000};
  return h;
}

cl::RtcwPuff puff_of(int32_t stuff, bool falls = false) {
  Level level;
  cl::RtcwSceneHit h = told(Kind::kSmoke, stuff);
  h.blown.falls = falls;
  level.step({&h, 1}, 1000);
  CHECK(level.trails.puffs.size() == size_t{1});
  return level.trails.puffs.empty() ? cl::RtcwPuff{} : level.trails.puffs[0];
}

constexpr int32_t kSoot = 0, kWhite = 4, kGas = 5, kSteam = 7;

}  // namespace

TEST(rtcw_smoke_is_of_what_its_emitter_says) {
  const cl::RtcwPuff soot = puff_of(kSoot), white = puff_of(kWhite), gas = puff_of(kGas);
  CHECK(soot.kind == Puff::kSoot && soot.choice >= 0 && soot.choice < 5);
  CHECK(white.kind == Puff::kColumn && white.colour[0] == 127 && white.colour[3] == 255);
  CHECK(white.size == 24 && white.grown == 96 && white.for_ms == 5000 && white.holds_ms == 2000);
  CHECK(white.drift[2] == 50 && std::fabs(white.drift[0]) <= 24);
  CHECK(gas.colour[2] < gas.colour[0] && gas.drift[2] <= 6);
  CHECK(puff_of(kSteam).kind == Puff::kHaze);
  CHECK(puff_of(kWhite, true).drift[2] == -50);
}

TEST(rtcw_a_smoke_puff_holds_then_fades) {
  cl::RtcwGlowEye eye;
  eye.axes[0][0] = 1, eye.axes[1][1] = 1, eye.axes[2][2] = 1;
  eye.at[0] = -500;
  const cl::RtcwPuff p = puff_of(kWhite);
  cl::RtcwPuffLook look;
  CHECK(cl::rtcw_puff_look(p, eye, 2900, &look) && look.colour[3] == 255);
  CHECK(cl::rtcw_puff_look(p, eye, 4500, &look) && look.colour[3] > 100 && look.colour[3] < 150);
  CHECK(!cl::rtcw_puff_look(p, eye, 6100, &look));
  const cl::RtcwPuff soot = puff_of(kSoot);
  CHECK(cl::rtcw_puff_look(soot, eye, 1100, &look));
  const size_t early = look.picture;
  CHECK(cl::rtcw_puff_look(soot, eye, 4900, &look) && look.picture == early);
  CHECK(cl::rtcw_puff_pictures()[early].starts_with("smokePuffblack"));
}

TEST(rtcw_dust_lies_along_its_way) {
  Level level;
  cl::RtcwSceneHit h = told(Kind::kDust, 0);
  h.way[2] = -40;
  level.step({&h, 1}, 1000);
  CHECK(level.trails.puffs.size() == size_t{3});
  for (size_t n = 0; n < level.trails.puffs.size(); ++n)
    CHECK(level.trails.puffs[n].at[2] == 60 + 16 * static_cast<float>(n + 1));
}

TEST(rtcw_a_mortar_smokes_and_flashes_as_it_is_told_to) {
  Level level;
  cl::RtcwSceneHit h = told(Kind::kLobbed, 0);
  h.shows = 1;
  level.step({&h, 1}, 1000);
  CHECK(level.trails.puffs.size() == size_t{1} && level.trails.lights.empty());
  h.shows = 2, h.turn += 1;
  level.step({&h, 1}, 1010);
  CHECK(level.trails.puffs.size() == size_t{1} && level.trails.lights.size() == size_t{1});
  CHECK(level.hits.pieces.size() == size_t{1});
  CHECK(cl::kRtcwDebrisModels[static_cast<size_t>(level.hits.pieces[0].model)].ends_with(
      "flash.md3"));
  level.step({&h, 1}, 1020);
  CHECK(level.hits.pieces.empty());  // one picture long
}

TEST(rtcw_a_shot_pipe_runs_until_it_is_done) {
  Level level;
  cl::RtcwSceneHit h = told(Kind::kLeak, 1);
  h.mass = 10;
  h.blown.for_ms = 500;
  for (int32_t now = 1000; now <= 3000; now += 25) level.step({&h, 1}, now);
  CHECK(level.trails.puffs.size() == size_t{11});
  CHECK(level.trails.puffs[0].kind == Puff::kOil && level.trails.puffs[0].drift[2] > 100);
  CHECK(level.hits.leaks.empty());
}

TEST(rtcw_oil_spreads_and_dries) {
  Level level;
  cl::RtcwSceneHit h = told(Kind::kSlick, 0);
  h.mass = 12;
  h.blown = {.size = 16, .grown = 48, .for_ms = 10000};
  level.step({&h, 1}, 1000);
  CHECK(level.hits.slicks.size() == size_t{1});
  if (level.hits.slicks.empty()) return;
  float corners[4][3];
  const auto across = [&](int32_t now) {
    cl::rtcw_slick_corners(level.hits.slicks[0], now, corners);
    const float x = corners[0][0] - corners[1][0], y = corners[0][1] - corners[1][1];
    return std::sqrt(x * x + y * y);
  };
  CHECK(std::fabs(across(1000) - 32) < 0.01f);
  CHECK(std::fabs(across(20000) - 96) < 0.01f);
  cl::RtcwSceneHit dry = told(Kind::kSlickGone, 0);
  dry.entity = 71, dry.mass = 12;
  level.step({&dry, 1}, 1100);
  CHECK(level.hits.slicks.empty());
}
