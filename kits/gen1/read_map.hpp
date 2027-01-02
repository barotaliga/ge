// A MAP'S TEN LUMPS READ into `gen1::Map` (map.hpp): every size, count and number checked
// before it is used, so a damaged map is refused with the lump, the record and the field that is
// wrong, and a Map that reads is safe to walk. Lengths are only bounded by what the lumps hold.
//
// The caller takes the ten from its archive (`vfs::lump_group` over `kMapLumpNames`) and refuses a
// map that lacks one; a lump left empty here is read as one with no records.
//
// ge:summary Reads a map's ten lumps into the checked view, refusing by lump, record and field
// ge:keywords read map lumps things linedefs sidedefs vertexes segs ssectors nodes sectors reject
// ge:keywords blockmap check refuse damaged read_map map_lump_names
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#pragma once

#include <array>
#include <string>
#include <string_view>

#include "gen1/lump.hpp"
#include "gen1/map.hpp"

namespace ge::gen1 {

enum class MapLump : uint8_t {
  things,
  lines,
  sides,
  corners,
  pieces,
  leaves,
  branches,
  rooms,
  sight,
  grid,
  count
};
inline constexpr size_t kMapLumps = size_t(MapLump::count);

// The names the ten have in an archive, in their order after the marker.
inline constexpr std::array<std::string_view, kMapLumps> kMapLumpNames = {
    "THINGS",   "LINEDEFS", "SIDEDEFS", "VERTEXES", "SEGS",
    "SSECTORS", "NODES",    "SECTORS",  "REJECT",   "BLOCKMAP"};

struct MapLumps {
  std::array<Bytes, kMapLumps> bytes;
  Bytes& operator[](MapLump l) { return bytes[size_t(l)]; }
  Bytes operator[](MapLump l) const { return bytes[size_t(l)]; }
};

// `where` names the map in a refusal (`E1M1 in <archive>`); `sky` is the floor picture that the
// game takes for the open sky. The form that is filled is never a broken one (sectors/check.hpp).
bool read_map(const MapLumps& lumps, std::string_view where, std::string_view sky, Map* out,
              std::string* error);

}  // namespace ge::gen1
