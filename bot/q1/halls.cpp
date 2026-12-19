// The fixture halls furnished for a team game, as a map file and a game folder (match.hpp).
//
// ge:summary The furnished halls as a version 29 map file and a game folder for hosted tests
// ge:keywords halls team_halls_bsp team_halls_folder fixture-map game-folder hosted-server
// ge:skill bots shooter
// ge:test tests/shooters_edge_commands_ran_test.cpp
#include <filesystem>
#include <fstream>

#include "bot/q1/match.hpp"
#include "brush/write.hpp"
#include "progs/entity_text.hpp"

namespace shooters_edge::net {

bool team_halls_bsp(std::vector<uint8_t>& bsp, std::string& error) {
  ge::brush::Fixture fx = ge::brush::sample_fixture();
  std::vector<ge::progs::EntityBlock> blocks;
  if (!ge::progs::parse_entity_text(kTeamHallsEntities, blocks, error)) return false;
  for (const ge::progs::EntityBlock& b : blocks) {
    ge::brush::Entity e;
    e.pairs = b.pairs;
    if (e.get("classname") != "worldspawn") fx.entities.push_back(e);
  }
  return ge::brush::write_bsp(fx, ge::brush::Family::v29, &bsp, &error);
}

bool team_halls_folder(const std::string& root, std::string& error) {
  std::vector<uint8_t> bsp;
  if (!team_halls_bsp(bsp, error)) return false;
  const std::filesystem::path dir = std::filesystem::path(root) / "id1" / "maps";
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  std::ofstream f(dir / "halls.bsp", std::ios::binary);
  f.write(reinterpret_cast<const char*>(bsp.data()), static_cast<std::streamsize>(bsp.size()));
  if (!f) {
    error = "could not write " + (dir / "halls.bsp").string() + ": check the folder is writable";
    return false;
  }
  return true;
}

}  // namespace shooters_edge::net
