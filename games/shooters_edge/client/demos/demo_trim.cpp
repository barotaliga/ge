// ge:summary Finds a stretch's whole frames, keeps the last words, and repacks a cut replay file
// ge:keywords trim cut trim_ged trim_range lastwords start repack
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_trim_test.cpp
#include "shooters_edge/client/demos/demo_trim.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

#include "replay/series.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/demos/demo_timeline.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

bool trim_range(const std::vector<uint8_t>& recording, int64_t from_ms, int64_t to_ms,
                TrimRange& out, std::string& error) {
  Demo d;
  if (!open_demo(recording, d, error)) return false;
  out = {};
  out.format = d.state.format;
  double began = 0;
  int64_t last_at = 0;
  bool open = false, whole = false;
  std::string broke;  // a recording that breaks off holds what came before
  for (int64_t frame = 0; !whole && next_frame(d, broke) == DemoRead::frame; frame++) {
    const DemoState& s = d.state;
    if (s.map.empty()) continue;
    if (!open || level_starts_at(s.time, began, last_at)) began = s.time;
    const int64_t at = std::llround((s.time - began) * 1000.0);
    if (open && at < last_at) continue;  // a clock that stepped back
    if (!open || at <= from_ms) {
      out.first = from_ms > 0 ? frame : 0;
      out.clock_s = s.time;
      out.cut.from_ms = at;
    }
    open = true;
    out.last = frame;
    out.end_s = s.time;
    out.cut.to_ms = last_at = at;
    whole = at >= to_ms;
  }
  if (open && out.cut.to_ms > out.cut.from_ms) return true;
  error = open ? "nothing of it was recorded then" : "it holds no level";
  return false;
}

void LastWords::drop(std::string_view about) {
  std::erase_if(said_, [&](const auto& s) { return s.first == about; });
}

void LastWords::say(std::string_view about, std::span<const uint8_t> message) {
  if (!about.empty()) drop(about);
  said_.emplace_back(about, std::vector<uint8_t>(message.begin(), message.end()));
}

std::vector<std::vector<uint8_t>> LastWords::blocks(size_t most) const {
  std::vector<std::vector<uint8_t>> out;
  for (const auto& [about, m] : said_) {
    if (out.empty() || (!out.back().empty() && out.back().size() + m.size() > most))
      out.emplace_back();
    out.back().insert(out.back().end(), m.begin(), m.end());
  }
  return out;
}

bool trim_ged(std::span<const uint8_t> ged, int64_t from_ms, int64_t to_ms,
              std::vector<uint8_t>& out, ge::replay::TrimCut& cut, std::string& error) {
  std::vector<uint8_t> recording;
  if (!unpack_demo(ged, recording, error)) return false;
  Demo d;
  if (!open_demo(recording, d, error)) return false;
  const ClientModule* module = d.state.module;
  if (module == nullptr || module->demo_trim == nullptr) {
    error = "a recording of this kind cannot be cut";
    return false;
  }
  TrimRange range;
  if (!trim_range(recording, from_ms, to_ms, range, error)) return false;
  std::vector<uint8_t> shorter;
  if (!module->demo_trim(recording, range, shorter, error)) return false;
  // What its recorder wrote of it, the moment it began moved on; the rest is read from the shorter
  // recording again as it is packed.
  DemoPackOptions options;
  const int64_t later_s = (range.cut.from_ms + 500) / 1000;
  for (const auto& [key, value] : ge::replay::ged_meta(ged)) {
    if (key == "title" || key == "tag") options.meta.emplace_back(key, value);
    if (key == "start")
      options.meta.emplace_back(key, std::to_string(std::atoll(value.c_str()) + later_s));
  }
  if (DemoSelf self = demo_self(ged); self.says) {
    options.told.title = std::move(self.told.title);
    options.told.tags = std::move(self.told.tags);
    if (self.told.start) options.told.start = date_moved(*self.told.start, later_s);
  }
  // The date inside the game's own format is the cut's too.
  const std::string_view text{reinterpret_cast<const char*>(shorter.data()), shorter.size()};
  if (const size_t at = ge::classic::find_recorded_start(text); at < text.size()) {
    const std::string date = options.told.start.value_or(
        date_moved(text.substr(at, ge::classic::kRecordedDate), later_s));
    if (date.size() == ge::classic::kRecordedDate && date.back() == 'Z')
      std::ranges::copy(date, shorter.begin() + static_cast<std::ptrdiff_t>(at));
  }
  out.clear();
  if (!pack_demo(shorter, out, error, options)) return false;
  cut = range.cut;
  return true;
}

}  // namespace shooters_edge::client
