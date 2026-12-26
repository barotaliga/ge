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
#include "shooters_edge/classic/glyph_caption.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
namespace gr = ge::replay;

// The orders O turns through: newest, oldest, by name, by size.
constexpr std::array<int, 4> kOrders = {-2, 2, 1, -3};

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
       .min = -3,
       .max = 3,
       .values = "-2: newest first (the default); 2: oldest first; 1: by name, A to Z; -1: Z to A; "
                 "3: smallest first; -3: largest first; 0: by name"},
      &order_);
}

void DemosPage::set_packed(std::vector<gr::RecordingFacts> demos) {
  packed_ = std::move(demos);
  gather(true);
}

void DemosPage::read_folders() {
  folders_.clear();
  if (!own_folder_.empty())
    folders_.push_back({"GAME FOLDER", own_folder_, true});
  if (con_ != nullptr)
    for (const std::string& path : gr::demo_folders(*con_)) folders_.push_back({folder_name(path), path});
  folders_.push_back({"ADD FOLDER", {}});
  folder_at_ = std::clamp(folder_at_, 0, static_cast<int>(folders_.size()) - 1);
}

int DemosPage::places() const {
  const int folders = static_cast<int>(folders_.size()) - 1;  // ADD FOLDER is none
  return 1 + std::max(0, folders) + (packed_.empty() ? 0 : 1);
}

std::string DemosPage::place_name() const {
  if (place_ <= 0) return "ALL DEMOS";
  if (place_ < static_cast<int>(folders_.size())) return folders_[static_cast<size_t>(place_ - 1)].name;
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
  read_folders();
  place_ = 0;
  in_folders_ = board_ = false;
  note_.clear();
  facts_.clear();
  if (library_ != nullptr) library_->refresh();
  gather(true);
  if (at_ < 0) at_ = 0;
  at_ = std::clamp(at_, 0, std::max(0, static_cast<int>(listed_.size()) - 1));
}

