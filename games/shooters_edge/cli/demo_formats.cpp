// Shooter's Edge's demo writers and view readers (demo_formats.hpp).
//
// ge:summary Shooter's Edge's demo writers and view readers over the modules' and converters' cuts
// ge:keywords demo-format view-reader se_demo_formats se_view_readers kept-answer extension
// ge:skill agent-interface replay
// ge:test tests/shooters_edge_demo_formats_test.cpp
#include "shooters_edge/cli/demo_formats.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "replay/stream.hpp"
#include "shooters_edge/client/demos/demo_convert.hpp"
#include "shooters_edge/client/demos/demo_export.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_timeline.hpp"
#include "shooters_edge/client/demos/demo_trim.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "vfs/unpack.hpp"

namespace shooters_edge::cli {

namespace {

namespace rp = ge::replay;
using Bytes = std::span<const uint8_t>;

// Which file an answer was worked out for: where its bytes are and a sum over them.
struct Seen {
  const uint8_t* at = nullptr;
  size_t size = 0;
  uint64_t sum = 0;
  bool operator==(const Seen&) const = default;
};
Seen seen(Bytes b) {
  uint64_t h = 1469598103934665603ULL;
  for (const uint8_t c : b) h = (h ^ c) * 1099511628211ULL;
  return {b.data(), b.size(), h};
}

std::string extension_of(const std::string& name) {
  const size_t dot = name.rfind('.');
  return dot == std::string::npos ? std::string() : name.substr(dot + 1);
}

// A cut of one file: every piece, whose answers `levels`, `players` and `write` read.
struct Cut {
  Seen of;
  std::string extension;  // the format the pieces are in
  bool ok = false;
  std::string error;
  std::vector<net::DemoPiece> pieces;
};

std::vector<rp::ExportLevel> levels_of(const Cut& cut) {
  std::vector<rp::ExportLevel> out;
  for (const net::DemoPiece& p : cut.pieces)
    if (p.level == static_cast<int>(out.size())) out.push_back({p.map, 0});
  return out;
}

bool players_of(const Cut& cut, int level, std::vector<rp::ExportPlayer>& out, std::string& error) {
  if (!cut.ok) {
    error = cut.error;
    return false;
  }
  for (const net::DemoPiece& p : cut.pieces)
    if (p.level == level) out.push_back({p.player, p.player_name, false});
  return true;
}

bool piece_of(const Cut& cut, int level, int32_t player, rp::ExportedDemo& out,
              std::string& error) {
  if (!cut.ok) {
    error = cut.error;
    return false;
  }
  for (const net::DemoPiece& p : cut.pieces) {
    if (p.level != level || p.player != player) continue;
    out.bytes = p.bytes;
    return true;
  }
  error = "player " + std::to_string(player) + " has no view of that level";
  return false;
}

// A GAME MODULE'S REPLAY FILE: the first module whose hook takes the bytes cuts them.
const Cut& module_cut(Bytes ged) {
  static Cut cut;
  const Seen now = seen(ged);
  if (cut.of == now) return cut;
  cut = Cut{};
  cut.of = now;
  for (const net::NetModule* m : net::net_modules()) {
    if (m->demo_export == nullptr) continue;
    cut.pieces.clear();
    cut.error.clear();
    const int done = m->demo_export(ged, -1, cut.pieces, cut.error);
    if (done <= 0 || cut.pieces.empty()) continue;
    cut.ok = true;
    cut.extension = extension_of(cut.pieces.front().name);
    return cut;
  }
  cut.error = "no game module's replay file";
  return cut;
}

// Its own when a module cut it: a module's hook cannot tell another game's replay file from a
// damaged one of its own, so a file no module cuts is left to the next format.
bool module_mine(Bytes ged) { return module_cut(ged).ok; }

bool module_extensions(Bytes ged, std::vector<std::string>& out, std::string& error) {
  const Cut& cut = module_cut(ged);
  if (!cut.ok) error = cut.error;
  if (cut.ok) out.push_back(cut.extension);
  return cut.ok;
}

bool module_levels(Bytes ged, std::vector<rp::ExportLevel>& out, std::string& error) {
  const Cut& cut = module_cut(ged);
  if (!cut.ok) error = cut.error;
  if (cut.ok) out = levels_of(cut);
  return cut.ok;
}

bool module_players(Bytes ged, int level, std::vector<rp::ExportPlayer>& out, std::string& error) {
  return players_of(module_cut(ged), level, out, error);
}

bool module_write(Bytes ged, int level, int32_t player, std::string_view extension,
                  rp::ExportedDemo& out, std::string& error) {
  const Cut& cut = module_cut(ged);
  if (cut.ok && !extension.empty() && extension != cut.extension) {
    error = "this game's recordings are written as ." + cut.extension + " alone";
    return false;
  }
  return piece_of(cut, level, player, out, error);
}

// A MULTIVIEW RECORDING, packed or plain: a view a player through the converters, in the format
// the extension names (the usual one when it names none).
bool target_of(const std::vector<uint8_t>& file, std::string_view extension, client::DemoFormat& to,
               std::string& error) {
  client::DemoFormat from{};
  if (!client::export_source(file, from, error)) return false;
  if (!client::export_target(from, to)) {
    error = "the recording holds one view already";
    return false;
  }
  if (extension.empty()) return true;
  if (!client::format_of_name("x." + std::string(extension), to) ||
      !client::convert_supported(from, to)) {
    error = "a " + client::format_words(from) + " is not written as ." + std::string(extension);
    return false;
  }
  return true;
}

const Cut& classic_cut(Bytes ged, std::string_view extension) {
  static Cut cut;
  const Seen now = seen(ged);
  const std::vector<uint8_t> file(ged.begin(), ged.end());
  client::DemoFormat to{};
  std::string error;
  const bool named = target_of(file, extension, to, error);
  const std::string ext = named ? client::plain_extension(to).substr(1) : std::string(extension);
  if (cut.of == now && cut.extension == ext) return cut;
  cut = Cut{};
  cut.of = now;
  cut.extension = ext;
  cut.error = error;
  std::vector<client::ExportedView> views;
  if (!named || !client::export_views(file, -1, to, views, cut.error)) return cut;
  cut.ok = true;
  for (client::ExportedView& v : views) {
    net::DemoPiece& piece = cut.pieces.emplace_back();
    piece.name = std::move(v.name);
    piece.map = std::move(v.map);
    piece.level = v.level;
    piece.player = v.player;
    piece.player_name = std::move(v.player_name);
    piece.frames = v.frames;
    piece.bytes = std::move(v.bytes);
  }
  return cut;
}

bool classic_mine(Bytes ged) {
  const std::vector<uint8_t> file(ged.begin(), ged.end());
  client::DemoFormat from{}, to{};
  std::string error;
  return client::export_source(file, from, error) && client::export_target(from, to);
}

bool classic_extensions(Bytes ged, std::vector<std::string>& out, std::string& error) {
  const std::vector<uint8_t> file(ged.begin(), ged.end());
  client::DemoFormat from{}, to{};
  if (!client::export_source(file, from, error)) return false;
  if (!client::export_target(from, to)) {
    error = "the recording holds one view already";
    return false;
  }
  out.push_back(client::plain_extension(to).substr(1));
  if (to != client::DemoFormat::single &&
      client::convert_supported(from, client::DemoFormat::single))
    out.push_back(client::plain_extension(client::DemoFormat::single).substr(1));
  return true;
}

bool classic_levels(Bytes ged, std::vector<rp::ExportLevel>& out, std::string& error) {
  const Cut& cut = classic_cut(ged, "");
  if (!cut.ok) error = cut.error;
  if (cut.ok) out = levels_of(cut);
  return cut.ok;
}

bool classic_players(Bytes ged, int level, std::vector<rp::ExportPlayer>& out, std::string& error) {
  return players_of(classic_cut(ged, ""), level, out, error);
}

bool classic_write(Bytes ged, int level, int32_t player, std::string_view extension,
                   rp::ExportedDemo& out, std::string& error) {
  return piece_of(classic_cut(ged, extension), level, player, out, error);
}

// ONE PLAYER'S RECORDING AS A VIEW. The recording is unwrapped (a packed recording, an archive
// of one), read into its timeline, and packed as a replay file where it is not one yet.
bool plain_of(Bytes file, std::vector<uint8_t>& out) {
  std::vector<uint8_t> bytes(file.begin(), file.end());
  if (ge::vfs::wrapping_of(bytes) != ge::vfs::Wrapping::none) {
    ge::vfs::Unpacked u;
    std::string error;
    if (!ge::vfs::unpack_one(std::move(bytes), u, error)) return false;
    bytes = std::move(u.bytes);
  }
  out = std::move(bytes);
  return true;
}

struct Views {
  Seen of;
  bool ok = false;
  std::string error;
  std::vector<uint8_t> plain;
  std::vector<client::ViewMarks> timelines;
};

const Views& views_of(Bytes file) {
  static Views views;
  const Seen now = seen(file);
  if (views.of == now) return views;
  views = Views{};
  views.of = now;
  if (!plain_of(file, views.plain)) {
    views.error = "the file does not unpack";
    return views;
  }
  views.ok = client::demo_timelines(views.plain, views.timelines, views.error);
  return views;
}

bool view_mine(Bytes file) { return views_of(file).ok; }

bool view_read(Bytes file, std::vector<rp::ReadView>& out, std::string& error) {
  const Views& views = views_of(file);
  if (!views.ok) {
    error = views.error;
    return false;
  }
  for (const client::ViewMarks& t : views.timelines) {
    // A file through several levels gives a view a level: the level's own bytes, which must read
    // as that level and no more before they are packed.
    const bool whole = views.timelines.size() == 1;
    if (!whole) {
      std::vector<client::ViewMarks> again;
      std::string why;
      if (t.alone.empty() || !client::demo_timelines(t.alone, again, why) || again.size() != 1 ||
          again.front().map != t.map) {
        error = "the recording runs through " + std::to_string(views.timelines.size()) +
                " levels, and its level on " + t.map + " does not stand alone";
        out.clear();
        return false;
      }
    }
    const std::vector<uint8_t>& bytes = whole ? views.plain : t.alone;
    rp::ReadView& view = out.emplace_back();
    if (rp::is_stream(bytes)) {
      view.ged = bytes;
    } else if (!client::pack_demo(bytes, view.ged, error)) {
      out.clear();
      return false;
    }
    view.level = t.map;
    view.timeline.player = t.player;
    view.timeline.start_ms = t.start_ms;
    view.timeline.end_ms = t.end_ms;
    for (const client::TimelineClock& c : t.clock)
      view.timeline.clock.push_back({c.local_ms, c.server_ms});
    for (const client::TimelineEvent& e : t.events)
      view.timeline.events.push_back({e.local_ms, e.key});
    for (const client::TimelinePath& p : t.paths) {
      rp::SyncPath& path = view.timeline.paths.emplace_back();
      path.player = p.player;
      path.step = t.step;
      path.points.reserve(p.points.size());
      for (const client::TimelinePoint& at : p.points)
        path.points.push_back({at.local_ms, at.x, at.y, at.z});
    }
  }
  return true;
}

}  // namespace

std::vector<rp::DemoFormat> se_demo_formats() {
  return {{&module_mine, &module_extensions, &module_levels, &module_players, &module_write},
          {&classic_mine, &classic_extensions, &classic_levels, &classic_players, &classic_write}};
}

std::vector<rp::ViewReader> se_view_readers() {
  return {{&view_mine, &view_read, &client::trim_ged}};
}

}  // namespace shooters_edge::cli
