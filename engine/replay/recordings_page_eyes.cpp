// One match recorded more than once, on the recordings page: its row and how many views it has, the
// marks its files share, who of its players can be watched and in which file, the name under the
// pointer, and the list of those who recorded it.
//
// ge:summary The recordings page's joined matches: copies, views, whose eyes, the name clicked
// ge:keywords recordings-page demos-page joined-demos copies views perspective click-a-name
// ge:keywords lit-player recorder everybodys-view chosen_copies shared-marks
// ge:skill ui replay
// ge:test tests/replay_recordings_page_eyes_test.cpp
#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

#include "replay/recordings_page_state.hpp"

namespace ge::replay {

const std::vector<RecordingFacts>& RecordingsPage::chosen_copies() const {
  return st_->chosen_copies;
}
size_t RecordingsPage::views(size_t i) const { return st_->views(st_->found[i]); }
int RecordingsPage::lit_player() const { return st_->lit(); }

std::vector<uint32_t> RecordingsPage::State::copies(const Found& f) const {
  const RecordingGroups& groups = rows_of(f).groups;
  const int32_t group = groups.copies_of[f.row];
  return group < 0 ? std::vector<uint32_t>{f.row} : groups.all[static_cast<size_t>(group)].rows;
}

size_t RecordingsPage::State::views(const Found& f) const {
  const RecordingRows& rows = rows_of(f);
  std::vector<std::string_view> whose;
  for (const uint32_t row : copies(f)) {
    const std::string_view one = rows.list[row]->recorder;
    if (std::find(whose.begin(), whose.end(), one) == whose.end()) whose.push_back(one);
  }
  return whose.size();
}

size_t RecordingsPage::State::place_of(const std::string& path) const {
  for (size_t i = 0; i < found.size(); i++)
    if (facts(found[i]).path == path) return i;
  for (const Found::In in : {Found::In::read, Found::In::net, Found::In::packed}) {
    const RecordingRows& rows = rows_of({0, in});
    for (size_t row = 0; row < rows.size(); row++) {
      const int32_t group = rows.groups.copies_of[row];
      if (group < 0 || rows[row].path != path) continue;
      for (size_t i = 0; i < found.size(); i++)
        if (found[i].in == in && rows.groups.copies_of[found[i].row] == group) return i;
    }
  }
  return found.size();
}

std::unique_ptr<RecordingMark> RecordingsPage::State::mark(const Found& f) const {
  return marks() != nullptr ? marks()->of_row(rows_of(f), f.row) : nullptr;
}

// Kept with every file of the match that has a mark, and with the one listed: what the player takes
// off is off them all.
bool RecordingsPage::State::change_mark(const Found& f,
                                        const std::function<void(RecordingMark&)>& how) {
  const RecordingRows& rows = rows_of(f);
  bool kept = true;
  for (const uint32_t row : copies(f))
    if (row == f.row || marks()->find(rows[row]) != nullptr)
      kept = marks()->change(rows[row], how) && kept;
  return kept;
}

std::optional<RecordingsPage::State::Watched> RecordingsPage::State::watched(size_t player) const {
  if (picked() == nullptr || player >= picked()->players.size() ||
      picked()->players[player].spectator)
    return {};
  const Found& here = found[at];
  const RecordingRows& rows = rows_of(here);
  const std::string sought(plain_names(*rows.list[here.row], kFieldPlayers)[player]);
  if (sought.empty()) return {};
  const auto named_in = [&](uint32_t row) -> std::optional<std::string> {
    const std::vector<std::string_view> names = plain_names(*rows.list[row], kFieldPlayers);
    for (size_t i = 0; i < names.size(); i++)
      if (names[i] == sought && !rows[row].players[i].spectator) return rows[row].players[i].name;
    return {};
  };
  // What is still on the net is not here to be watched; the one picked would be fetched.
  std::vector<uint32_t> all = copies(here);
  std::erase_if(all, [&](uint32_t row) { return row != here.row && on_the_net(rows[row]); });
  for (const uint32_t row : all)
    if (rows.list[row]->recorder == sought)
      return Watched{{row, here.in, row}, named_in(row).value_or(rows[row].recorder)};
  for (const uint32_t row : all) {
    if (!rows[row].recorder.empty()) continue;
    if (std::optional<std::string> name = named_in(row))
      return Watched{{row, here.in, row}, std::move(*name)};
  }
  return {};
}

const RecordingName* RecordingsPage::State::name_under(ui::Vec2 where) const {
  if (picked() == nullptr || names_of != picked()->path) return nullptr;
  for (const RecordingName& n : boxes.names)
    if (n.at.w > 0 && n.at.contains(where.x, where.y)) return &n;
  return nullptr;
}

int RecordingsPage::State::lit() const {
  const bool shown = view == RecordingsView::board ||
                     (view == RecordingsView::list && side == RecordingsSide::scores);
  const RecordingName* name = shown && been_over ? name_under(pointer) : nullptr;
  return name != nullptr && watched(name->player) ? static_cast<int>(name->player) : -1;
}

RecordingsResult RecordingsPage::State::play_name(const RecordingName& name) {
  std::optional<Watched> w = watched(name.player);
  if (!w) return RecordingsResult::none;
  held = true;
  return play(w->in, {.who = std::move(w->name)});
}

const ShownPictures* RecordingsPage::pictures() const {
  const State& st = *st_;
  if (st.at >= st.found.size() || st.found[st.at].in != State::Found::In::read) return nullptr;
  return st.shelf.of(st.picked()->path);
}

int RecordingsPage::State::moment_under(ui::Vec2 where) const {
  if (view != RecordingsView::list || picked() == nullptr || names_of != picked()->path) return -1;
  for (size_t i = 0; i < boxes.moments.size(); i++)
    if (boxes.moments[i].contains(where.x, where.y)) return static_cast<int>(i);
  return -1;
}

int RecordingsPage::lit_moment() const {
  return st_->been_over ? st_->moment_under(st_->pointer) : -1;
}

// From a little before it, so that how it came about is seen too.
RecordingsResult RecordingsPage::State::play_moment(int moment) {
  constexpr int64_t kBefore = 5'000;
  const ShownPictures* all = shelf.of(picked()->path);
  if (all == nullptr || static_cast<size_t>(moment) >= all->moments.size())
    return RecordingsResult::none;
  held = true;
  const int64_t at_ms = all->moments[static_cast<size_t>(moment)].time_ms;
  return play(found[at], {.from_ms = std::max<int64_t>(at_ms - kBefore, 0)});
}

// A match with several views whose listed file is one player's own: everybody who can be watched,
// and true. That file's story knows no other eyes.
bool RecordingsPage::State::tell_recorders() {
  const RecordingFacts& f = *picked();
  if (f.recorder.empty() || views(found[at]) < 2) return false;
  for (const size_t i : board_order(f)) {
    const std::optional<Watched> w = watched(i);
    if (!w) continue;
    const RecordedPlayer& p = f.players[i];
    side_rows.push_back({p.score == kNoFigure ? "" : std::to_string(p.score),
                         plain ? plain(p.name) : p.name, plain ? plain(p.team) : p.team});
    side_acts.push_back({.kind = Act::Kind::eyes, .who = w->name, .found = w->in});
  }
  return true;
}

// `otherwise`, or his own recording of the match when it is there.
RecordingsPage::State::Act RecordingsPage::State::own_view(const std::string& name,
                                                           Act otherwise) const {
  const std::string sought = plain_letters(plain ? plain(name) : name);
  const RecordingRows& rows = rows_of(found[at]);
  for (const uint32_t row : copies(found[at]))
    if (!sought.empty() && rows.list[row]->recorder == sought && row != found[at].row)
      return {
          .kind = Act::Kind::eyes, .who = rows[row].recorder, .found = {row, found[at].in, row}};
  return otherwise;
}

}  // namespace ge::replay
