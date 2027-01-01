// Recorded games opened and read frame by frame (demo.hpp): the wrappings peeled (a packed file, a
// game's own archive or packing (demo_archive.hpp), a series, the replay file), then each game
// module asked whether the recording is of its format (client_module.hpp's demo_begin, then
// demo_begin_last for the formats told only by their first bytes), and its reader asked for each
// frame.
//
// ge:summary The demo file opened: wrappings peeled, the game's reader picked, its frames read
// ge:keywords open_demo next_frame demo_series_next detect gzip dzip series ged demo_begin_last
// ge:skill shooter
// ge:test tests/shooters_edge_demo_test.cpp
#include "shooters_edge/client/demos/demo.hpp"

#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/demos/demo_embed.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/demos/part_clock.hpp"
#include "shooters_edge/client/module/client_module.hpp"

#include <algorithm>
#include <cstring>

#include "replay/keys_trail.hpp"
#include "replay/merge.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"

namespace shooters_edge::client {

int demo_series_next(Demo& d, std::string& error) {
  if (d.series == nullptr || d.series_at + 1 >= d.series->entries.size()) return 0;
  std::shared_ptr<const DemoSeries> series = d.series;
  size_t at = d.series_at + 1;
  // Of a match's views, the next level's first: the others of this level show the same moments.
  if (series->views())
    while (at < series->entries.size() && series->level_of[at] == series->level_of[d.series_at])
      at++;
  if (at >= series->entries.size()) return 0;
  const DemoFormat format = d.state.format;
  Demo next;
  if (!open_demo(series->entries[at], next, error, d.state.module)) {
    error = "the series' recording " + std::to_string(at + 1) + ", " + series->names[at] +
            ", does not open: " + error;
    return -1;
  }
  if ((next.state.format == DemoFormat::q2) != (format == DemoFormat::q2)) {
    error = "the series' recording " + std::to_string(at + 1) + ", " + series->names[at] +
            ", is of another game, so the series stops here";
    return -1;
  }
  next.track = d.track;
  next.series = std::move(series);
  next.series_at = at;
  d = std::move(next);
  return 1;
}

bool open_demo(std::vector<uint8_t> bytes, Demo& out, std::string& error,
               const ClientModule* loaded) {
  std::vector<const ClientModule*> modules;  // the loaded game's, then the others in their order
  if (loaded != nullptr) modules.push_back(loaded);
  for (const ClientModule* m : client_modules())
    if (m != loaded) modules.push_back(m);
  out = Demo{};
  if (ge::vfs::wrapping_of(bytes) != ge::vfs::Wrapping::none) {
    ge::vfs::Unpacked u;
    if (!ge::vfs::unpack_one(std::move(bytes), u, error, demo_name)) {
      error = "the demo does not unpack: " + error;
      return false;
    }
    bytes = std::move(u.bytes);
    out.layers = std::move(u.layers);
    out.inner_name = std::move(u.name);
    out.truncated = u.truncated;
  }
  // A game's own archive (on its own or inside one above): the demo written back.
  if (const DemoArchive* archive = demo_archive_of(bytes); archive != nullptr) {
    std::vector<uint8_t> plain;
    std::string name;
    if (!archive->unpack(bytes, plain, name, error, demo_name)) {
      error = "the demo does not unpack: " + error;
      return false;
    }
    bytes = std::move(plain);
    out.archive = archive->word;
    out.inner_name = std::move(name);
  }
  if (const DemoPacking* packing = demo_packing_of(bytes); packing != nullptr) {
    std::vector<uint8_t> plain;
    std::string cut;
    if (!packing->unpack(bytes, plain, cut)) {
      error = std::move(cut);
      return false;
    }
    out.truncated = out.truncated || !cut.empty();
    bytes = std::move(plain);
    out.archive = packing->word;
  }
  if (ge::replay::is_series(bytes)) {  // a demo series (.geds): its first recording, the rest kept
    ge::replay::SeriesView view;
    if (!ge::replay::read_series(bytes, view, error)) {
      error = "the demo series does not open: " + error;
      return false;
    }
    if (view.entries.empty()) {
      error = "the demo series holds no whole recording" +
              (view.cut.empty() ? std::string() : " (" + view.cut + ")");
      return false;
    }
    auto series = std::make_shared<DemoSeries>();
    series->title = ge::replay::meta_get(view.meta, ge::replay::kSeriesTitle);
    series->cut = view.cut;
    for (const ge::replay::SeriesEntry& e : view.entries) {
      series->names.push_back(e.name);
      series->entries.emplace_back(e.bytes.begin(), e.bytes.end());
    }
    ge::replay::MergedViews merged;
    std::string not_views;
    if (ge::replay::read_views(view, merged, not_views) &&
        merged.views.size() == series->entries.size())
      for (const ge::replay::ViewEntry& v : merged.views) series->level_of.push_back(v.level);
    std::vector<ge::vfs::Wrapping> layers = std::move(out.layers);
    const bool truncated = out.truncated || !view.cut.empty();
    if (!open_demo(series->entries[0], out, error, loaded)) {
      error = "the series' first recording, " + series->names[0] + ", does not open: " + error;
      return false;
    }
    out.layers = std::move(layers);
    out.truncated = out.truncated || truncated;
    out.series = std::move(series);
    out.series_at = 0;
    return true;
  }
  // What it says of itself inside is no part of it (demo_embed.hpp).
  bytes.resize(demo_own_bytes(bytes).size());
  std::vector<std::pair<std::string, std::string>> q2_info;  // kQ2InfoMeta's keys
  if (ge::replay::is_stream(bytes)) {  // the replay file version 2 (.ged): back to the recording
    std::string no_keys;
    if (auto keys = ge::replay::find_input(bytes, {}, no_keys))
      out.keys = std::make_shared<const ge::replay::InputTrack>(std::move(*keys));
    for (const auto& [key, value] : ge::replay::ged_meta(bytes))
      if (key == kQ2InfoMeta && value.find('\t') != std::string::npos)
        q2_info.emplace_back(value.substr(0, value.find('\t')), value.substr(value.find('\t') + 1));
    std::vector<uint8_t> plain;
    std::string cut;
    BroadcastClock clock;
    if (unpack_demo(bytes, plain, cut, &clock)) {
      if (out.keys != nullptr) {  // by the clock the recording goes by
        auto keys = std::make_shared<ge::replay::InputTrack>(*out.keys);
        for (ge::replay::TimedCommand& c : keys->commands) c.time_ms += clock.ahead_ms(c.time_ms);
        out.keys = std::move(keys);
      }
      bytes = std::move(plain);
      out.truncated = out.truncated || !cut.empty();
    } else {
      ge::replay::StreamReader r;  // whole, but of a game this build has not?
      std::string no_header;
      const bool strange = ge::replay::read_stream_header(bytes, r, no_header) &&
                           !r.header.game.empty() && module_of_recordings(r.header.game) == nullptr;
      // Not a recording packed whole: a match a server kept, when a module reads its game's.
      int taken = 0;
      for (const ClientModule* m : modules)
        if (taken == 0 && m->demo_unwrap != nullptr) taken = m->demo_unwrap(bytes, out, error);
      if (taken <= 0) out.other_game = strange;
      if (taken < 0) return false;
      if (taken == 0) {
        error = "the replay file does not open: " + cut;
        return false;
      }
    }
    out.replay_v2 = true;
  }
  for (const ClientModule* m : modules)  // a module's own container: the view it plays
    if (m->demo_unwrap != nullptr) {
      const int unwrapped = m->demo_unwrap(bytes, out, error);
      if (unwrapped < 0) return false;
      if (unwrapped > 0) break;
    }
  // A voice recording's header (demo.hpp) is a module's to take off, after the formats of the
  // games' own that a header never wraps.
  const bool voiced =
      bytes.size() >= kVoiceHeader && std::equal(kVoiceMagic, kVoiceMagic + 4, bytes.begin());
  const ClientModule* begun = nullptr;  // a game module's own format
  if (!voiced)
    for (const ClientModule* m : modules)
      if (m->demo_begin != nullptr && m->demo_begin(bytes, out)) {
        begun = m;
        break;
      }
  if (begun != nullptr) {
    out.q2_info_base = std::move(q2_info);  // its server's, as the replay file kept them
    out.state.serverinfo = out.q2_info_base;
  } else {
    for (const ClientModule* m : modules)  // the formats told by their first bytes only
      if (m->demo_begin_last != nullptr) {
        const int taken = m->demo_begin_last(bytes, out, error);
        if (taken < 0) return false;
        if (taken > 0) {
          out.last_reader = m;
          out.state.module = m;  // the recording is that game's
          break;
        }
      }
    if (out.last_reader == nullptr) {
      error = "the file is not";
      const char* sep = " ";
      for (const ClientModule* m : modules)
        if (m->demo_words != nullptr) {
          error += std::string(sep) + m->demo_words;
          sep = ", nor ";
        }
      if (*sep == ' ') error += " a recording of a game this build plays";
      out.other_game = out.replay_v2;  // ours, and whole: a game left out of this build
      return false;
    }
  }
  out.state.players.resize(32);
  out.bytes = std::move(bytes);
  return true;
}

bool open_own_demo(const ClientModule& game, std::vector<uint8_t> bytes, Demo& out,
                   std::string& error) {
  if (!open_demo(std::move(bytes), out, error, &game)) return false;
  if (out.state.module == &game) return true;
  error = "This recording is of another game. Choose that game to watch it.";  // its own assets
  out = Demo{};
  out.other_game = true;
  return false;
}

DemoRead next_frame(Demo& d, std::string& error) {
  if (d.ended) return DemoRead::end;
  // A Quake II multiview recording follows the player `track` names (`demo_track`), from here.
  if ((!d.multiview_source.empty() || d.eyes_source != nullptr) && d.track >= 0 &&
      d.track != d.state.player && (d.framed || d.state.frames > 0) && d.state.module != nullptr &&
      d.state.module->demo_follow != nullptr) {
    std::string why;
    if (!d.state.module->demo_follow(d, d.track, why)) d.track = d.state.player;  // not in the game
  }
  d.state.started.clear();
  d.state.stopped.clear();
  d.state.voice.clear();
  d.state.prints.clear();
  d.state.frags_set.clear();
  d.state.names_set.clear();
  d.state.effects.clear();
  d.state.commands.clear();
  d.state.centre.clear();
  d.state.set_angles = 0;
  d.state.aim_bend = -1;
  if (d.state.module != nullptr && d.state.module->demo_next != nullptr)
    return d.state.module->demo_next(d, error);
  // A reader set up by hand (a live server's stream read as its recording) names only its format:
  // the first module that reads formats by their first bytes reads it.
  if (d.last_reader == nullptr)
    for (const ClientModule* m : client_modules())
      if (m->demo_next_last != nullptr) {
        d.last_reader = m;
        d.state.module = m;
        break;
      }
  if (d.last_reader != nullptr) return d.last_reader->demo_next_last(d, error);
  error = "the recording was not begun by any game's reader";
  return DemoRead::error;
}

}  // namespace shooters_edge::client
