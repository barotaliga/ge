// The levels of rtcw_lamps.hpp read and shown.
//
// ge:summary A flickering lamp's text read, and its reach between two levels
// ge:keywords rtcw return-to-castle-wolfenstein lamp dlight light-style flicker torch levels client
// ge:skill render
// ge:test tests/rtcw_scene_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_lamps.hpp"

#include <algorithm>
#include <charconv>

namespace shooters_edge::client {

namespace {

std::string_view next_word(std::string_view& text) {
  text.remove_prefix(std::min(text.find_first_not_of(' '), text.size()));
  const std::string_view word = text.substr(0, text.find(' '));
  text.remove_prefix(word.size());
  return word;
}

int32_t next_whole(std::string_view& text, int32_t none) {
  const std::string_view word = next_word(text);
  int32_t out = none;
  std::from_chars(word.data(), word.data() + word.size(), out);
  return out;
}

}  // namespace

RtcwLampLevels rtcw_lamp_levels(std::string_view text) {
  RtcwLampLevels lamp;
  const int32_t entity = next_whole(text, -1);
  const std::string_view levels = next_word(text);
  if (entity < 0 || levels.size() < 2) return lamp;
  lamp.entity = entity;
  lamp.offset = std::max(0, next_whole(text, 0));
  next_word(text);  // its sound
  const int32_t moved = next_whole(text, 0);
  for (const char level : levels.substr(0, levels.size() - 1))
    lamp.levels += static_cast<char>(std::clamp<int32_t>(level + moved, 'a', 'z'));
  return lamp;
}

float rtcw_lamp_reach(const RtcwLampLevels& lamp, int32_t now_ms) {
  constexpr int32_t kLevelMs = 100;
  constexpr float kALevel = 1000.0f / 24, kDark = 200, kMost = 1000;
  if (lamp.levels.empty() || now_ms < 0) return 0;
  const auto level = [&lamp](int32_t n) {
    return static_cast<float>(lamp.levels[static_cast<size_t>(n) % lamp.levels.size()] - 'a');
  };
  const int32_t at = lamp.offset + now_ms / kLevelMs;
  const float on = static_cast<float>(now_ms % kLevelMs) / static_cast<float>(kLevelMs);
  return std::clamp((level(at) * (1 - on) + level(at + 1) * on) * kALevel - kDark, 0.0f, kMost);
}

}  // namespace shooters_edge::client
