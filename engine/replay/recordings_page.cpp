// The page without its look: what is found, the row kept while the library reads on, the presses of
// the three views, and the player's folders.
//
// ge:summary The recordings page's state: the search, the kept row, presses, folders, texts
// ge:keywords demos-page recordings-page search typing folders board-order menu_demo_sort
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#include "replay/recordings_page.hpp"

#include <algorithm>
#include <numeric>

#include "replay/demo_name.hpp"
#include "replay/recordings_page_state.hpp"

namespace ge::replay {

namespace {

constexpr size_t kMostWords = 80;  // bytes of the search line

console::CvarSpec order_spec() {
  return {.name = "menu_demo_sort",
          .fallback = "-2",
          .flags = console::kArchive,
          .help = "The order DEMOS lists the recordings in.",
          .kind = console::CvarKind::integer,
          .min = -kRecordingOrders,
          .max = kRecordingOrders,
          .values =
              "-2: newest first (the default); 2: oldest first; 1: by name; 3: smallest "
              "first; 4: by map; 5: shortest first; -6: watched last first; -7: "
              "favourites first; a minus turns any of them round"};
}

std::string two(int n) { return (n < 10 ? "0" : "") + std::to_string(n); }

// A letter's last byte, or the whole of one written in several.
void drop_letter(std::string& s) {
  while (!s.empty()) {
    const auto c = static_cast<unsigned char>(s.back());
    s.pop_back();
    if ((c & 0xC0) != 0x80) return;
  }
}

size_t stepped(size_t at, size_t count, const RecordingsInput& in, size_t page) {
  if (count == 0) return 0;
  auto to = static_cast<int64_t>(at) + (in.down ? 1 : 0) - (in.up ? 1 : 0) + in.wheel;
  if (in.page_down) to += static_cast<int64_t>(page);
  if (in.page_up) to -= static_cast<int64_t>(page);
  if (in.home) to = 0;
  if (in.end) to = static_cast<int64_t>(count) - 1;
  return static_cast<size_t>(std::clamp<int64_t>(to, 0, static_cast<int64_t>(count) - 1));
}

bool steps(const RecordingsInput& in) {
  return in.up || in.down || in.page_up || in.page_down || in.home || in.end || in.wheel != 0;
}

}  // namespace

const RecordingFacts& RecordingsPage::State::facts(const Found& f) const {
  return (f.packed ? *shipped : *read)[f.row];
}

// The list again, the row picked still picked wherever it went.
void RecordingsPage::State::find() {
  const std::string kept = at < found.size() ? facts(found[at]).path : std::string();
  found.clear();
  const int64_t today = player_today();
  for (const RecordingHit& h : search_recordings(*shipped, words, order, today))
    found.push_back({h.row, true});
  for (const RecordingHit& h : search_recordings(*read, words, order, today))
    found.push_back({h.row, false});
  found_words = words;
  found_order = order;
  at = std::min(at, found.empty() ? 0 : found.size() - 1);
  if (kept.empty()) return;
  for (size_t i = 0; i < found.size(); i++)
    if (facts(found[i]).path == kept) at = i;
}

void RecordingsPage::State::list_folders() {
  folders.clear();
  if (setup.settings != nullptr)
    for (const std::string& f : setup.settings->own) folders.push_back({f, true});
  if (setup.cvars != nullptr)
    if (const console::Cvar* c = setup.cvars->find("demo_folders"))
      for (std::string& f : folder_words(c->value)) folders.push_back({std::move(f), false});
  folder_at = std::min(folder_at, folders.size());
}

RecordingsPage::RecordingsPage() : st_(std::make_unique<State>()) {}
RecordingsPage::~RecordingsPage() = default;

void RecordingsPage::add_settings(console::Cvars& cvars) { cvars.bind(order_spec(), &st_->order); }
const RecordingFacts& RecordingsPage::chosen() const { return st_->chosen; }
const std::string& RecordingsPage::pick_from() const { return st_->pick_from; }
const std::vector<std::string>& RecordingsPage::problems() const { return st_->faults; }
RecordingsView RecordingsPage::view() const { return st_->view; }
size_t RecordingsPage::count() const { return st_->found.size(); }
size_t RecordingsPage::selected() const { return st_->at; }
const RecordingFacts& RecordingsPage::row(size_t i) const { return st_->facts(st_->found[i]); }
const RecordingFacts* RecordingsPage::selection() const {
  return st_->at < st_->found.size() ? &row(st_->at) : nullptr;
}
const std::string& RecordingsPage::words() const { return st_->words; }
bool RecordingsPage::typing() const { return st_->typing; }
const std::string& RecordingsPage::note() const { return st_->note; }
const std::vector<RecordingsPage::Folder>& RecordingsPage::folders() const { return st_->folders; }
size_t RecordingsPage::folder_selected() const { return st_->folder_at; }
LibraryState RecordingsPage::library_state() const {
  return st_->setup.library != nullptr ? st_->setup.library->state() : LibraryState{};
}
std::string RecordingsPage::plain(std::string_view name) const {
  return st_->plain ? st_->plain(name) : std::string(name);
}

void RecordingsPage::open(RecordingsSetup setup) {
  State& st = *st_;
  st.found.clear();
  st.setup = std::move(setup);
  st.plain = st.setup.library != nullptr ? st.setup.library->plain_name() : PlainName{};
  std::vector<RecordingRef> shipped;
  shipped.reserve(st.setup.packed.size());
  for (RecordingFacts& f : st.setup.packed)
    shipped.push_back(make_recording(std::move(f), st.plain, 0));
  st.setup.packed.clear();
  st.shipped = make_rows(std::move(shipped), 1);
  st.read = make_rows({}, 0);
  st.view = RecordingsView::list;
  st.words.clear();
  st.typing = false;
  st.note.clear();
  st.boxes.clear();
  st.at = st.top = 0;
  st.find();
  refresh();
}

void RecordingsPage::refresh() {
  State& st = *st_;
  bool stale = st.found_words != st.words || st.found_order != st.order;
  if (st.setup.library != nullptr) {
    auto now = st.setup.library->rows();
    if (now->number != st.read->number) {
      // The kept row is looked up in the old list, so that one goes last.
      const std::string kept = st.at < st.found.size() ? row(st.at).path : std::string();
      st.read = std::move(now);
      st.found.clear();
      st.find();
      for (size_t i = 0; i < st.found.size(); i++)
        if (row(i).path == kept) st.at = i;
      stale = false;
    }
  }
  if (stale) st.find();
}

RecordingsResult RecordingsPage::input(const RecordingsInput& in) {
  refresh();
  State& st = *st_;
  if (steps(in) || in.accept || in.back || !in.typed.empty()) st.note.clear();
  size_t under = st.boxes.size();
  if (in.pointer_moved || in.click)
    for (size_t k = 0; k < st.boxes.size(); k++)
      if (st.boxes[k].contains(in.pointer.x, in.pointer.y)) under = k;
  const bool pointed = under < st.boxes.size();
  switch (st.view) {
    case RecordingsView::board:
      return st.press_board(in);
    case RecordingsView::folders:
      return st.press_folders(in, pointed ? under + st.top : st.folders.size() + 1);
    default:
      return st.press_list(in, pointed ? under + st.top : st.found.size());
  }
}

RecordingsResult RecordingsPage::State::play() {
  if (at >= found.size()) return RecordingsResult::none;
  const RecordingFacts& f = facts(found[at]);
  if (f.read == ReadState::refused) {
    note = f.why.empty() ? "This demo cannot be read." : f.why;
    return RecordingsResult::none;
  }
  std::string why;
  if (setup.check && !setup.check(f, why)) {
    note = why.empty() ? "This demo cannot be played." : why;
    return RecordingsResult::none;
  }
  chosen = f;
  return RecordingsResult::play;
}

void RecordingsPage::State::show(RecordingsView v) {
  view = v;
  typing = false;
  boxes.clear();
  top = 0;
}

RecordingsResult RecordingsPage::State::press_list(const RecordingsInput& in, size_t pointed) {
  if (in.folders) {
    list_folders();
    show(RecordingsView::folders);
    return RecordingsResult::none;
  }
  if (in.relist && setup.library != nullptr) setup.library->refresh();
  if (in.back) {
    if (words.empty()) return RecordingsResult::leave;
    words.clear();
    typing = false;
    find();
    return RecordingsResult::none;
  }
  if (in.remove || in.erase || !in.typed.empty()) {
    if (in.remove) words.clear();
    if (in.erase) drop_letter(words);
    for (const char c : in.typed) {
      if (c == ' ' && !typing) {
        if (at < found.size()) show(RecordingsView::board);
        break;
      }
      if (static_cast<unsigned char>(c) < ' ' || words.size() >= kMostWords) continue;
      words += c;
      typing = true;
    }
    if (words != found_words) {
      at = top = 0;
      found.clear();  // another question: its first answer is picked, not the old row
      find();
    }
    return RecordingsResult::none;
  }
  if (steps(in)) {
    at = stepped(at, found.size(), in, fits);
    typing = false;
  }
  if (pointed < found.size()) {
    at = pointed;
    if (in.click) return play();
  }
  return in.accept ? play() : RecordingsResult::none;
}

RecordingsResult RecordingsPage::State::press_board(const RecordingsInput& in) {
  if (in.accept) return play();
  if (in.back || in.typed == " ") {
    show(RecordingsView::list);
  } else if (steps(in)) {
    at = stepped(at, found.size(), in, 10);
  }
  return RecordingsResult::none;
}

RecordingsResult RecordingsPage::State::press_folders(const RecordingsInput& in, size_t pointed) {
  if (in.back || in.folders) {
    show(RecordingsView::list);
    return RecordingsResult::none;
  }
  folder_at = stepped(folder_at, folders.size() + 1, in, fits);
  if (pointed <= folders.size()) folder_at = pointed;
  const bool a_folder = folder_at < folders.size();
  if (a_folder && folders[folder_at].own && (in.accept || in.remove)) {
    note = "The game's own folder is always searched.";
    return RecordingsResult::none;
  }
  if (in.remove && a_folder && setup.cvars != nullptr) {
    remove_recording_folder(*setup.cvars, folder_at - own_folders());
    list_folders();
    return RecordingsResult::none;
  }
  if (!in.accept && !(in.click && pointed <= folders.size())) return RecordingsResult::none;
  pick_from = a_folder ? folders[folder_at].path : std::string();
  return RecordingsResult::pick_folder;
}

size_t RecordingsPage::State::own_folders() const {
  return static_cast<size_t>(
      std::count_if(folders.begin(), folders.end(), [](const Folder& f) { return f.own; }));
}

void RecordingsPage::folder_picked(const std::string& path) {
  State& st = *st_;
  if (path.empty() || st.setup.cvars == nullptr) return;
  const bool taken =
      st.folder_at < st.folders.size()
          ? change_recording_folder(*st.setup.cvars, st.folder_at - st.own_folders(), path)
          : add_recording_folder(*st.setup.cvars, path);
  st.note = taken ? "" : "That folder is in the list already.";
  st.list_folders();
}

size_t RecordingsPage::first_row(size_t fits) {
  State& st = *st_;
  st.fits = std::max<size_t>(1, fits);
  const bool folders = st.view == RecordingsView::folders;
  const size_t sel = folders ? st.folder_at : st.at;
  const size_t all = folders ? st.folders.size() + 1 : st.found.size();
  if (sel < st.top) st.top = sel;
  if (sel >= st.top + st.fits) st.top = sel + 1 - st.fits;
  st.top = std::min(st.top, all > st.fits ? all - st.fits : 0);
  return st.top;
}

void RecordingsPage::take_rows(std::vector<ui::Rect> boxes) { st_->boxes = std::move(boxes); }

std::vector<size_t> board_order(const RecordingFacts& f) {
  std::vector<size_t> out(f.players.size());
  std::iota(out.begin(), out.end(), size_t{0});
  const auto team_rank = [&](const RecordedPlayer& p) {
    if (!f.teamplay) return size_t{0};
    size_t ahead = 0;
    const auto mine = std::find_if(f.teams.begin(), f.teams.end(),
                                   [&](const RecordedTeam& t) { return t.name == p.team; });
    if (mine == f.teams.end()) return f.teams.size();
    for (auto t = f.teams.begin(); t != f.teams.end(); ++t)
      if (t->score > mine->score || (t->score == mine->score && t < mine)) ahead++;
    return ahead;
  };
  std::stable_sort(out.begin(), out.end(), [&](size_t a, size_t b) {
    const RecordedPlayer &x = f.players[a], &y = f.players[b];
    if (x.spectator != y.spectator) return y.spectator;
    const size_t tx = team_rank(x), ty = team_rank(y);
    return tx != ty ? tx < ty : x.score > y.score;
  });
  return out;
}

std::string when_text(const RecordingFacts& f) {
  const DemoClock at = demo_clock(f.when_s(), local_utc_offset(f.when_s()));
  return std::to_string(at.year) + '-' + two(at.month) + '-' + two(at.day) + ' ' + two(at.hour) +
         ':' + two(at.minute);
}

std::string length_text(const RecordingFacts& f) {
  if (f.duration_ms < 0) return {};
  const int64_t s = f.duration_ms / 1000;
  return std::to_string(s / 60) + ':' + two(static_cast<int>(s % 60));
}

std::string sides_text(const RecordingFacts& f, const PlainName& plain, size_t most) {
  std::string out;
  size_t said = 0;
  const auto side = [&](const std::string& name, int32_t score) {
    if (said++ >= most) return;
    if (!out.empty()) out += "   ";
    out += plain ? plain(name) : name;
    if (score != kNoFigure) out += ' ' + std::to_string(score);
  };
  if (f.teams.empty()) {
    for (const size_t i : board_order(f))
      if (!f.players[i].spectator) side(f.players[i].name, f.players[i].score);
  } else {
    std::vector<RecordedTeam> best = f.teams;
    std::stable_sort(best.begin(), best.end(), [](const RecordedTeam& a, const RecordedTeam& b) {
      return a.score > b.score;
    });
    for (const RecordedTeam& t : best) side(t.name, t.score);
  }
  return said > most ? out + "   +" + std::to_string(said - most) : out;
}

}  // namespace ge::replay
