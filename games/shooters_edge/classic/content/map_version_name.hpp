// A MAP'S VERSION BY NAME: how a page asks its hub for the version of a map a server plays
// (docs/hub.md § MAPS THE HUB LACKS). A hub hands out maps by name, so the version travels in it:
// `dm4-v9c6fe4bf` is dm4 in the version of that checksum, kept on the hub's disk under that name
// beside its own dm4, and never offered in a list of maps to play.
//
// ge:summary A map's version written into its name (dm4-v9c6fe4bf) and read back
// ge:keywords map-version version-name map_version_name read_map_version_name checksum hub page
// ge:skill classic net
// ge:test tests/shooters_edge_hub_map_fetch_test.cpp
#pragma once

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

namespace ge::classic::content {

struct MapVersionName {
  std::string map;
  uint32_t sum = 0;
};

inline std::string map_version_name(std::string_view map, uint32_t sum) {
  char tail[16];
  std::snprintf(tail, sizeof tail, "-v%08x", static_cast<unsigned>(sum));
  return std::string(map) + tail;
}

// None: a map's plain name (eight lower-case digits after `-v` make a version).
inline std::optional<MapVersionName> read_map_version_name(std::string_view name) {
  constexpr size_t kTail = 10;
  if (name.size() <= kTail || name.substr(name.size() - kTail, 2) != "-v") return std::nullopt;
  const std::string_view hex = name.substr(name.size() - 8);
  if (hex.find_first_not_of("0123456789abcdef") != std::string_view::npos) return std::nullopt;
  MapVersionName out{std::string(name.substr(0, name.size() - kTail)), 0};
  std::from_chars(hex.data(), hex.data() + hex.size(), out.sum, 16);
  return out;
}

}  // namespace ge::classic::content
