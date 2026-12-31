// Return to Castle Wolfenstein's view fog (rtcw_fog.hpp).
//
// ge:summary Return to Castle Wolfenstein's view fog: reading, writing and turning one into another
// ge:keywords rtcw rtcw_fog fog-fade fog-words target_fog
// ge:skill classic render
// ge:test tests/rtcw_fog_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_fog.hpp"

#include <algorithm>
#include <cstdlib>

#include "core/num_text.hpp"
#include "gen3/words.hpp"

namespace ge::classic {

namespace {

constexpr float kDensityEnd = 5;  // the far distance a fog by density carries, for its words
constexpr int32_t kWaterMs = 200;
constexpr float kDefaultTurnS = 0.5f;

float number(std::string_view text) {
  return static_cast<float>(std::atof(std::string(text).c_str()));
}

RtcwFog fog_of(float start, float end, float density, const float (&colour)[3]) {
  RtcwFog f;
  f.on = start != 0 || end != 0;
  f.by_distance = f.clears = density >= 1;
  f.start = start;
  f.end = end;
  f.density = std::min(density, 1.0f);
  std::copy_n(colour, 3, f.colour);
  return f;
}

RtcwFogTurn named_turn(const RtcwNamedFog& n, int32_t ms) {
  if (!n.set) return {};
  const float whole = static_cast<float>(static_cast<int32_t>(n.value));
  return {RtcwFogTurn::To::kFog,
          n.by_distance ? fog_of(0, whole, 1, n.colour) : fog_of(0, kDensityEnd, n.value, n.colour),
          ms};
}

}  // namespace

RtcwFogTurn rtcw_map_fog(const RtcwNamedFog& named) { return named_turn(named, 0); }

RtcwFogTurn rtcw_water_fog(const RtcwNamedFog& named, bool& changes) {
  changes = !named.set || named.value != 0;
  return named_turn(named, kWaterMs);
}

RtcwTargetFog rtcw_target_fog(RtcwRelease release, std::string_view distance,
                              std::string_view start, std::string_view time,
                              const float (&colour)[3]) {
  const bool single = release == RtcwRelease::kSingle;
  RtcwTargetFog t;
  t.distance = std::max(0.0f, static_cast<float>(static_cast<int32_t>(number(distance))));
  if (single && !start.empty()) t.start = number(start);
  const float seconds = !time.empty() ? number(time) : single ? kDefaultTurnS : 0;
  t.ms = static_cast<int32_t>(std::max(0.0f, seconds) * 1000);
  std::copy_n(colour, 3, t.colour);
  return t;
}

std::string rtcw_fog_words(const RtcwFogTurn& turn) {
  if (turn.to != RtcwFogTurn::To::kFog) return "0";
  std::string s;
  const RtcwFog& f = turn.fog;
  for (const float v : {f.start, f.end, f.density, f.colour[0], f.colour[1], f.colour[2]}) {
    s += core::num::to_fixed(static_cast<double>(v), 6) + ' ';
  }
  return s + std::to_string(turn.ms);
}

std::string rtcw_fog_words(const RtcwTargetFog& target) {
  return rtcw_fog_words(RtcwFogTurn{
      RtcwFogTurn::To::kFog, fog_of(target.start, target.distance, 1, target.colour), target.ms});
}

RtcwFogTurn rtcw_read_fog(std::string_view words, RtcwRelease release) {
  enum : uint8_t { kNear, kFar, kDensity, kRed, kGreen, kBlue, kMs, kWords };
  float v[kWords] = {};
  gen3::WordReader read(words);
  std::string word;
  int found = 0;
  while (found < kWords && read.next(word) && !word.empty()) v[found++] = number(word);
  const bool single = release == RtcwRelease::kSingle;
  if (single && found <= kFar) return {};
  const int32_t ms = static_cast<int32_t>(v[kMs]);
  if (!single && v[kFar] == 0) return {RtcwFogTurn::To::kMap, {}, ms};
  const float colour[3] = {v[kRed], v[kGreen], v[kBlue]};
  // The distances are whole units.
  return {RtcwFogTurn::To::kFog,
          fog_of(static_cast<float>(static_cast<int32_t>(v[kNear])),
                 static_cast<float>(static_cast<int32_t>(v[kFar])), v[kDensity], colour),
          ms};
}

void RtcwFogFade::turn(const RtcwFogTurn& turn, const RtcwFog& map, int32_t now_ms) {
  if (turn.to == RtcwFogTurn::To::kNone) {
    to_ = {};
    turning_ = false;
    return;
  }
  const RtcwFog& next = turn.to == RtcwFogTurn::To::kMap ? map : turn.fog;
  if (!next.on) return;
  to_ = next;
  from_ = now_;
  turning_ = turn.ms > 0 && now_.on && now_.by_distance == next.by_distance;
  begun_ = now_ms;
  until_ = now_ms + turn.ms;
}

const RtcwFog& RtcwFogFade::at(int32_t now_ms) {
  now_ = to_;
  turning_ = turning_ && now_ms < until_;
  if (!turning_) return now_;
  const float part =
      static_cast<float>(std::max(now_ms - begun_, 0)) / static_cast<float>(until_ - begun_);
  const auto between = [part](float a, float b) { return a + (b - a) * part; };
  now_.start = between(from_.start, to_.start);
  now_.end = between(from_.end, to_.end);
  for (int i = 0; i < 3; ++i) now_.colour[i] = between(from_.colour[i], to_.colour[i]);
  now_.clears = from_.clears || to_.clears;
  return now_;
}

}  // namespace ge::classic
