// The DEMOS page's list, search, places, folders and keys (demos_page.hpp).
//
// ge:summary The DEMOS page: what is listed, the search row, the places, the folders, the board
// ge:keywords demos page gather search places folders pick_folder play board keys menu_demo_sort
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include "shooters_edge/menu/demos_page.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <utility>

#include "console/console.hpp"
#include "replay/demo_name.hpp"
#include "replay/library_search.hpp"
#include "replay/library_settings.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
namespace gr = ge::replay;

// The orders O turns through: newest, oldest, by name, by size, watched last, favourites first.
constexpr std::array<int, 6> kOrders = {-2, 2, 1, -3, -gr::kBySeen, -gr::kByFavourite};

std::string folder_name(const std::string& path) {
  std::filesystem::path p(path);
  if (p.filename().empty()) p = p.parent_path();
  const std::string name = p.filename().string();
  return name.empty() ? path : name;
}

bool under(const std::string& path, const std::string& folder) {
  if (folder.empty() || !path.starts_with(folder)) return false;
  const char last = folder.back();
  if (last == '/' || last == '\\') return true;
  return path.size() > folder.size() && (path[folder.size()] == '/' || path[folder.size()] == '\\');
}

std::shared_ptr<const gr::RecordingRows> rows_of(std::vector<gr::RecordingFacts> demos) {
  std::vector<gr::RecordingRef> list;
  for (gr::RecordingFacts& f : demos) {
    const int64_t ahead = gr::local_utc_offset(f.when_s());
    list.push_back(gr::make_recording(std::move(f), ge::classic::plain_text, ahead));
  }
  return gr::make_rows(std::move(list), 0);
}

// "hub.example.org" of "hub:http://hub.example.org/".
std::string site_name(std::string s) {
  for (const std::string_view head :
       {"hub:", "relay:", "archive:", "github:", "http://", "https://"})
    if (s.starts_with(head)) s.erase(0, head.size());
  while (!s.empty() && s.back() == '/') s.pop_back();
  return s;
}

void drop_letter(std::string& s) {
  while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();
  if (!s.empty()) s.pop_back();
}

int hit(const std::vector<ui::Rect>& boxes, float x, float y) {
  for (size_t i = 0; i < boxes.size(); i++)
    if (boxes[i].contains(x, y)) return static_cast<int>(i);
  return -1;
}

}  // namespace

void DemosPage::add_cvars(ge::console::Console& con) {
  con_ = &con;
  con.cvars().bind(
      {.name = "menu_demo_sort",
       .fallback = "-2",
       .flags = ge::console::kArchive,
       .help = "The order DEMOS lists the recordings in.",
       .kind = ge::console::CvarKind::integer,
       .min = -gr::kRecordingOrders,
       .max = gr::kRecordingOrders,
       .values =
           "-2: newest first (the default); 2: oldest first; 1: by name, A to Z; -1: Z to A; "
           "3: smallest first; -3: largest first; 4: by map; 5: shortest first; -5: longest "
           "first; -6: watched last first; 6: watched last at the end; -7: favourites first; 7: "
           "favourites at the end; 0: by name"},
      &order_);
  columns_.bind(con);
}

void DemosPage::set_packed(std::vector<gr::RecordingFacts> demos) {
  const auto before = std::exchange(packed_, rows_of(std::move(demos)));  // listed yet
  gather(true);
}

void DemosPage::set_net_rows(std::vector<gr::RecordingFacts> demos) {
  const auto before = std::exchange(net_rows_, rows_of(std::move(demos)));
  gather(true);
}

void DemosPage::read_folders() {
  folders_.clear();
  if (!own_folder_.empty()) folders_.push_back({"GAME FOLDER", own_folder_, true});
  if (con_ != nullptr)
    if (const ge::console::Cvar* v = con_->cvars().find("demo_folders"); v != nullptr)
      for (const std::string& path : gr::folder_words(v->value))
        folders_.push_back({folder_name(path), path});
  if (net_.sites)
    for (const std::string& site : net_.sites())
      folders_.push_back({site_name(site), site, false, true});
  folders_.push_back({"ADD FOLDER", {}});
  if (net_.sites) folders_.push_back({"ADD FROM THE NET", {}, false, true});
  folder_at_ = std::clamp(folder_at_, 0, static_cast<int>(folders_.size()) - 1);
}

int DemosPage::folder_places() const {  // the ADD rows, last, are none
  return static_cast<int>(
      std::ranges::count_if(folders_, [](const DemoFolder& f) { return !f.path.empty(); }));
}

