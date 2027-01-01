// DEMO FOLDERS (config.hpp's `hub_demos`): folders whose recordings the archive takes where they
// lie, so a player's own demos show on a hub run beside the game with nothing copied by hand. Each
// look walks every folder five deep and takes each file it has not taken in that state (its size
// and time): a replay file (`.ged`) or a run (`.inputs`) as it is, a game's own recording (one of
// `HubSpec::demo_endings`, plain or `.gz`) packed by `HubSpec::demo_pack`, unless a `.ged` of the
// same name lies beside it (the game packed it already). A recording still going waits: a file
// written in the last `settle_s` seconds, and a replay file without its end in the last `open_s`
// (a recorder writes a block at a time, and a quiet one is long in filling). One that grew after it
// was taken takes the place of what was (archive.hpp). The archive's own folder is passed by.
// The file stays where it is; the archive keeps its copy by hash, tagged `local`.
//
// ge:summary The hub's demo folders: a player's own recordings taken into the archive in place
// ge:keywords hub demo-folders hub_demos local-demos recordings scan pack settle archive
// ge:skill net
// ge:test tests/hub_config_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "hub/archive.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

inline constexpr char kLocalTag[] = "local";

struct DemoFolders {
  std::vector<std::string> dirs;
  int64_t settle_s = 10;  // a file written this recently waits for its next look
  int64_t open_s = 300;   // ... and a replay file without its end for this long
  struct Seen {
    int64_t size = -1, time = 0;
  };
  std::map<std::string, Seen> seen;  // by path: the state taken (or refused) last
  int64_t taken = 0, refused = 0;
};

// One look through every folder: what is new taken into `a`. Returns how many; a file refused
// adds a line naming it and why to `errors` (once, until it changes).
int demo_folders_scan(DemoFolders& f, Archive& a, const HubSpec& spec, int64_t now_s,
                      std::vector<std::string>& errors);

}  // namespace ge::hub
