// Copyright (C) 2008 Andrey Nazarov (GPL-2.0-or-later): the maps and clusters of the visibility
// fixes.
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// Quake II's maps mended as a server loads them (q2_mapfix.hpp).
//
// ge:summary The visibility patch's clusters by map checksum, and the entity file's name
// ge:keywords q2 vis-patch q2_vis_patch q2_entity_file_name
// ge:skill shooter brush
// ge:test tests/shooters_edge_q2_mapfix_test.cpp
#include "shooters_edge/q2/server/q2_mapfix.hpp"

#include <cstdio>
#include <initializer_list>

#include "shooters_edge/classic/protocol/wire.hpp"

namespace shooters_edge::server {

namespace {

// `to`'s bit set in cluster `from`'s visible and hearable rows (a cluster past the map's: none).
void gain(ge::brush::Map& m, int from, int to) {
  if (from < 0 || to < 0 || from >= m.clusters || to >= m.clusters) return;
  const size_t at = size_t(from) * m.row_bytes + size_t(to) / 8;
  const auto bit = static_cast<uint8_t>(1u << (to % 8));
  if (at < m.pvs.size()) m.pvs[at] |= bit;
  if (at < m.phs.size()) m.phs[at] |= bit;
}

// A map whose stored visibility misses places that are seen: the map by its checksum, and the
// clusters that gain sight (and hearing) of others. An empty `from` is every cluster of the map.
struct VisGain {
  int32_t checksum;
  std::initializer_list<int> from, to;
};
const VisGain kVisGains[] = {
    {80717714, {395}, {176, 183}},             // q2dm1
    {509300933, {345, 384}, {466, 484, 692}},  // q2dm3
    {742046128,                                // q2dm8
     {629, 631, 633, 639},
     {908, 909, 910, 915, 923, 924, 927, 930, 938, 939, 947}},
    {515801089, {}, {213, 214, 217}},  // mgu6m2
};

}  // namespace

bool q2_vis_patch(ge::brush::Map& m, int32_t checksum) {
  if (m.pvs.empty()) return false;
  for (const VisGain& fix : kVisGains) {
    if (fix.checksum != checksum) continue;
    for (const int to : fix.to) {
      for (const int from : fix.from) gain(m, from, to);
      if (fix.from.size() == 0)
        for (int from = 0; from < m.clusters; from++) gain(m, from, to);
    }
    return true;
  }
  return false;
}

std::string q2_entity_file_name(const std::string& map, const std::string& entity_text) {
  size_t n = entity_text.size();
  while (n > 0 && entity_text[n - 1] == '\0') n--;  // the text as stored, less its terminator
  const uint16_t crc = n == 0 ? 0
                              : ge::classic::protocol::crc16(
                                    reinterpret_cast<const uint8_t*>(entity_text.data()), n);
  char hex[8];
  std::snprintf(hex, sizeof hex, "%04x", crc);
  return map + "@" + hex + ".ent";
}

}  // namespace shooters_edge::server