int DemosPage::places() const {
  return 1 + folder_places() + (packed_ != nullptr && packed_->size() > 0 ? 1 : 0);
}

std::string DemosPage::place_name() const {
  if (place_ <= 0) return "ALL DEMOS";
  if (place_ <= folder_places()) return folders_[static_cast<size_t>(place_ - 1)].name;
  return "IN THE GAME";
}

void DemosPage::turn_place(int by) {
  const int n = places();
  place_ = ((place_ + by) % n + n) % n;
  at_ = at_ < 0 ? at_ : 0;
  first_ = 0;
  note_.clear();
  gather();
}

void DemosPage::open() {
  opened_ = up_ = true;
  times_opened_++;
  adding_ = false;
  awaited_.clear();
  read_folders();
  place_ = 0;
  in_folders_ = board_ = editing_ = false;
  columns_.close();
  panel_ = DemosPanel::none;
  note_.clear();
  facts_.clear();
  if (library_ != nullptr) library_->refresh();
  gather(true);
  if (at_ < 0) at_ = 0;
  at_ = std::clamp(at_, 0, std::max(0, static_cast<int>(listed_.size()) - 1));
}

// Two lists in one order put together as one; an order that only marks or lengths tell keeps the
// player's own first.
void DemosPage::mix(std::vector<Listed>& rows, int order) {
  const auto by = [&](auto of) {
    std::ranges::stable_sort(rows, [&](const Listed& a, const Listed& b) {
      return order > 0 ? of(*a.facts) < of(*b.facts) : of(*b.facts) < of(*a.facts);
    });
  };
  switch (std::abs(order)) {
    case gr::kByName:
      return by([](const gr::RecordingFacts& f) -> const std::string& { return f.name; });
    case gr::kByDate:
      return by([](const gr::RecordingFacts& f) { return f.when_s(); });
    case gr::kBySize:
      return by([](const gr::RecordingFacts& f) { return f.bytes; });
    case gr::kByMap:
      return by([](const gr::RecordingFacts& f) -> const std::string& { return f.map; });
    default:
      return;
  }
}

// The rows that answer the search in the place up, the selected recording kept selected when it is
// still among them.
void DemosPage::gather(bool again) {
  const auto now = library_ != nullptr ? library_->rows() : nullptr;
  const uint64_t number = now != nullptr ? now->number : 0;
  const std::string made_for =
      std::to_string(place_) + "|" + std::to_string(order_) + "|" + my_names() + "|" + search_;
  // A mark changed: the list again, where the search or the order asks for marks.
  const uint64_t marked = marks_ != nullptr ? marks_->number() : 0;
  again = again || marked != marked_from_;
  if (!again && number == made_from_ && made_for == made_for_) return;
  std::string kept;
  // The newest stays under the cursor until the player moves it or reads a board.
  if ((at_ > 0 || (at_ == 0 && board_)) && at_ < static_cast<int>(listed_.size()) &&
      made_for == made_for_)
    kept = listed_[static_cast<size_t>(at_)].facts->path;
  made_from_ = number;
  marked_from_ = marked;
  made_for_ = made_for;
  rows_ = now;
  board_of_ = nullptr;
  listed_.clear();
  const int order = order_ == 0 ? int{gr::kByName} : order_;
  const auto add = [&](const gr::RecordingRows& from, From kind, const std::string& folder) {
    std::vector<bool> drawn(from.groups.all.size(), false);  // a match once, whoever recorded it
    for (const gr::RecordingHit& h :
         gr::search_recordings(from, search_, order, gr::player_today(), marks_, mine_)) {
      const std::string& path = from[h.row].path;
      if (!folder.empty() && !(kind == From::net ? path.starts_with(folder) : under(path, folder)))
        continue;
      uint32_t row = h.row;
      if (const int32_t copies = from.groups.copies_of[row]; copies >= 0) {
        const auto k = static_cast<size_t>(copies);
        if (drawn[k]) continue;
        drawn[k] = true;
        if (search_.empty() && folder.empty()) row = from.groups.all[k].rows.front();
      }
      listed_.push_back({&from[row], kind, row});
    }
  };
  const DemoFolder* up = place_ > 0 && place_ <= folder_places()
                             ? &folders_[static_cast<size_t>(place_ - 1)]
                             : nullptr;
  if (rows_ != nullptr && (up != nullptr ? !up->site : place_ == 0))
    add(*rows_, From::files, up != nullptr ? up->path : "");
  if (net_rows_ != nullptr && net_rows_->size() > 0 && (up != nullptr ? up->site : place_ == 0)) {
    const size_t own = listed_.size();
    add(*net_rows_, From::net, up != nullptr ? "net:" + up->path + "|" : "");
    if (own > 0) mix(listed_, order);  // among the player's own, in the list's order
  }
  if (up == nullptr && packed_ != nullptr) add(*packed_, From::packs, {});
  if (!kept.empty())
    for (size_t i = 0; i < listed_.size(); i++)
      if (listed_[i].facts->path == kept) at_ = static_cast<int>(i);
  if (at_ >= static_cast<int>(listed_.size()))
    at_ = std::max(0, static_cast<int>(listed_.size()) - 1);
}

