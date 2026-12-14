// A STATION'S SETTINGS (docs/tv.md § A station on the air): who reaches it and what it plays
// from, as the operator gives them, and the record kept of each web source it reads again;
// station.hpp opens and runs it.
//
// ge:summary A station's settings: its name and reach, then the lists, folder and web sources
// ge:keywords tv station settings reach fill masters port relist cache
// ge:skill net
// ge:test tests/tv_station_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "tv/web_index.hpp"
#include "tv/web_source.hpp"

namespace ge::tv {

// Who reaches the station: its name, how many game windows, the browsers' port, the masters.
struct StationReach {
  std::string name;                   // the game's default when the operator names none
  uint16_t web_port = 0;              // browsers' WebSocket port; 0 leaves them out
  int udp_viewers = 32;               // browsers are not counted here
  std::vector<net::Address> masters;  // empty: nobody lists it
  uint64_t seed = 1;
};

// What the station plays from: a list on the air, a folder to browse, web sources.
struct StationFill {
  std::string list;       // "": no list on the air
  std::string shelf_dir;  // "": nothing to browse from files
  std::vector<std::string> sources;
  std::string cache_dir;  // fetched recordings land here
  double relist_s = 0;    // 0: the sources are read at start alone
};

struct StationConfig {
  StationReach reach;
  StationFill fill;
};

// A web source read again from time to time while on the air; `reading` is set while one runs.
struct WatchedSource {
  double due_s = -1;  // the station's clock; -1 until the first frame sets it
  std::unique_ptr<WebIndex> reading;
  WebSource source;
};

}  // namespace ge::tv
