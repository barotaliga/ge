// What the controls deck's two files share (controls_deck.cpp, controls_deck_watch.cpp): a file's
// ending, a recording's length and the few helpers their lines are put together with.
//
// ge:summary The controls deck's shared constants and its path and printf helpers
// ge:keywords controls-deck path-words helpers
// ge:skill input
// ge:test tests/platform_controls_test.cpp
#pragma once

#include <array>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>

namespace ge::platform::deck {

inline constexpr std::string_view kEnding = ".controls";
inline constexpr double kLongest = 30 * 60;  // a recording's length, seconds

inline std::string path_words(const std::filesystem::path& p) {
  const auto u8 = p.u8string();
  return {u8.begin(), u8.end()};
}

inline std::filesystem::path path_of(std::string_view words) {
  return {std::u8string(words.begin(), words.end())};
}

template <class... A>
std::string words(const char* format, A... a) {
  std::array<char, 256> out{};
  std::snprintf(out.data(), out.size(), format, a...);
  return out.data();
}

}  // namespace ge::platform::deck
