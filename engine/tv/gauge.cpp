// A recording read through by its game and summed (gauge.hpp).
//
// ge:summary The stretches a game reads summed into a recording's game, map and length
// ge:keywords tv gauge recording length sum
// ge:skill net
// ge:test tests/tv_station_test.cpp
#include "tv/gauge.hpp"

#include <optional>
#include <utility>
#include <vector>

namespace ge::tv {

namespace {

// Every stretch the game reads, in order; nothing when one fails (`why` says).
std::optional<std::vector<GaugePart>> read_parts(const Gauge& g, std::string& why) {
  std::vector<GaugePart> parts;
  for (;;) {
    if (!g.part(parts.emplace_back(), why)) return std::nullopt;
    switch (g.advance(why)) {
      case Advance::next:
        break;
      case Advance::last:
        return parts;
      case Advance::broken:
        return std::nullopt;
    }
  }
}

}  // namespace

namespace {

// The totals of the stretches: the length summed, the game and map of the first.
Gauged summed(std::vector<GaugePart>& parts) {
  Gauged g{std::move(parts.front().game), std::move(parts.front().map), 0};
  double seconds = 0;
  for (const GaugePart& p : parts) seconds += p.seconds;
  g.length_ms = static_cast<int64_t>(seconds * 1000.0);
  return g;
}

}  // namespace

bool gauge_recording(const Gauge& g, std::span<const uint8_t> bytes, Gauged& out,
                     std::string& why) {
  std::optional<std::vector<GaugePart>> parts;
  if (g.open(bytes, why)) parts = read_parts(g, why);
  out = parts ? summed(*parts) : Gauged{};
  if (out.length_ms > 0) return true;
  if (parts) why = "the recording holds no frames; record it again or take it off the list";
  return false;
}

}  // namespace ge::tv