int DemosPage::count() const {
  return static_cast<int>(in_folders_ ? folders_.size() : listed_.size());
}

const gr::RecordingFacts* DemosPage::row(int i) const {
  return i >= 0 && i < static_cast<int>(listed_.size()) ? listed_[static_cast<size_t>(i)].facts
                                                        : nullptr;
}

const Scoreboard* DemosPage::board() const {
  const gr::RecordingFacts* f = selection();
  if (f == nullptr || f->players.empty()) return nullptr;
  if (board_of_ != f) {
    board_rows_ = kept_board(*f);
    board_of_ = f;
  }
  return &board_rows_;
}

int DemosPage::first_row(int fits) {
  gather();
  fits = std::max(1, fits);
  int& first = in_folders_ ? folder_first_ : first_;
  const int at = std::max(0, selected());
  if (at < first) first = at;
  if (at >= first + fits) first = at - fits + 1;
  return first = std::clamp(first, 0, std::max(0, count() - fits));
}

int DemosPage::board_row(int fits, int rows) {
  return board_first_ = std::clamp(board_first_, 0, std::max(0, rows - fits));
}

std::string DemosPage::range_words(int first, int fits) const {
  if (count() <= fits) return {};
  return std::to_string(first + 1) + "-" + std::to_string(std::min(count(), first + fits)) +
         " of " + std::to_string(count());
}

std::string DemosPage::state_words() const {
  const gr::LibraryState s = library_ != nullptr ? library_->state() : gr::LibraryState{};
  if (s.at_work && s.found == 0) return "looking for demos";
  if (s.at_work)
    return std::to_string(s.read + s.refused) + " of " + std::to_string(s.found) + " read";
  if (net_.listing && net_.listing()) return "asking the net for demos";
  const size_t n = listed_.size();
  return std::to_string(n) + (n == 1 ? " demo" : " demos");
}

void DemosPage::set_boxes(std::vector<ui::Rect> rows, std::vector<DemosButton> buttons,
                          std::vector<std::string> problems) {
  cells_ = std::move(rows);
  buttons_ = std::move(buttons);
  problems_ = std::move(problems);
}

std::string DemosPage::pick_from() const {
  if (picking_ >= 0 && picking_ < static_cast<int>(folders_.size()))
    return folders_[static_cast<size_t>(picking_)].path;
  return own_folder_;
}

bool DemosPage::folder_picked(const std::string& path, const std::string& why) {
  if (!why.empty()) note_ = why;
  if (path.empty() || con_ == nullptr) return false;
  // The setting holds the player's own folders alone, in this list's order.
  const auto own = static_cast<int>(std::ranges::count_if(folders_, &DemoFolder::own));
  const bool change = picking_ >= own && picking_ < static_cast<int>(folders_.size());
  const bool ok =
      path != own_folder_ && (change ? gr::change_recording_folder(
                                           con_->cvars(), static_cast<size_t>(picking_ - own), path)
                                     : gr::add_recording_folder(con_->cvars(), path));
  picking_ = -1;
  if (!ok) {
    note_ = path + " is searched already.";
    return false;
  }
  note_ = "Searching " + path + ".";
  read_folders();
  for (size_t i = 0; i < folders_.size(); i++)
    if (folders_[i].path == path) folder_at_ = static_cast<int>(i);
  gather(true);
  return true;
}

// `path` is `chosen_`, and it is one this game plays: false with the note why not.
bool DemosPage::playable(const std::string& path, From from, std::string& facts) {
  if (path.empty()) return false;
  chosen_ = path;
  if (from == From::packs) {
    facts = "from the game's own files";
    return true;
  }
  std::string why;
  if (!check_ || check_(chosen_, facts, why)) return true;
  note_ = why;
  board_ = false;
  return false;
}

DemosAction DemosPage::play() {
  if (selection() == nullptr) return DemosAction::none;
  const From from = listed_[static_cast<size_t>(at_)].from;
  if (from == From::net) return local_path().empty() ? fetch(DemosAction::play) : play_fetched();
  return play(*selection(), from);
}

