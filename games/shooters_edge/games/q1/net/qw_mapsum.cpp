// The map's checksums: each lump's MD4 word (bsp/md4.hpp), XORed.
//
// ge:summary The per-lump map checksums, defined
// ge:keywords md4 map-checksum lump-digest
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_mapsum_test.cpp
#include "shooters_edge/games/q1/net/qw_mapsum.hpp"

#include <charconv>
#include <cstring>
#include <system_error>

namespace shooters_edge::net {
namespace {

uint32_t le32(const uint8_t* p) {
  return uint32_t{p[0]} | uint32_t{p[1]} << 8 | uint32_t{p[2]} << 16 | uint32_t{p[3]} << 24;
}

}  // namespace

MapChecksums map_checksums(std::span<const uint8_t> bsp) {
  MapChecksums out;
  constexpr size_t kLumps = 15;
  if (bsp.size() < 4 + kLumps * 8) return out;
  for (size_t i = 1; i < kLumps; i++) {
    const uint32_t ofs = le32(bsp.data() + 4 + 8 * i);
    const uint32_t len = le32(bsp.data() + 8 + 8 * i);
    if (ofs > bsp.size() || len > bsp.size() - ofs) return out;
    const uint32_t w = ge::bsp::md4_word(bsp.subspan(ofs, len));
    out.all ^= w;
    if (i != 4 && i != 5 && i != 10) out.played ^= w;
  }
  out.ok = true;
  return out;
}

struct ReleasedMap {
  const char* path;
  uint32_t rebuilt;  // the rebuilt file's own second checksum
  uint32_t first;    // the first release's, which the wire carries
};
// The first five measured: each rebuilt file served by a live server, its second checksum read
// back.
constexpr ReleasedMap kReleasedMaps[] = {
    {"maps/dm2.bsp", 2066969664u, 1710634548u},
    {"maps/dm3.bsp", static_cast<uint32_t>(-1859681874), 367136248u},
    {"maps/dm4.bsp", static_cast<uint32_t>(-1015750775), static_cast<uint32_t>(-1670388545)},
    {"maps/dm5.bsp", 2009758949u, static_cast<uint32_t>(-1339209475)},
    {"maps/dm6.bsp", 537693021u, 1376311851u},
    // The free builds of every map (github:fzwoch/quake_map_source, its bsp folder): the same
    // models, entities and clip hulls as the first release's, other textures. Its dm1 and end are
    // not: their models come in another order.
    {"maps/dm2.bsp", 1918225861u, 1710634548u},
    {"maps/dm3.bsp", static_cast<uint32_t>(-1870914600), 367136248u},
    {"maps/dm4.bsp", 1429241766u, static_cast<uint32_t>(-1670388545)},
    {"maps/dm5.bsp", 2086762134u, static_cast<uint32_t>(-1339209475)},
    {"maps/dm6.bsp", static_cast<uint32_t>(-924960595), 1376311851u},
    {"maps/e1m1.bsp", static_cast<uint32_t>(-1851187901), static_cast<uint32_t>(-1391994750)},
    {"maps/e1m2.bsp", 1214167185u, 1729102119u},
    {"maps/e1m3.bsp", static_cast<uint32_t>(-1817755167), 893792842u},
    {"maps/e1m4.bsp", static_cast<uint32_t>(-1975635326), static_cast<uint32_t>(-304478603)},
    {"maps/e1m5.bsp", 1062649051u, static_cast<uint32_t>(-1473504118)},
    {"maps/e1m6.bsp", 1123029126u, 738207971u},
    {"maps/e1m7.bsp", 2047282280u, static_cast<uint32_t>(-1747518694)},
    {"maps/e1m8.bsp", static_cast<uint32_t>(-885110955), 79095617u},
    {"maps/e2m1.bsp", 1616502715u, static_cast<uint32_t>(-587894734)},
    {"maps/e2m2.bsp", static_cast<uint32_t>(-715444011), static_cast<uint32_t>(-1349116595)},
    {"maps/e2m3.bsp", static_cast<uint32_t>(-529616842), static_cast<uint32_t>(-57072303)},
    {"maps/e2m4.bsp", 933017569u, static_cast<uint32_t>(-1021928503)},
    {"maps/e2m5.bsp", static_cast<uint32_t>(-936436904), static_cast<uint32_t>(-1090351297)},
    {"maps/e2m6.bsp", static_cast<uint32_t>(-331218399), static_cast<uint32_t>(-1851573375)},
    {"maps/e2m7.bsp", static_cast<uint32_t>(-574521165), 2051006488u},
    {"maps/e3m1.bsp", 2051136040u, static_cast<uint32_t>(-1867379423)},
    {"maps/e3m2.bsp", 1598847197u, static_cast<uint32_t>(-1670613704)},
    {"maps/e3m3.bsp", static_cast<uint32_t>(-1774835729), static_cast<uint32_t>(-1009754856)},
    {"maps/e3m4.bsp", 97055372u, static_cast<uint32_t>(-1317466952)},
    {"maps/e3m5.bsp", static_cast<uint32_t>(-1787592142), static_cast<uint32_t>(-1854273999)},
    {"maps/e3m6.bsp", static_cast<uint32_t>(-587881517), 767655416u},
    {"maps/e3m7.bsp", 1575893802u, 272220593u},
    {"maps/e4m1.bsp", 119948255u, static_cast<uint32_t>(-1141873840)},
    {"maps/e4m2.bsp", 364860986u, static_cast<uint32_t>(-472296)},
    {"maps/e4m3.bsp", static_cast<uint32_t>(-705691211), 1505685644u},
    {"maps/e4m4.bsp", static_cast<uint32_t>(-1864155075), 758847551u},
    {"maps/e4m5.bsp", static_cast<uint32_t>(-1363625784), 1771890676u},
    {"maps/e4m6.bsp", 334354876u, 102825880u},
    {"maps/e4m7.bsp", 2008932934u, static_cast<uint32_t>(-1645477460)},
    {"maps/e4m8.bsp", 522945044u, 1018457175u},
    {"maps/start.bsp", 1545411361u, 493454459u},
};

uint32_t sent_checksum(std::string_view path, const MapChecksums& sums) {
  for (const ReleasedMap& m : kReleasedMaps)
    if (path == m.path && sums.played == m.rebuilt) return m.first;
  return sums.played;
}

MapWanted wanted_version(std::string_view refusal) {
  MapWanted out;
  constexpr std::string_view kSays = "does not match (";
  const size_t at = refusal.find(kSays);
  if (at == std::string_view::npos) return out;
  refusal.remove_prefix(at + kSays.size());
  const size_t end = refusal.find(')');
  if (end == std::string_view::npos || !refusal.starts_with("maps/")) return out;
  out.map = refusal.substr(0, end);
  const size_t theirs = refusal.find("!= ", end);
  if (theirs == std::string_view::npos) return out;
  const char* p = refusal.data() + theirs + 3;
  const char* last = refusal.data() + refusal.size();
  for (int64_t sum = 0; out.sums.size() < 2; ++p) {
    const auto [next, bad] = std::from_chars(p, last, sum);
    if (bad != std::errc{}) break;
    out.sums.push_back(static_cast<uint32_t>(sum));
    p = next;
    if (p == last || *p != '/') break;
  }
  return out;
}

std::optional<uint32_t> sum_wanted(std::string_view path, const MapChecksums& sums,
                                   std::span<const uint32_t> wanted) {
  if (!sums.ok) return std::nullopt;
  for (const uint32_t w : wanted)
    if (w == sums.played || w == sums.all || w == sent_checksum(path, sums)) return w;
  return std::nullopt;
}

}  // namespace shooters_edge::net
