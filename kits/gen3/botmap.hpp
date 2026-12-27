// THE BOT MAP A MATCH PLAYS ON (M83c phase 4b): the one the game's files hold beside the map when
// it was made from that very map file, otherwise one built from the map file itself and kept, so
// the bots play every map, shipped bot map or not.
//
// - **Which file fits**: a bot map names the checksum of the map file it was made from
//   (`Aas::map_checksum`, `ge::brush::md4_word` of the whole file). One whose checksum is not the
//   map's is out of date (the map was rebuilt since), and is never taken.
// - **Built**: the space, the areas, the ways and the clusters in turn (botmap_space.hpp,
//   botmap_areas.hpp, botmap_ways.hpp), from the map file as the game reads it, with the
//   bots' own movement settings and blast gear: 5 to 20 seconds on a large map in a release build.
// - **Kept** under the key `botmaps/<map>-<checksum>-<recipe>.aas`: the recipe is a word over the
//   builder's version (`kBotMapRecipe`, raised whenever a change makes other bot maps) and every
//   setting the build reads (the `phys_` and `rs_` ones) and the blast's reach, so a map rebuilt,
//   a builder changed or other movement settings make a new file, never take an old one.
// - **Watched**: a build takes seconds (minutes in a debug build), so it may run on a thread of
//   its own with a `core::SideJob` (core/side_work.hpp): any thread reads how far it is, and one
//   that no longer wants it gives it up. It then ends within a moment with no bot map, and nothing
//   is kept. A build with a job runs beside a game: whoever starts its thread calls
//   `core::give_way()` on it first. The bot map is the same bytes on any number of threads.
// - **Read back**: what the match plays on is always the file's bytes read back, so a bot map
//   built now and the same one kept from before are one map, bit for bit.
//
// ge:summary The bot map a match plays on: the shipped one when it fits the map file, else one
// ge:summary built from the map and kept by its checksum
// ge:keywords bot-map aas-build botmap map-start bot-map-cache map-checksum out-of-date
// ge:keywords botmap_for botmap_build botmap_key m83c side-job give-up cancel progress
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "core/side_work.hpp"
#include "gen3/aas.hpp"
#include "gen3/bot_settings.hpp"
#include "gen3/botmap_movers.hpp"

namespace ge::gen3 {

// The builder's version: raise it in any change that makes other bot maps from the same map, so
// the bot maps kept from before are built again.
inline constexpr int32_t kBotMapRecipe = 10;

// Where a match's bot map comes from: the game's files by path, and the bot maps kept from
// earlier matches by key (no `keep_read`: nothing kept; no `keep_write`: nothing is kept).
struct BotMapFiles {
  std::function<bool(const std::string& path, std::string& bytes)> read;
  std::function<bool(const std::string& key, std::string& bytes)> keep_read;
  std::function<bool(const std::string& key, const std::string& bytes)> keep_write;
};

// The game's files through `read`, with the bot maps kept as files under `folder` (empty: none
// kept), each written whole or not at all.
BotMapFiles botmap_files(std::function<bool(const std::string& path, std::string& bytes)> read,
                         const std::string& folder);

// A build's job by its watch's old names, for a watcher that has not moved to `core::SideJob` yet;
// goes with the last of them.
struct BotMapWatch : core::SideJob {
  struct Stop {
    core::SideJob& job;
    void operator=(bool on) { store(on); }
    void store(bool on) {
      if (on) job.give_up();
    }
    bool load() const { return job.given_up(); }
    operator bool() const { return load(); }
  };
  struct Done {
    const core::SideJob& job;
    float load() const { return static_cast<float>(job.share()); }
    operator float() const { return load(); }
  };
  Stop stop{*this};
  Done done{*this};
};

// How a match's bot map was found.
enum class BotMapFrom : uint8_t {
  none,     // no map file to build from and no bot map that fits it
  shipped,  // the game's own beside the map, made from this map file
  kept,     // built in an earlier match and kept
  built,    // built now
};

// The key a bot map built from map `name` (its file's checksum `checksum`) with `settings` and
// `gear` is kept under.
std::string botmap_key(std::string_view name, int32_t checksum, const BotSettings& settings,
                       const BlastGear& gear);

// The bot map of `map` (its file's checksum `checksum`) built into `out`, as its file's bytes in
// `bytes`; false with why when no space or no areas can be made of it, or `job` was given up.
bool botmap_build(const ge::brush::Map& map, int32_t checksum, const BotSettings& settings,
                  const BlastGear& gear, Aas& out, std::string& bytes, std::string& error,
                  core::SideJob* job = nullptr);

// The bot map map `name` plays on into `out`, found as the header says; `said` gets the lines a
// server prints about it (a bot map out of date, one built, one that could not be kept). Answers
// `none` with why in `error` when there is none.
BotMapFrom botmap_for(std::string_view name, const BotMapFiles& files, const BotSettings& settings,
                      const BlastGear& gear, Aas& out, std::vector<std::string>& said,
                      std::string& error, core::SideJob* job = nullptr);

}  // namespace ge::gen3