DemosAction DemosPage::play(const gr::RecordingFacts& f, From from) {
  std::string facts;
  if (!playable(f.path, from, facts)) return DemosAction::none;
  facts_ = facts;
  start_ = {};
  return DemosAction::play;
}

DemosAction DemosPage::video() {
  note_.clear();
  std::string facts;
  if (selection() == nullptr) return DemosAction::none;
  if (selection_on_net()) return fetch(DemosAction::video);
  return videos_.words && playable(local_path(), listed_[static_cast<size_t>(at_)].from, facts)
             ? DemosAction::video
             : DemosAction::none;
}

void DemosPage::read_videos() {
  video_note_.clear();
  video_file_.clear();
  if (in_folders_) return;
  const gr::RecordingFacts* f = selection();
  const std::string path = local_path();
  if (f != nullptr && path.empty() && net_.words) video_note_ = net_.words(f->path);
  if (video_note_.empty() && videos_.words) video_note_ = videos_.words(path);
  if (!path.empty() && videos_.saved) video_file_ = videos_.saved(path);
}

DemosAction DemosPage::show_board() {
  if (board() == nullptr) {
    if (selection() != nullptr) note_ = "This demo keeps no scores.";
    return DemosAction::none;
  }
  board_ = true;
  board_view_ = {};
  board_first_ = 0;
  return DemosAction::into;
}

DemosAction DemosPage::press(DemosPress p) {
  ui::MenuInput in;
  switch (p) {
    case DemosPress::back:
      in.back = true;
      return input(in);
    case DemosPress::play:
      in.accept = true;
      return input(in);
    case DemosPress::prev_place:
    case DemosPress::next_place:
      turn_place(p == DemosPress::next_place ? 1 : -1);
      return DemosAction::none;
    case DemosPress::search:
      at_ = kSearch;
      return DemosAction::none;
    case DemosPress::folders:
      at_ = kFolders;
      in.accept = true;
      return input(in);
    case DemosPress::board:
      return show_board();
    case DemosPress::video:
      return video();
    case DemosPress::columns:
      columns_.arrange();
      note_.clear();
      return DemosAction::into;
    case DemosPress::moments:
      return open_panel(DemosPanel::moments);
    case DemosPress::players:
      return open_panel(DemosPanel::players);
  }
  return DemosAction::none;
}

DemosAction DemosPage::input_folders(const ui::MenuInput& in) {
  const int n = static_cast<int>(folders_.size());
  if (in.back) {
    in_folders_ = false;
    note_.clear();
    gather();
    return DemosAction::out;
  }
  if (in.up || in.down) note_.clear();
  if (in.up) folder_at_--;
  if (in.down) folder_at_++;
  bool go = in.accept;
  if (in.pointer_moved || in.click)
    if (const int at = hit(cells_, in.pointer_x, in.pointer_y); at >= 0) {
      folder_at_ = folder_first_ + at;
      go = go || in.click;
    }
  folder_at_ = std::clamp(folder_at_, 0, n - 1);
  const DemoFolder& f = folders_[static_cast<size_t>(folder_at_)];
  if (in.del && f.site && !f.path.empty()) {
    note_ = f.name + " is no longer listed. What was fetched from it stays.";
    net_.remove(std::string(f.path));
    read_folders();
    place_ = 0;
    gather(true);
    return DemosAction::none;
  }
  if (in.del && !f.path.empty() && !f.own && con_ != nullptr) {
    const std::string gone = f.path;
    const auto own = static_cast<int>(std::ranges::count_if(folders_, &DemoFolder::own));
    gr::remove_recording_folder(con_->cvars(), static_cast<size_t>(folder_at_ - own));
    note_ = gone + " is no longer searched. Its files are left alone.";
    read_folders();
    place_ = 0;
    gather(true);
    return DemosAction::none;
  }
  if (!go) return DemosAction::none;
  if (f.own) {
    note_ = "The game's own folder is always searched. Choose ADD FOLDER for another.";
    return DemosAction::none;
  }
  if (f.site) {
    if (!f.path.empty()) {
      note_ = f.path + ": DELETE takes it off the list.";
      return DemosAction::none;
    }
    adding_ = true;
    edit_.clear();
    note_ = "Its address: _";
    return DemosAction::into;
  }
  picking_ = f.path.empty() ? -1 : folder_at_;
  return DemosAction::pick_folder;
}

