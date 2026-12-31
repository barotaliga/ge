// The matches a picture is made of and the scores drawn over it (demo_pictures.hpp).
//
// ge:summary Which demos and matches pictures are made of, their files' names, the board drawn
// ge:keywords demo-pictures pictures_asked picture_file read_pictured match-boards recorded-board
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_pictures_test.cpp
#include "shooters_edge/client/demos/demo_pictures.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>

#include "core/read_file.hpp"
#include "net/status.hpp"
#include "replay/merge.hpp"
#include "replay/metadata_index.hpp"
#include "replay/series.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/demos/demo_facts.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/menu/classic_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/recorded_board.hpp"
#include "ui/draw.hpp"
#include "ui/raster.hpp"
#include "vfs/browse.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace rp = ge::replay;

namespace {

// The endings of every demo this build's games read.
std::vector<std::string> demo_endings() {
  std::vector<std::string> out = {".geds"};
  for (const md::DemoReader& r : demo_metadata_readers())
    out.insert(out.end(), r.endings.begin(), r.endings.end());
  return out;
}

int64_t length_of(const std::vector<rp::RecordingFacts>& matches) {
  int64_t all = 0;
  for (const rp::RecordingFacts& f : matches) all += std::max<int64_t>(0, f.duration_ms);
  return all;
}

// The matches of one recording's bytes, added to `out`.
bool matches_of(std::vector<uint8_t> bytes, const std::string& name,
                const std::vector<md::DemoReader>& readers, std::vector<rp::RecordingFacts>& out,
                std::string& error) {
  md::Demo demo;
  if (md::read_demo(std::move(bytes), name, readers, demo) == md::Told::unknown) {
    error = "it is no recording of a game played here";
    return false;
  }
  std::vector<rp::RecordingFacts> all = match_facts(demo);
  out.insert(out.end(), std::make_move_iterator(all.begin()), std::make_move_iterator(all.end()));
  if (all.empty())
    error = demo.problems && !demo.problems->empty() ? demo.problems->front()
                                                     : "no match is played in it";
  return !all.empty();
}

// A match as a server's record, for the board a game lays out for one.
ge::net::Status record_of(const rp::RecordingFacts& f) {
  ge::net::Status s;
  s.map = f.map;
  s.mode = f.mode;
  s.phase = ge::net::StatusPhase::intermission;
  for (const rp::RecordedPlayer& p : f.players) {
    ge::net::StatusPlayer& row = s.players.emplace_back();
    row.name = p.name;
    row.team = p.team;
    row.score = p.score == rp::kNoFigure ? 0 : p.score;
    row.ping_ms = static_cast<uint16_t>(std::clamp(p.ping, 0, 999));
    row.minutes = static_cast<uint16_t>(std::clamp(p.minutes, 0, 999));
    row.flags = p.spectator ? ge::net::kPlayerSpectator : uint8_t{0};
    row.top = p.top;
    row.bottom = p.bottom;
  }
  for (const rp::RecordedTeam& t : f.teams)
    s.teams.push_back({.name = t.name, .score = t.score == rp::kNoFigure ? 0 : t.score});
  return s;
}

}  // namespace

bool pictures_asked(const fs::path& from, const fs::path& out, std::vector<PicturedDemo>& asked,
                    std::string& error) {
  std::error_code ec;
  if (fs::is_regular_file(from, ec)) {
    asked.push_back({from, (out.empty() ? from.parent_path() : out) / from.filename()});
    return true;
  }
  if (!fs::is_directory(from, ec)) {
    error = "there is no demo or folder " + from.string();
    return false;
  }
  const std::vector<std::string> endings = demo_endings();
  constexpr auto kPast = fs::directory_options::skip_permission_denied;
  for (fs::recursive_directory_iterator it(from, kPast, ec), end; !ec && it != end;
       it.increment(ec)) {
    std::error_code none;
    if (!it->is_regular_file(none) || !ge::vfs::named_as(it->path().filename().string(), endings))
      continue;
    const fs::path below = it->path().lexically_relative(from);
    asked.push_back({it->path(), (out.empty() ? from : out) / below});
  }
  if (ec) error = from.string() + ": " + ec.message();
  std::ranges::sort(asked, {}, &PicturedDemo::demo);
  return !ec;
}

fs::path picture_file(const PicturedDemo& of, size_t n, size_t of_matches,
                      std::string_view ending) {
  std::string name = of.stem.string();
  if (of_matches > 1) name += "-" + std::to_string(n + 1);
  return name.append(ending);
}

bool read_pictured(const fs::path& demo, std::vector<rp::RecordingFacts>& matches,
                   std::string& error) {
  std::vector<uint8_t> bytes;
  if (!ge::core::read_file(demo.string(), bytes)) {
    error = "it can't be opened";
    return false;
  }
  const std::string name = demo.filename().generic_string();
  const std::vector<md::DemoReader> readers = demo_metadata_readers();
  if (!rp::is_series(bytes)) return matches_of(std::move(bytes), name, readers, matches, error);
  rp::SeriesView series;
  if (!rp::read_series(bytes, series, error)) return false;
  // Several players' views of one match are that match once, by the view that saw most of it.
  rp::MergedViews views;
  std::string no_views;
  const bool merged =
      rp::read_views(series, views, no_views) && views.views.size() == series.entries.size();
  std::vector<rp::RecordingFacts> level;
  for (size_t i = 0; i < series.entries.size(); i++) {
    const rp::SeriesEntry& e = series.entries[i];
    std::vector<rp::RecordingFacts> in;
    std::string why;
    if (!matches_of({e.bytes.begin(), e.bytes.end()}, e.name + ".ged", readers, in, why))
      error = e.name + ": " + why;
    if (length_of(in) > length_of(level) || level.empty()) level = std::move(in);
    if (merged && i + 1 < views.views.size() && views.views[i + 1].level == views.views[i].level)
      continue;
    matches.insert(matches.end(), std::make_move_iterator(level.begin()),
                   std::make_move_iterator(level.end()));
    level.clear();
  }
  return !matches.empty();
}

MatchBoards::MatchBoards(const GameAdapter& game, const SearchPath& files)
    : pictures_(load_classic_pictures(files, false, {}, &game)) {
  const menu::OwnLook* look = game.menu != nullptr ? game.menu(game).look : nullptr;
  if (look != nullptr && look->lists != nullptr) {
    look_ = menu::load_look(*look,
                            [&files](std::string_view path, std::vector<uint8_t>& store) {
                              return ge::classic::content::find_art(files, path, store);
                            },
                            {});
    if (look_ != nullptr) art_ = look->lists(look_.get());
  } else {
    art_ = &pictures_.menu;
  }
  pack_ = read_board_pack(game, files, pictures_.menu.glyphs);
}

bool MatchBoards::draw(const rp::RecordingFacts& f, ge::ui::Image& picture) const {
  ge::ui::DrawList list;
  list.begin(picture.width, picture.height);
  const ge::ui::Rect all{0, 0, static_cast<float>(picture.width),
                         static_cast<float>(picture.height)};
  std::vector<rp::RecordingName> unread;  // nobody points at a picture
  if (!(art_ != nullptr && menu::draw_recorded_board(list, all, *art_, f, -1, unread)) &&
      !draw_board(list, pack_, record_of(f), all))
    return false;
  ge::ui::render(list, picture);
  return true;
}

}  // namespace shooters_edge::client
