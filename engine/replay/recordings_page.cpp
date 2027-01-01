// The recordings page without its look: what is found and in which place, the row kept while the
// library reads on, the presses of the list, the lines typed on, the board, the folders and the
// columns.
//
// ge:summary The recordings page's state: the search, places, the kept row, presses, folders
// ge:keywords demos-page recordings-page search typing folders places menu_demo_sort
// ge:keywords menu_demo_columns tags favourite
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#include "replay/recordings_page.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iterator>
#include <utility>

#include "replay/recordings_page_state.hpp"

namespace ge::replay {

namespace {

constexpr size_t kMostWords = 120, kMostTags = 200;  // bytes of the search line, of tags and note
constexpr int64_t kStoppedAfterMs = 10'000, kBackMs = 3'000;
// The orders O turns through.
constexpr std::array<int32_t, 11> kOrders{-kByDate,  kByDate,  kByName,      -kByName,
                                          kByMap,    -kBySize, kBySize,      -kByLength,
                                          kByLength, -kBySeen, -kByFavourite};

console::CvarSpec order_spec() {
  return {
      .name = "menu_demo_sort",
      .fallback = "-2",
      .flags = console::kArchive,
      .help = "The order DEMOS lists the recordings in.",
      .kind = console::CvarKind::integer,
      .min = -kRecordingOrders,
      .max = kRecordingOrders,
      .values =
          "-2: newest first (the default); 2: oldest first; 1: by name; 3: smallest "
          "first; 4: by map; 5: shortest first; -6: watched last first; -7: "
          "favourites first; N: any of these with its sign turned lists it the other way round"};
}

console::CvarSpec columns_spec() {
  return {.name = "menu_demo_columns",
          .fallback = "date who score mode map",
          .flags = console::kArchive,
          .help = "The columns DEMOS has, from the left. One left out is hidden.",
          .kind = console::CvarKind::text,
          .values = "TEXT: date, who, score, mode and map with spaces between, in any order"};
}

bool hit(const ui::Rect& r, ui::Vec2 at) { return r.w > 0 && r.contains(at.x, at.y); }

// The box under the pointer, `none` when there is none.
size_t under(const std::vector<ui::Rect>& boxes, const RecordingsInput& in, size_t none) {
  if (in.pointer_moved || in.click)
    for (size_t k = 0; k < boxes.size(); k++)
      if (hit(boxes[k], in.pointer)) return k;
  return none;
}

bool lies_in(const std::string& path, const std::string& folder) {
  if (folder.empty() || !path.starts_with(folder)) return false;
  const auto mark = [](char c) { return c == '/' || c == '\\'; };
  return mark(folder.back()) || (path.size() > folder.size() && mark(path[folder.size()]));
}

}  // namespace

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

int64_t RecordingsPage::State::goes_on_at(const RecordingFacts& f) const {
  const RecordingMark* m = marks() != nullptr ? marks()->find(f) : nullptr;
  if (m == nullptr || m->finished || m->watched_ms < kStoppedAfterMs) return 0;
  return m->watched_ms - kBackMs;
}

// One list's rows that answer. A match recorded more than once is one row, by its best recording in
// the place asked, whichever of them answered.
std::vector<RecordingsPage::State::Found> RecordingsPage::State::find_in(Found::In in) const {
  std::vector<Found> out;
  const Place& place = places[place_at];
  const bool theirs = in == Found::In::net;
  if (in == Found::In::packed ? !(place.folder.empty() && place.site.empty()) : place.packed)
    return out;
  if (in == Found::In::read && !place.site.empty()) return out;
  const RecordingRows& rows = rows_of({0, in});
  const auto in_place = [&](uint32_t row) {
    return (place.folder.empty() || lies_in(rows[row].path, place.folder)) &&
           (!theirs || listed(rows[row], place));
  };
  std::vector<bool> told_of(rows.groups.all.size());
  for (const RecordingHit& h :
       search_recordings(rows, words, order, player_today(), marks(), mine())) {
    uint32_t row = h.row;
    if (const int32_t copies = rows.groups.copies_of[h.row]; copies >= 0) {
      const auto group = static_cast<size_t>(copies);
      if (told_of[group]) continue;
      const std::vector<uint32_t>& all = rows.groups.all[group].rows;
      const auto best = std::find_if(all.begin(), all.end(), in_place);
      if (best == all.end()) continue;
      told_of[group] = true;
      row = *best;
    } else if (!in_place(row)) {
      continue;
    }
    out.push_back({row, in, h.row, h.how});
  }
  return out;
}

// The list again, the row the player picked still picked wherever it went: a recording fetched from
// the net is its file from then on. Till he picks one it is the first, whatever comes in over it.
void RecordingsPage::State::find() {
  std::string kept = at < found.size() ? facts(found[at]).path : std::string();
  if (setup.net != nullptr)
    if (std::string file = setup.net->file_of(kept); !file.empty()) kept = std::move(file);
  const std::vector<Found> here = find_in(Found::In::read), theirs = find_in(Found::In::net),
                           shipped_ones = find_in(Found::In::packed);
  found.clear();
  found.reserve(here.size() + theirs.size() + shipped_ones.size());
  const auto row = [&](const Found& f) -> const Recording& { return *rows_of(f).list[f.by]; };
  std::merge(here.begin(), here.end(), theirs.begin(), theirs.end(), std::back_inserter(found),
             [&](const Found& a, const Found& b) {
               if (a.how != b.how) return a.how < b.how;
               const auto x = mark(a), y = mark(b);
               return stands_before(row(a), row(b), order, x.get(), y.get());
             });
  found.insert(found.end(), shipped_ones.begin(), shipped_ones.end());
  found_words = words;
  found_order = order;
  found_marks = marks() != nullptr ? marks()->number() : 0;
  at = std::min(at, found.empty() ? 0 : found.size() - 1);
  if (!held) at = 0;
  if (kept.empty() || !held) return;
  if (const size_t i = place_of(kept); i < found.size()) at = i;
}

void RecordingsPage::State::find_again() {
  at = top = 0;
  held = false;
  found.clear();
  find();
}

void RecordingsPage::State::list_folders() {
  folders.clear();
  if (setup.settings != nullptr)
    for (const std::string& f : setup.settings->own) folders.push_back({f, true});
  if (setup.cvars != nullptr)
    if (const console::Cvar* c = setup.cvars->find("demo_folders"))
      for (std::string& f : folder_words(c->value)) folders.push_back({std::move(f), false});
  if (setup.net != nullptr)
    for (const NetSite& s : setup.net->sites())
      folders.push_back({.path = s.shown, .site = true, .says = says_of(s)});
  folder_at = std::min(folder_at, folders.size() + (setup.net != nullptr ? 1 : 0));
}

// Everything, each folder, and what the game ships; the place listed stays when it is still there.
void RecordingsPage::State::list_places() {
  const Place was = place_at < places.size() ? places[place_at] : Place{};
  places.assign(1, {.name = "ALL DEMOS", .folder = ""});
  list_folders();
  for (const Folder& f : folders) {
    if (f.site) {
      places.push_back({.name = f.path, .folder = "", .site = f.path});
      continue;
    }
    const std::filesystem::path path(f.path);
    const std::string name = (path.has_filename() ? path : path.parent_path()).filename().string();
    places.push_back({.name = name.empty() ? f.path : name, .folder = f.path});
  }
  if (shipped->size() > 0)
    places.push_back({.name = "THE GAME'S OWN", .folder = "", .packed = true});
  place_at = 0;
  for (size_t i = 0; i < places.size(); i++)
    if (places[i].folder == was.folder && places[i].packed == was.packed &&
        places[i].site == was.site)
      place_at = i;
}

void RecordingsPage::State::list_columns() {
  if (!column_rows.empty() && columns_text == columns_read) return;
  columns_read = columns_text;
  column_rows = read_columns(columns_text);
  columns.clear();
  for (const ColumnRow& c : column_rows)
    if (c.shown) columns.push_back(c.column);
}

void RecordingsPage::State::keep_columns() {
  const std::string text = write_columns(column_rows);
  if (setup.cvars != nullptr) setup.cvars->set("menu_demo_columns", text, console::Source::local);
  columns_text = text;
  // A hidden column keeps its place in the list while the player arranges them.
  columns_read = text;
  columns.clear();
  for (const ColumnRow& c : column_rows)
    if (c.shown) columns.push_back(c.column);
}

RecordingsPage::RecordingsPage() : st_(std::make_unique<State>()) {
  st_->list_places();
  st_->list_columns();
}
RecordingsPage::~RecordingsPage() = default;

void RecordingsPage::add_settings(console::Cvars& cvars) {
  cvars.bind(order_spec(), &st_->order);
  cvars.bind(columns_spec(), &st_->columns_text);
}
const RecordingFacts& RecordingsPage::chosen() const { return st_->chosen; }
RecordingStart RecordingsPage::start() const { return st_->start; }
const std::string& RecordingsPage::pick_from() const { return st_->pick_from; }
const std::vector<std::string>& RecordingsPage::problems() const { return st_->faults; }
RecordingsView RecordingsPage::view() const { return st_->view; }
size_t RecordingsPage::count() const { return st_->found.size(); }
size_t RecordingsPage::selected() const { return st_->at; }
const RecordingFacts& RecordingsPage::row(size_t i) const { return st_->facts(st_->found[i]); }
const RecordingFacts* RecordingsPage::selection() const { return st_->picked(); }
const std::string& RecordingsPage::words() const { return st_->words; }
const std::string& RecordingsPage::tag_words() const { return st_->tag_words; }
bool RecordingsPage::typing() const {
  return st_->focus == State::Focus::search || st_->focus == State::Focus::tags ||
         st_->focus == State::Focus::address;
}
bool RecordingsPage::tagging() const { return st_->focus == State::Focus::tags; }
bool RecordingsPage::on_folders() const { return st_->focus == State::Focus::folders; }
std::string RecordingsPage::place() const { return st_->places[st_->place_at].name; }
const std::string& RecordingsPage::note() const { return st_->note; }
const std::vector<RecordingsPage::Folder>& RecordingsPage::folders() const { return st_->folders; }
size_t RecordingsPage::folder_selected() const { return st_->folder_at; }
const std::vector<RecordingsPage::ColumnRow>& RecordingsPage::column_rows() const {
  return st_->column_rows;
}
size_t RecordingsPage::column_selected() const { return st_->column_at; }
LibraryState RecordingsPage::library_state() const {
  return st_->setup.library != nullptr ? st_->setup.library->state() : LibraryState{};
}
std::string RecordingsPage::plain(std::string_view name) const {
  return st_->plain ? st_->plain(name) : std::string(name);
}

namespace {
std::shared_ptr<const RecordingRows> rows_of_packed(std::vector<RecordingFacts> packed,
                                                    const PlainName& plain) {
  std::vector<RecordingRef> rows;
  rows.reserve(packed.size());
  for (RecordingFacts& f : packed) rows.push_back(make_recording(std::move(f), plain, 0));
  return make_rows(std::move(rows), 1);
}
}  // namespace

void RecordingsPage::open(RecordingsSetup setup) {
  State& st = *st_;
  st.found.clear();
  st.setup = std::move(setup);
  st.plain = st.setup.library != nullptr ? st.setup.library->plain_name() : PlainName{};
  st.shipped = rows_of_packed(std::exchange(st.setup.packed, {}), st.plain);
  st.read = make_rows({}, 0);
  st.words.clear();
  st.note.clear();
  st.side = RecordingsSide::scores;
  st.told = nullptr;
  st.at = 0;
  st.held = false;
  st.wish = {};
  st.ask_net();
  st.show(RecordingsView::list);
  st.list_places();
  st.find();
  refresh();
}

void RecordingsPage::set_packed(std::vector<RecordingFacts> packed) {
  State& st = *st_;
  st.take_rows(st.shipped, rows_of_packed(std::move(packed), st.plain));
  st.list_places();
  st.find();
  st.build_side();
}

void RecordingsPage::say(std::string words) { st_->note = std::move(words); }

// One of the lists replaced, the row picked still picked: it is looked up in the old one first.
void RecordingsPage::State::take_rows(std::shared_ptr<const RecordingRows>& list,
                                      std::shared_ptr<const RecordingRows> now) {
  const std::string kept = at < found.size() ? facts(found[at]).path : std::string();
  list = std::move(now);
  found.clear();
  find();
  if (!held) return;
  if (const size_t i = place_of(kept); i < found.size()) at = i;
}

void RecordingsPage::refresh() {
  State& st = *st_;
  st.list_columns();
  st.take_copied();
  st.take_net();
  bool stale = st.found_words != st.words || st.found_order != st.order ||
               (st.marks() != nullptr && st.marks()->number() != st.found_marks);
  if (st.setup.library != nullptr) {
    auto now = st.setup.library->rows();
    if (now->number != st.read->number) {
      st.take_rows(st.read, std::move(now));
      stale = false;
    }
  }
  if (stale) st.find();
  st.build_side();
}

RecordingsResult RecordingsPage::input(const RecordingsInput& in) {
  refresh();
  State& st = *st_;
  if (in.pointer_moved || in.click) {
    st.pointer = in.pointer;
    st.been_over = true;
  }
  if (const RecordingsResult out = st.grant(); out != RecordingsResult::none) return out;
  if (steps(in) || in.accept || in.back || in.click || !in.typed.empty()) st.note.clear();
  RecordingsResult out = RecordingsResult::none;
  switch (st.view) {
    case RecordingsView::board:
      out = st.press_board(in);
      break;
    case RecordingsView::folders:
      out = st.focus == State::Focus::address ? st.press_address(in) : st.press_folders(in);
      break;
    case RecordingsView::columns:
      st.press_columns(in);
      break;
    case RecordingsView::list:
      out = typing() ? st.press_line(in) : st.press_list(in);
      break;
  }
  st.build_side();
  return out;
}

RecordingsResult RecordingsPage::State::play(const Found& f, RecordingStart from) {
  const RecordingFacts& facts_of = facts(f);
  if (facts_of.read == ReadState::refused) {
    note = facts_of.why.empty() ? "This demo cannot be read." : facts_of.why;
    return RecordingsResult::none;
  }
  if (wants_file(facts_of, 0, from)) return RecordingsResult::none;
  std::string why;
  if (setup.check && !setup.check(facts_of, why)) {
    note = why.empty() ? "This demo cannot be played." : why;
    return RecordingsResult::none;
  }
  chosen = facts_of;
  start = std::move(from);
  chosen_copies = {chosen};
  if (f.in == Found::In::read)
    for (const uint32_t row : copies(f))
      if (row != f.row) chosen_copies.push_back((*read)[row]);
  return RecordingsResult::play;
}

RecordingsResult RecordingsPage::State::play_picked(bool from_start) {
  if (at >= found.size()) return RecordingsResult::none;
  held = true;
  return play(found[at], {.from_ms = from_start ? 0 : goes_on_at(facts(found[at]))});
}

void RecordingsPage::State::show(RecordingsView v) {
  view = v;
  focus = Focus::rows;
  boxes = {};
  top = line_top = 0;
  scrolls = false;
}

// What acts on the row picked, by its letter. SPACE is one.
RecordingsResult RecordingsPage::State::press_letter(char letter) {
  const RecordingFacts* f = picked();
  const auto side_key = [&](RecordingsSide s) {
    open_side(side == s ? RecordingsSide::scores : s);
    return RecordingsResult::none;
  };
  const auto kept = f != nullptr ? mark(found[at]) : nullptr;
  const bool favourite = kept != nullptr && kept->favourite;
  if (letter >= 'A' && letter <= 'Z') letter = static_cast<char>(letter - 'A' + 'a');
  // All but these are about the row picked.
  held = held || (letter != 'f' && letter != 'c' && letter != 'o');
  // These read the file itself.
  if (f != nullptr && ((letter == 'h' && has_side(RecordingsSide::moments)) ||
                       (letter == 'p' && has_side(RecordingsSide::players)) || letter == 'x' ||
                       (letter == 'v' && setup.films.make)))
    if (wants_file(*f, letter)) return RecordingsResult::none;
  switch (letter) {
    case ' ':
      if (f != nullptr) show(RecordingsView::board);
      break;
    case 'f':
      focus = Focus::search;
      break;
    case 'b':
      return play_picked(true);
    case 'c':
      show(RecordingsView::columns);
      column_at = 0;
      break;
    case 'o': {
      const auto now = std::find(kOrders.begin(), kOrders.end(), order);
      const size_t next = now == kOrders.end() ? 0 : static_cast<size_t>(now - kOrders.begin()) + 1;
      order = kOrders[next % kOrders.size()];
      if (setup.cvars != nullptr)
        setup.cvars->set("menu_demo_sort", std::to_string(order), console::Source::local);
      find();
      break;
    }
    case 'h':
      return side_key(RecordingsSide::moments);
    case 'p':
      return side_key(RecordingsSide::players);
    case 'm':
      return side_key(RecordingsSide::record);
    case 'g':
      return side_key(RecordingsSide::together);
    case 'x':
      return side_key(RecordingsSide::share);
    case 'l':
      if (f != nullptr && marks() != nullptr &&
          !change_mark(found[at], [on = !favourite](RecordingMark& m) { m.favourite = on; }))
        note = marks()->trouble();
      break;
    case 't':
      if (f == nullptr || marks() == nullptr) break;
      tag_words.clear();
      if (const auto m = mark(found[at])) {
        for (const std::string& t : m->tags) tag_words += '#' + t + ' ';
        tag_words += m->note;
      }
      focus = Focus::tags;
      break;
    case 'v':
      if (f == nullptr || !setup.films.make) break;
      if (const RecordingFilm::State s = film_of(*f).state;
          s == RecordingFilm::State::waiting || s == RecordingFilm::State::making) {
        if (setup.films.stop) setup.films.stop(*f);
      } else {
        make_film(*f, {});
      }
      break;
    case 'e':
      if (f == nullptr || !setup.reveal) break;
      if (const std::string file = film_of(*f).file; !file.empty()) setup.reveal(file);
      break;
    default:
      break;
  }
  return RecordingsResult::none;
}

RecordingsResult RecordingsPage::State::press_list(const RecordingsInput& in) {
  if (in.folders || (in.click && hit(boxes.folders, in.pointer)) ||
      (focus == Focus::folders && in.accept)) {
    list_folders();
    show(RecordingsView::folders);
    folder_at = folders.size();
    return RecordingsResult::none;
  }
  if (in.relist && setup.library != nullptr) setup.library->refresh();
  if (in.relist && setup.net != nullptr) setup.net->ask_again();
  if (in.click && hit(boxes.search, in.pointer)) {
    focus = Focus::search;
    return RecordingsResult::none;
  }
  if (in.click)
    for (const auto& [head, box] : boxes.heads) {
      if (!hit(box, in.pointer)) continue;
      const RecordingColumn column = head;  // `show` throws the boxes away
      show(RecordingsView::columns);
      column_at =
          static_cast<size_t>(std::find_if(column_rows.begin(), column_rows.end(),
                                           [&](const ColumnRow& r) { return r.column == column; }) -
                              column_rows.begin());
      return RecordingsResult::none;
    }
  if (in.click)
    if (const RecordingName* name = name_under(in.pointer)) return play_name(*name);
  if (in.click)
    if (const int moment = moment_under(in.pointer); moment >= 0) return play_moment(moment);
  if (in.click && hit(boxes.scores, in.pointer)) return press_letter(' ');
  if (!in.typed.empty()) return press_letter(in.typed.front());
  const size_t pointed = under(boxes.rows, in, boxes.rows.size());
  const bool on_row = pointed < boxes.rows.size() && pointed + top < found.size();
  if (side != RecordingsSide::scores && !(on_row && in.click)) {
    if (in.back) {
      open_side(RecordingsSide::scores);
      return RecordingsResult::none;
    }
    return press_side(in);
  }
  if (in.back) {
    if (words.empty()) return RecordingsResult::leave;
    words.clear();
    find();
    return RecordingsResult::none;
  }
  if (in.remove && !words.empty()) {
    words.clear();
    find();
    return RecordingsResult::none;
  }
  const bool turned = in.click && hit(boxes.place, in.pointer);
  if (in.left || in.right || turned) {
    const size_t n = places.size();
    const bool on = turned ? in.pointer.x >= boxes.place.x + boxes.place.w / 2 : in.right;
    place_at = (place_at + (on ? 1 : n - 1)) % n;
    find();
    return RecordingsResult::none;
  }
  if (in.up && focus == Focus::folders) {
    focus = Focus::search;
  } else if (in.up && at == 0) {
    focus = Focus::folders;
  } else if (in.down && focus == Focus::folders) {
    focus = Focus::rows;
  } else if (steps(in)) {
    at = stepped(at, found.size(), in, fits);
    held = true;
    focus = Focus::rows;
  }
  if (on_row && in.click) {
    const bool again = at == pointed + top;
    at = pointed + top;
    held = true;
    focus = Focus::rows;
    if (again) return play_picked(false);
  }
  return in.accept ? play_picked(false) : RecordingsResult::none;
}

// The search as it is typed, or the tags and the note of the row picked.
RecordingsResult RecordingsPage::State::press_line(const RecordingsInput& in) {
  const bool tags = focus == Focus::tags;
  std::string& line = tags ? tag_words : words;
  if (tags && (in.accept || in.back)) {
    const RecordingFacts* f = picked();
    if (in.accept && f != nullptr && marks() != nullptr) {
      std::vector<std::string> kept;
      std::string rest;
      size_t from = 0;
      while (from < line.size()) {
        const size_t end = std::min(line.find(' ', from), line.size());
        const std::string word = line.substr(from, end - from);
        from = end + 1;
        if (word.size() > 1 && word[0] == '#')
          kept.push_back(word.substr(1));
        else if (!word.empty() && word != "#")
          rest += (rest.empty() ? "" : " ") + word;
      }
      if (!change_mark(found[at], [&](RecordingMark& m) {
            m.tags.clear();
            change_tags(m.tags, kept);
            m.note = rest;
          }))
        note = marks()->trouble();
    }
    focus = Focus::rows;
    return RecordingsResult::none;
  }
  if (in.back) {
    if (words.empty()) {
      focus = Focus::rows;
    } else {
      words.clear();
      find();
    }
    return RecordingsResult::none;
  }
  if (!tags && (in.accept || in.down)) {
    focus = Focus::rows;
    return RecordingsResult::none;
  }
  if (!tags && in.click && !hit(boxes.search, in.pointer)) {
    focus = Focus::rows;
    return press_list(in);
  }
  if (in.remove) line.clear();
  if (in.erase) drop_letter(line);
  for (const char c : in.typed)
    if (static_cast<unsigned char>(c) >= ' ' && line.size() < (tags ? kMostTags : kMostWords))
      line += c;
  if (words != found_words) find_again();
  return RecordingsResult::none;
}

RecordingsResult RecordingsPage::State::press_board(const RecordingsInput& in) {
  if (in.accept) return play_picked(false);
  if (in.click)
    if (const RecordingName* name = name_under(in.pointer)) return play_name(*name);
  if (in.back || in.click || in.typed == " ") {
    const size_t was = at;
    show(RecordingsView::list);
    at = was;
  } else if (steps(in)) {
    line_top = stepped(line_top, line_top + 1000, in, 10);  // `first_line` holds it to the lines
  }
  return RecordingsResult::none;
}

RecordingsResult RecordingsPage::State::press_folders(const RecordingsInput& in) {
  if (in.back || in.folders) {
    show(RecordingsView::list);
    list_places();
    find();
    return RecordingsResult::none;
  }
  const size_t pointed = under(boxes.rows, in, boxes.rows.size());
  const size_t all = folders.size() + (setup.net != nullptr ? 2 : 1);
  const bool on_row = pointed < boxes.rows.size() && pointed + top < all;
  folder_at = stepped(folder_at, all, in, fits);
  if (on_row) folder_at = pointed + top;
  const bool a_folder = folder_at < folders.size();
  const bool go = in.accept || (in.click && on_row);
  if (a_folder && folders[folder_at].own && (go || in.remove)) {
    note = "The game's own folder is always searched.";
    return RecordingsResult::none;
  }
  if (folder_at > folders.size() || (a_folder && folders[folder_at].site)) {
    if (in.remove && a_folder) {
      setup.net->remove_site(folder_at - (folders.size() - sites()));
      list_folders();
    } else if (go) {
      address = a_folder ? folders[folder_at].path : std::string();
      focus = Focus::address;
      known_at = SIZE_MAX;
      if (!a_folder && !setup.net->known().empty())
        note = "UP and DOWN go through sites with demos.";
    }
    return RecordingsResult::none;
  }
  if (in.remove && a_folder && setup.cvars != nullptr) {
    remove_recording_folder(*setup.cvars, folder_at - own_folders());
    list_folders();
    return RecordingsResult::none;
  }
  if (!go) return RecordingsResult::none;
  pick_from = a_folder ? folders[folder_at].path : std::string();
  return RecordingsResult::pick_folder;
}

void RecordingsPage::State::press_columns(const RecordingsInput& in) {
  if (in.back || in.typed == "c" || in.typed == "C") {
    show(RecordingsView::list);
    return;
  }
  const size_t pointed = under(boxes.rows, in, boxes.rows.size());
  const bool on_row = pointed < boxes.rows.size() && pointed + top < column_rows.size();
  column_at = stepped(column_at, column_rows.size(), in, 1);
  if (on_row) column_at = pointed + top;
  if (in.left && column_at > 0) {
    std::swap(column_rows[column_at], column_rows[column_at - 1]);
    column_at--;
    keep_columns();
  } else if (in.right && column_at + 1 < column_rows.size()) {
    std::swap(column_rows[column_at], column_rows[column_at + 1]);
    column_at++;
    keep_columns();
  } else if (in.accept || (in.click && on_row)) {
    if (column_rows[column_at].shown && columns.size() == 1) {
      note = "One column stays.";
      return;
    }
    column_rows[column_at].shown = !column_rows[column_at].shown;
    keep_columns();
  }
}

size_t RecordingsPage::State::own_folders() const {
  return static_cast<size_t>(
      std::count_if(folders.begin(), folders.end(), [](const Folder& f) { return f.own; }));
}

void RecordingsPage::folder_picked(const std::string& path) {
  State& st = *st_;
  if (path.empty() || st.setup.cvars == nullptr) return;
  if (st.folder_at < st.folders.size() && st.folders[st.folder_at].site) return;
  const bool taken =
      st.folder_at < st.folders.size()
          ? change_recording_folder(*st.setup.cvars, st.folder_at - st.own_folders(), path)
          : add_recording_folder(*st.setup.cvars, path);
  st.note = taken ? "" : "That folder is in the list already.";
  st.list_folders();
}

namespace {
// `top` moved so that `at` is among the `fits` rows drawn of `all`.
void keep_in_view(size_t& top, size_t at, size_t all, size_t fits) {
  if (at < top) top = at;
  if (at >= top + fits) top = at + 1 - fits;
  top = std::min(top, all > fits ? all - fits : 0);
}
}  // namespace

size_t RecordingsPage::first_row(size_t fits) {
  State& st = *st_;
  st.fits = std::max<size_t>(1, fits);
  switch (st.view) {
    case RecordingsView::folders:
      keep_in_view(st.top, st.folder_at, st.folders.size() + (st.setup.net != nullptr ? 2 : 1),
                   st.fits);
      break;
    case RecordingsView::columns:
      keep_in_view(st.top, st.column_at, st.column_rows.size(), st.fits);
      break;
    default:
      keep_in_view(st.top, st.at, st.found.size(), st.fits);
      break;
  }
  return st.top;
}

size_t RecordingsPage::first_side_row(size_t fits) {
  State& st = *st_;
  st.side_fits = std::max<size_t>(1, fits);
  keep_in_view(st.side_top, st.side_at, st.side_rows.size(), st.side_fits);
  return st.side_top;
}

bool RecordingsPage::map_behind(ui::DrawList& out, const ui::Rect& box,
                                const RecordingFacts& facts) const {
  if (facts.map.empty() || !st_->setup.map_picture) return false;
  out.push_clip(box);
  const bool drew = st_->setup.map_picture(out, box, facts.map);
  out.pop_clip();
  return drew;
}

size_t RecordingsPage::first_line(size_t all, size_t fits) {
  st_->scrolls = all > fits;
  st_->line_top = std::min(st_->line_top, all > fits ? all - fits : 0);
  return st_->line_top;
}

void RecordingsPage::take_boxes(Boxes boxes) {
  if (st_->view ==
      RecordingsView::list)  // the columns' own list tells what the rows' had no room for
    for (ColumnRow& c : st_->column_rows)
      c.no_room =
          std::find(boxes.no_room.begin(), boxes.no_room.end(), c.column) != boxes.no_room.end();
  st_->names_of = st_->picked() != nullptr ? st_->picked()->path : std::string();
  st_->boxes = std::move(boxes);
}

}  // namespace ge::replay