// The rows that answer the search in the place up, the selected recording kept selected when it is
// still among them.
void DemosPage::gather(bool again) {
  const gr::RecordingRows now = library_ != nullptr ? library_->rows() : gr::RecordingRows{};
  const std::string made_for =
      std::to_string(place_) + "|" + std::to_string(order_) + "|" + search_;
  if (!again && now.change == made_from_ && made_for == made_for_) return;
  std::string kept;
  if (at_ >= 0 && at_ < static_cast<int>(listed_.size()) && made_for == made_for_)
    kept = listed_[static_cast<size_t>(at_)].facts->path;
  made_from_ = now.change;
  made_for_ = made_for;
  rows_ = now;
  board_of_ = nullptr;
  listed_.clear();
  const auto order = static_cast<gr::RecordingOrder>(order_ == 0 ? 1 : order_);
  const auto add = [&](const std::vector<gr::RecordingFacts>& from, bool packed,
                       const std::string& folder) {
    for (const gr::RecordingHit& h : gr::search_recordings(from, search_, order)) {
      const gr::RecordingFacts& f = from[h.row];
      if (folder.empty() || under(f.path, folder)) listed_.push_back({&f, packed});
    }
  };
  const bool folder_up = place_ > 0 && place_ < static_cast<int>(folders_.size());
  const std::string folder = folder_up ? folders_[static_cast<size_t>(place_ - 1)].path : "";
  if ((place_ == 0 || folder_up) && rows_.rows != nullptr) add(*rows_.rows, false, folder);
  if (place_ == 0 || !folder_up) add(packed_, true, {});
  if (!kept.empty())
    for (size_t i = 0; i < listed_.size(); i++)
      if (listed_[i].facts->path == kept) at_ = static_cast<int>(i);
  if (at_ >= static_cast<int>(listed_.size())) at_ = std::max(0, static_cast<int>(listed_.size()) - 1);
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

std::string DemosPage::range_words(int first, int fits) const {
  if (count() <= fits) return {};
  return std::to_string(first + 1) + "-" + std::to_string(std::min(count(), first + fits)) +
         " of " + std::to_string(count());
}

std::string DemosPage::state_words() const {
  const gr::LibraryState s = library_ != nullptr ? library_->state() : gr::LibraryState{};
  if (s.working && s.found == 0) return "looking for demos";
  if (s.working) return std::to_string(s.read + s.refused) + " of " + std::to_string(s.found) + " read";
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
  std::string error;
  const bool change = picking_ >= 0 && picking_ < static_cast<int>(folders_.size());
  const bool ok = change ? gr::demo_folder_change(*con_, folders_[static_cast<size_t>(picking_)].path,
                                                  path, &error)
                         : gr::demo_folder_add(*con_, path, &error);
  picking_ = -1;
  if (!ok) {
    note_ = error;
    return false;
  }
  note_ = "Searching " + path + ".";
  read_folders();
  for (size_t i = 0; i < folders_.size(); i++)
    if (folders_[i].path == path) folder_at_ = static_cast<int>(i);
  if (library_ != nullptr) library_->refresh();
  gather(true);
  return true;
}

DemosAction DemosPage::play() {
  const gr::RecordingFacts* f = selection();
  if (f == nullptr) return DemosAction::none;
  chosen_ = f->path;
  if (listed_[static_cast<size_t>(at_)].packed) {
    facts_ = "from the game's own files";
    return DemosAction::play;
  }
  std::string facts, why;
  if (check_ && !check_(chosen_, facts, why)) {
    note_ = why;
    board_ = false;
    return DemosAction::none;
  }
  facts_ = facts;
  return DemosAction::play;
}

DemosAction DemosPage::show_board() {
  if (board() == nullptr) {
    if (selection() != nullptr) note_ = "This demo keeps no scores.";
    return DemosAction::none;
  }
  board_ = true;
  board_view_ = {};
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
  if (in.del && !f.path.empty() && !f.own && con_ != nullptr) {
    std::string error;
    const std::string gone = f.path;
    if (!gr::demo_folder_remove(*con_, gone, &error)) {
      note_ = error;
      return DemosAction::none;
    }
    note_ = gone + " is no longer searched. Its files are left alone.";
    read_folders();
    place_ = 0;
    if (library_ != nullptr) library_->refresh();
    gather(true);
    return DemosAction::none;
  }
  if (!go) return DemosAction::none;
  if (f.own) {
    note_ = "The game's own folder is always searched. Choose ADD FOLDER for another.";
    return DemosAction::none;
  }
  picking_ = f.path.empty() ? -1 : folder_at_;
  return DemosAction::pick_folder;
}

DemosAction DemosPage::input_list(const ui::MenuInput& in) {
  const int n = static_cast<int>(listed_.size());
  if (in.back) {
    if (at_ == kSearch && !search_.empty()) {  // the search first, then the page
      search_.clear();
      gather();
      return DemosAction::none;
    }
    return DemosAction::leave;
  }
  if (at_ == kSearch && (!in.typed.empty() || in.erase > 0)) {
    for (int i = 0; i < in.erase; i++) drop_letter(search_);
    search_ += in.typed;
    if (search_.size() > 120) search_.resize(120);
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
      const size_t next = at == kOrders.end() ? 0 : static_cast<size_t>(at - kOrders.begin() + 1) % kOrders.size();
      con_->cvars().set("menu_demo_sort", std::to_string(kOrders[next]), ge::console::Source::code);
      gather();
      return DemosAction::none;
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
    folder_at_ = static_cast<int>(folders_.size()) - 1;
    return DemosAction::into;
  }
  return go ? play() : DemosAction::none;
}

DemosAction DemosPage::input(const ui::MenuInput& in) {
  gather();
  if (board_up()) {
    if (in.letter == ' ' || in.back || in.click) {
      board_ = false;
      return DemosAction::out;
    }
    return in.accept ? play() : DemosAction::none;
  }
  board_ = false;
  if (in.click)
    for (const DemosButton& b : buttons_)
      if (b.box.contains(in.pointer_x, in.pointer_y)) return press(b.press);
  if (in_folders_) return input_folders(in);
  if (in.letter == ' ' && at_ >= 0) return show_board();
  return input_list(in);
}

}  // namespace shooters_edge::menu