bool DemosPage::type_in(std::string& row, const ui::MenuInput& in, size_t most) {
  if (in.typed.empty() && in.erase <= 0) return false;
  for (int i = 0; i < in.erase; i++) drop_letter(row);
  row += in.typed;
  if (row.size() > most) row.resize(most);
  return true;
}

DemosAction DemosPage::input_list(const ui::MenuInput& in) {
  const int n = static_cast<int>(listed_.size());
  if (in.back) {
    if (at_ == kSearch && !search_.empty()) {  // the search first, then the page
      search_.clear();
      gather();
      return DemosAction::none;
    }
    up_ = false;
    search_.clear();  // kept while a demo it found is watched, not for another visit
    return DemosAction::leave;
  }
  if (at_ == kSearch && type_in(search_, in, 120)) {
    first_ = 0;
    note_.clear();
    gather();
    return DemosAction::none;
  }
  if (at_ != kSearch) {
    if (in.letter == 'f') {
      at_ = kSearch;
      return DemosAction::none;
    }
    if (in.letter == 'o' && con_ != nullptr) {
      const auto at = std::ranges::find(kOrders, order_);
      const size_t next =
          at == kOrders.end() ? 0 : static_cast<size_t>(at - kOrders.begin() + 1) % kOrders.size();
      con_->cvars().set("menu_demo_sort", std::to_string(kOrders[next]), ge::console::Source::code);
      gather();
      return DemosAction::none;
    }
    if (in.letter == 'c') return press(DemosPress::columns);
    if (in.letter == 'h') return press(DemosPress::moments);
    if (in.letter == 'p') return press(DemosPress::players);
    if (in.letter == 'm') return open_panel(DemosPanel::mine);
    if (in.letter == 'g') return open_panel(DemosPanel::match);
    if (in.letter == 'x') return open_panel(DemosPanel::share);
    if (in.letter == 'l') {
      change_mark([](gr::RecordingMark& m) { m.favourite = !m.favourite; });
      return DemosAction::none;
    }
    if (in.letter == 't') {
      begin_marks_edit();
      return DemosAction::none;
    }
    if (in.letter == 'b') return play();
    if (in.letter == 'v') return video();
    if (in.letter == 'e' && video_saved()) {
      chosen_ = video_file_;
      return DemosAction::show_video;
    }
    if (in.left || in.right) {
      turn_place(in.right ? 1 : -1);
      return DemosAction::none;
    }
    if (in.refresh) {
      if (library_ != nullptr) library_->refresh();
      return DemosAction::none;
    }
  }
  if (in.up || in.down) note_.clear();
  if (in.up) at_--;
  if (in.down) at_++;
  bool go = in.accept;
  if (in.pointer_moved || in.click)
    if (const int at = hit(cells_, in.pointer_x, in.pointer_y); at >= 0) {
      // A first click selects, so its board can be seen; the second plays.
      const int pointed = first_ + at;
      if (in.click) {
        go = go || pointed == at_;
        at_ = pointed;
      }
    }
  at_ = std::clamp(at_, kSearch, std::max(0, n - 1));
  if (at_ == kSearch) {
    if (go) at_ = 0;
    return DemosAction::none;
  }
  if (at_ == kFolders) {
    if (!go) return DemosAction::none;
    in_folders_ = true;
    folder_at_ = folder_places();  // ADD FOLDER
    return DemosAction::into;
  }
  return go ? go_on() : DemosAction::none;
}

DemosAction DemosPage::input(const ui::MenuInput& in) {
  gather();
  read_videos();
  if (!awaited_.empty()) {
    if (selection() == nullptr || selection()->path != awaited_) {
      awaited_.clear();  // it comes all the same, for another time
    } else if (!local_path().empty()) {
      return go_on_fetched();
    }
  }
  if (adding_) return input_site(in);
  if (board_up()) {
    if (in.letter == ' ' || in.back || in.click) {
      board_ = false;
      return DemosAction::out;
    }
    board_first_ = std::max(0, board_first_ + (in.down ? 1 : 0) - (in.up ? 1 : 0));
    return in.accept ? go_on() : DemosAction::none;
  }
  board_ = false;
  if (columns_.up())
    return columns_.input(in, cells_, note_) ? DemosAction::out : DemosAction::none;
  if (in_panel()) return input_panel(in);
  if (editing_) return input_marks_edit(in);
  if (in.click)
    for (const DemosButton& b : buttons_)
      if (b.box.contains(in.pointer_x, in.pointer_y)) return press(b.press);
  if (in_folders_) return input_folders(in);
  if (in.letter == ' ' && at_ >= 0) return show_board();
  return input_list(in);
}

}  // namespace shooters_edge::menu
