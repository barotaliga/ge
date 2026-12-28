// The bot map a match plays on: shipped, kept or built (botmap.hpp).
//
// ge:summary The bot map a match plays on: shipped when it fits, else built and kept
// ge:keywords bot-map aas-build botmap map-start bot-map-cache map-checksum m83c
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "gen3/botmap.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <span>
#include <thread>
#include <utility>
#include <vector>

#include "brush/md4.hpp"
#include "brush/read.hpp"
#include "core/busy.hpp"
#include "gen3/bot_walls.hpp"
#include "gen3/botmap_areas.hpp"
#include "gen3/botmap_space.hpp"
#include "gen3/botmap_ways.hpp"

namespace ge::gen3 {

namespace br = ge::brush;

namespace {

std::span<const uint8_t> bytes_of(const std::string& s) {
  return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
}

std::string hex(uint32_t word) {
  char text[9];
  std::snprintf(text, sizeof text, "%08x", word);
  return text;
}

// Whether `bytes` read as a bot map made from the map file whose checksum is `checksum`.
bool fits(const std::string& bytes, int32_t checksum, Aas& out, std::string& why) {
  if (!aas_read(bytes_of(bytes), out, why)) return false;
  if (out.map_checksum == checksum) return true;
  why = "it was made from another version of the map";
  return false;
}

// A build beside a game listed for the player with how far it is: the job is read four times a
// second from a thread of its own, since the build's pieces say their share to nothing else.
class Listed {
 public:
  Listed(std::string_view map, const core::SideJob& job)
      : busy_("Mapping " + std::string(map), 0), watch_([this, &job] {
          std::unique_lock lock(mutex_);
          while (!ended_.wait_for(lock, std::chrono::milliseconds(250), [this] { return over_; }))
            busy_.share(job.share());
        }) {}
  Listed(const Listed&) = delete;
  Listed& operator=(const Listed&) = delete;
  ~Listed() {
    {
      const std::scoped_lock lock(mutex_);
      over_ = true;
    }
    ended_.notify_one();
    watch_.join();
  }

