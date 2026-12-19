// The bot map a match plays on: shipped, kept or built (q3_botmap.hpp).
//
// ge:summary The bot map a match plays on: shipped when it fits, else built and kept
// ge:keywords q3 bot-map aas-build botmap map-start bot-map-cache map-checksum m83c
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "shooters_edge/q3/server/q3_botmap.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <utility>
#include <vector>

#include "brush/md4.hpp"
#include "brush/read.hpp"
#include "shooters_edge/q3/server/q3_botmap_areas.hpp"
#include "shooters_edge/q3/server/q3_botmap_space.hpp"
#include "shooters_edge/q3/server/q3_botmap_ways.hpp"

namespace shooters_edge::server {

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
bool fits(const std::string& bytes, int32_t checksum, Q3Aas& out, std::string& why) {
  if (!ge::gen3::aas_read(bytes_of(bytes), out, why)) return false;
  if (out.map_checksum == checksum) return true;
  why = "it was made from another version of the map";
  return false;
}

}  // namespace

Q3BotMapFiles q3_botmap_files(std::function<bool(const std::string& path, std::string& bytes)> read,
                              const std::string& folder) {
  Q3BotMapFiles f;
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

std::string q3_botmap_key(std::string_view name, int32_t checksum, const Q3BotSettings& settings,
                          const Q3BotBlastGear& gear) {
  // The recipe: the builder's version, every setting the build reads, the blast's reach.
  std::string recipe = "recipe " + std::to_string(kQ3BotMapRecipe) + "\n";
  for (const Q3BotSetting& s : settings.all)
    if (s.name.starts_with("phys_") || s.name.starts_with("rs_"))
      recipe += s.name + " " + s.text + "\n";
  recipe += "blast " + std::to_string(gear.blast) + "\n";
  if (settings.body != nullptr) recipe += "body " + std::string(settings.body->id) + "\n";
  return "botmaps/" + std::string(name) + "-" + hex(static_cast<uint32_t>(checksum)) + "-" +
         hex(ge::brush::md4_word(bytes_of(recipe))) + ".aas";
}

bool q3_botmap_build(const br::Map& map, int32_t checksum, const Q3BotSettings& settings,
                     const Q3BotBlastGear& gear, Q3Aas& out, std::string& bytes,
                     std::string& error) {
  Q3BotSpace space;
  if (!q3_botmap_space(map, space, error, settings.body)) return false;
  Q3BotAreas areas;
  if (!q3_botmap_areas(space, checksum, areas, error)) return false;
  Q3Aas built;
  if (!ge::gen3::aas_read(ge::gen3::aas_bytes(areas.aas), built, error)) return false;
  Q3BotWays ways;
  q3_botmap_ways(built, map, settings, gear, ways);
  const std::vector<uint8_t> file = ge::gen3::aas_bytes(built);
  bytes.assign(file.begin(), file.end());
  return ge::gen3::aas_read(bytes_of(bytes), out, error);
}

Q3BotMapFrom q3_botmap_for(std::string_view name, const Q3BotMapFiles& files,
                           const Q3BotSettings& settings, const Q3BotBlastGear& gear, Q3Aas& out,
                           std::vector<std::string>& said, std::string& error) {
  const std::string n(name);
  const std::string aas_path = "maps/" + n + ".aas";
  std::string map_bytes, aas_bytes, why;
  const bool has_map = files.read && files.read("maps/" + n + ".bsp", map_bytes);
  const bool has_aas = files.read && files.read(aas_path, aas_bytes);
  if (!has_map) {  // nothing to hold a bot map to or build one from: the shipped one as it is
    if (has_aas && ge::gen3::aas_read(bytes_of(aas_bytes), out, why)) return Q3BotMapFrom::shipped;
    error = has_aas ? "the bot map " + aas_path + " is damaged: " + why
                    : "there is no bot map " + aas_path + " and no map file to build one from";
    return Q3BotMapFrom::none;
  }
  const auto checksum = static_cast<int32_t>(ge::brush::md4_word(bytes_of(map_bytes)));
  // A shipped bot map is cut for the game's own body: another game's (`sv_body`) builds its own.
  if (has_aas && settings.body == nullptr) {
    if (fits(aas_bytes, checksum, out, why)) return Q3BotMapFrom::shipped;
    said.push_back("The bot map " + aas_path + " is not used: " + why + ".");
  }
  const std::string key = q3_botmap_key(name, checksum, settings, gear);
  std::string kept;
  if (files.keep_read && files.keep_read(key, kept)) {
    if (fits(kept, checksum, out, why)) return Q3BotMapFrom::kept;
    said.push_back("The kept bot map " + key + " is not used: " + why + ".");
  }
  br::Map map;
  std::string read_why;
  if (!br::read_bsp(bytes_of(map_bytes), &map, &read_why)) {
    error = "the map file maps/" + n + ".bsp could not be read to build a bot map: " + read_why;
    return Q3BotMapFrom::none;
  }
  std::string built;
  if (!q3_botmap_build(map, checksum, settings, gear, out, built, why)) {
    error = "no bot map could be built for " + n + ": " + why;
    return Q3BotMapFrom::none;
  }
  said.push_back("Built a bot map for " + n + " from its map file.");
  if (files.keep_write && !files.keep_write(key, built))
    said.push_back("The bot map built for " + n +
                   " could not be kept, so it will be built again next time.");
  return Q3BotMapFrom::built;
}

}  // namespace shooters_edge::server
