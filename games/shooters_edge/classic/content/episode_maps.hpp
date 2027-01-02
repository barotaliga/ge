// MAPS NAMED BY THEIR PLACE, as the games of one named archive name theirs (named_archive.hpp):
// `E1M1` where a game is cut into episodes of nine, `MAP01` where it is one run of levels. Which
// maps a game has is its archive's row (`GameArchive::maps`).
//
// A name is read in any letter case and written in capitals, as the archives keep it.
//
// ge:summary Maps named by episode and number (E1M1) or by number (MAP01), read, written, listed
// ge:keywords episode-maps map-names e1m1 e4m9 map01 map32 doom map_place_name map_place_named
// ge:keywords map_place_names mapset
// ge:skill classic
// ge:test tests/classic_named_archive_test.cpp
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ge::classic::content {

inline constexpr int kEpisodeMaps = 9;

// A map's place: `episode` 1 to 9 with `map` 1 to 9, or `episode` 0 with `map` 1 to 99.
struct MapPlace {
  int episode = 0;
  int map = 0;
  friend bool operator==(const MapPlace&, const MapPlace&) = default;
};

// The maps one game has: `episodes` of nine, or `levels` in one run.
struct MapSet {
  int episodes = 0;
  int levels = 0;
};

// The map's name ("E1M1", "MAP07"); "" for a place no map has.
std::string map_place_name(MapPlace at);
// The place the name says; none when it is no such name.
std::optional<MapPlace> map_place_named(std::string_view name);
// Every map's name of a set, in order.
std::vector<std::string> map_place_names(const MapSet& set);

}  // namespace ge::classic::content