 private:
  core::Busy busy_;
  std::mutex mutex_;
  std::condition_variable ended_;
  bool over_ = false;
  std::thread watch_;  // last: it reads the ones above
};

}  // namespace

BotMapFiles botmap_files(std::function<bool(const std::string& path, std::string& bytes)> read,
                         const std::string& folder) {
  BotMapFiles f;
  f.read = std::move(read);
  if (folder.empty()) return f;
  const std::filesystem::path root(folder);
  f.keep_read = [root](const std::string& key, std::string& bytes) {
    std::ifstream in(root / key, std::ios::binary);
    if (!in) return false;
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !in.bad();
  };
  f.keep_write = [root](const std::string& key, const std::string& bytes) {
    const std::filesystem::path to = root / key;
    std::filesystem::path part = to;
    part += ".part";
    std::error_code ec;
    std::filesystem::create_directories(to.parent_path(), ec);
    {
      std::ofstream out(part, std::ios::binary | std::ios::trunc);
      out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
      if (!out.flush()) return false;
    }
    std::filesystem::rename(part, to, ec);  // whole or not at all
    if (!ec) return true;
    std::filesystem::remove(part, ec);
    return false;
  };
  return f;
}

std::string botmap_key(std::string_view name, int32_t checksum, const BotSettings& settings,
                       const BlastGear& gear) {
  // The recipe: the builder's version, every setting the build reads, the blast's reach.
  std::string recipe = "recipe " + std::to_string(kBotMapRecipe) + "\n";
  for (const BotSetting& s : settings.all)
    if (s.name.starts_with("phys_") || s.name.starts_with("rs_"))
      recipe += s.name + " " + s.text + "\n";
  recipe += "blast " + std::to_string(gear.blast) + "\n";
  if (settings.body != nullptr) recipe += "body " + std::string(settings.body->id) + "\n";
  if (settings.walls != nullptr) recipe += "walls " + std::string(settings.walls->id) + "\n";
  return "botmaps/" + std::string(name) + "-" + hex(static_cast<uint32_t>(checksum)) + "-" +
         hex(ge::brush::md4_word(bytes_of(recipe))) + ".aas";
}

// Where the space and the areas end, of the build's whole time (as a large multiplayer map spends
// it).
constexpr double kSpaceEnd = 0.62, kAreasEnd = 0.78;

bool botmap_build(const br::Map& map, int32_t checksum, const BotSettings& settings,
                  const BlastGear& gear, Aas& out, std::string& bytes, std::string& error,
                  core::SideJob* job) {
  const core::Leg leg = job != nullptr ? job->leg() : core::Leg{};
  const core::SideThreads how{.beside_a_game = job != nullptr};
  Aas built;
  {  // the space is by far the most of the memory, and only the areas are made from it
    BotSpace space;
    if (!botmap_space(map, space, error, settings.body, leg.part(0, kSpaceEnd), how,
                      settings.walls))
      return false;
    BotAreas areas;
    if (!botmap_areas(space, checksum, areas, error, leg.part(kSpaceEnd, kAreasEnd))) return false;
    if (!aas_read(aas_bytes(areas.aas), built, error)) return false;
  }
  BotWays ways;
  if (!botmap_ways(built, map, settings, gear, ways, leg.part(kAreasEnd, 1), how)) {
    error = kBotMapGivenUp;
    return false;
  }
  const std::vector<uint8_t> file = aas_bytes(built);
  bytes.assign(file.begin(), file.end());
  return aas_read(bytes_of(bytes), out, error);
}

BotMapFrom botmap_for(std::string_view name, const BotMapFiles& files, const BotSettings& settings,
                      const BlastGear& gear, Aas& out, std::vector<std::string>& said,
                      std::string& error, core::SideJob* job) {
  const std::string n(name);
  const std::string aas_path = "maps/" + n + ".aas";
  std::string map_bytes, aas_bytes, why;
  const bool has_map = files.read && files.read("maps/" + n + ".bsp", map_bytes);
  const bool has_aas = files.read && files.read(aas_path, aas_bytes);
  if (!has_map) {  // nothing to hold a bot map to or build one from: the shipped one as it is
    if (has_aas && aas_read(bytes_of(aas_bytes), out, why)) return BotMapFrom::shipped;
    error = has_aas ? "the bot map " + aas_path + " is damaged: " + why
                    : "there is no bot map " + aas_path + " and no map file to build one from";
    return BotMapFrom::none;
  }
  const auto checksum = static_cast<int32_t>(ge::brush::md4_word(bytes_of(map_bytes)));
  // A shipped bot map is cut for the game's own body: another game's (`sv_body`) builds its own.
  if (has_aas && settings.body == nullptr) {
    if (fits(aas_bytes, checksum, out, why)) return BotMapFrom::shipped;
    said.push_back("The bot map " + aas_path + " is not used: " + why + ".");
  }
  const std::string key = botmap_key(name, checksum, settings, gear);
  std::string kept;
  if (files.keep_read && files.keep_read(key, kept)) {
    if (fits(kept, checksum, out, why)) return BotMapFrom::kept;
    said.push_back("The kept bot map " + key + " is not used: " + why + ".");
  }
  br::Map map;
  std::string read_why;
  if (!br::read_bsp(bytes_of(map_bytes), &map, &read_why)) {
    error = "the map file maps/" + n + ".bsp could not be read to build a bot map: " + read_why;
    return BotMapFrom::none;
  }
  std::string built;
  std::optional<Listed> listed;  // without a job a loading screen waits for the build
  if (job != nullptr) listed.emplace(name, *job);
  if (!botmap_build(map, checksum, settings, gear, out, built, why, job)) {
    error = "no bot map could be built for " + n + ": " + why;
    return BotMapFrom::none;
  }
  if (job != nullptr && job->given_up()) {  // in its last moment: not kept either
    out = {};
    error = "no bot map could be built for " + n + ": " + kBotMapGivenUp;
    return BotMapFrom::none;
  }
  said.push_back("Built a bot map for " + n + " from its map file.");
  if (files.keep_write && !files.keep_write(key, built))
    said.push_back("The bot map built for " + n +
                   " could not be kept, so it will be built again next time.");
  return BotMapFrom::built;
}

}  // namespace ge::gen3
