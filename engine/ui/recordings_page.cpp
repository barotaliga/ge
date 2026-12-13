// The recordings page: its settings, the places and PACKS, the presses, the scroll, and the
// engine's own look (title, where line, place chips, rows, footer).
//
// ge:summary The recordings page: settings, places, PACKS, presses, scroll and the modern look
// ge:keywords recordings-page demos-page places packs place-chips row-scroll menu_demo_dir
// ge:skill ui vfs
// ge:test tests/ui_recordings_page_test.cpp

#include "ui/recordings_page.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "ui/font.hpp"

namespace ge::ui {

namespace {

constexpr std::string_view kPackPlace = "PACKS";
constexpr std::string_view kPackPlaceNote = "inside the game's own files";
constexpr std::string_view kPackedNote = "from the game's own files";
constexpr std::string_view kHeading = "DEMOS";
constexpr std::string_view kKeyHelp =
    "ENTER PLAY   LEFT/RIGHT PLACES   BACKSPACE UP   R RELIST   ESC BACK";
constexpr std::string_view kEmptyHeading = "NO DEMOS HERE";
constexpr std::string_view kEmptyNote =
    "Recorded games, plain or packed (.gz, .zip, .7z, .rar, .dz, .lzh, .bz2).";
constexpr std::string_view kDots = "...";

std::string head_cut(const Font& f, float size, std::string_view t, float width) {
  if (f.advance(t, size) <= width) return std::string(t);
  const float room = width - f.advance(kDots, size);
  return std::string(t.substr(0, room > 0 ? f.fit(t, size, room) : 0)).append(kDots);
}

std::string tail_cut(const Font& f, float size, std::string_view t, float width) {
  if (f.advance(t, size) <= width) return std::string(t);
  const float room = width - f.advance(kDots, size);
  // The letters' first bytes, then the earliest one whose tail still fits the room.
  std::vector<size_t> heads;
  for (size_t i = 0; i < t.size(); ++i)
    if ((static_cast<unsigned char>(t[i]) & 0xC0) != 0x80) heads.push_back(i);
  const auto kept = std::partition_point(
      heads.begin(), heads.end(), [&](size_t i) { return f.advance(t.substr(i), size) > room; });
  return std::string(kDots).append(t.substr(kept == heads.end() ? t.size() : *kept));
}

Color black(float a) { return Color{0, 0, 0, a}; }

// The page's two archived settings: where it opens and the order it lists in.
console::CvarSpec saved_setting(std::string_view name, std::string_view fallback,
                                console::CvarKind kind, std::string_view help,
                                std::string_view values) {
  console::CvarSpec out;
  out.name = name;
  out.kind = kind;
  out.fallback = fallback;
  out.help = help;
  out.values = values;
  out.flags = console::kArchive;
  return out;
}

console::CvarSpec folder_setting_spec() {
  return saved_setting("menu_demo_dir", "", console::CvarKind::text,
                       "The folder DEMOS opens on, the one the last demo played from.",
                       "\"\": the game's folder (the default); TEXT: that folder");
}

console::CvarSpec order_setting_spec() {
  console::CvarSpec out =
      saved_setting("menu_demo_sort", "-2", console::CvarKind::integer,
                    "The order DEMOS lists the recordings in.",
                    "-2: newest first (the default); 2: oldest first; 1: by name, A to Z; "
                    "-1: Z to A; 3: smallest first; -3: largest first; 0: by name");
  out.max = 3;
  out.min = -3;
  return out;
}

}  // namespace

struct RecordingsPage::State {
  RecordingsSetup setup;
  std::vector<vfs::Place> places;  // game then player; PACKS is not one of them
  vfs::FolderBrowser browser;
  std::string folder;
  int32_t order = -2;
  std::string chosen, facts;
  bool packs_up = false;
  int pack_row = 0, top_row = 0;
  std::vector<Rect> rows_hit, chips_hit;
  std::vector<LookButton> buttons;
  bool chips_click = false;
  std::vector<std::string> faults;

  bool has_packs() const { return !setup.packed.empty(); }
  int packs_slot() const { return static_cast<int>(setup.game_places.size()); }

  // A shown place index (PACKS counted) to the browser's place, -1 for PACKS.
  int browser_place(int shown) const {
    if (!has_packs() || shown < packs_slot()) return shown;
    return shown == packs_slot() ? -1 : shown - 1;
  }
  int shown_count() const { return static_cast<int>(places.size()) + (has_packs() ? 1 : 0); }

  bool go(int shown) {
    const int b = browser_place(shown);
    const bool to_packs = b < 0;
    if (!to_packs && (b >= static_cast<int>(places.size()) ||
                      !browser.open(places[static_cast<size_t>(b)].path)))
      return false;
    packs_up = to_packs;
    top_row = 0;
    return true;
  }
};

RecordingsPage::RecordingsPage() : st_(std::make_unique<State>()) {}
RecordingsPage::~RecordingsPage() = default;

void RecordingsPage::add_settings(console::Cvars& cvars) {
  cvars.bind(folder_setting_spec(), &st_->folder);
  cvars.bind(order_setting_spec(), &st_->order);
}
const std::string& RecordingsPage::folder_setting() const { return st_->folder; }
int RecordingsPage::order_setting() const { return st_->order; }
const std::string& RecordingsPage::chosen() const { return st_->chosen; }
const std::string& RecordingsPage::facts() const { return st_->facts; }
bool RecordingsPage::in_packs() const { return st_->packs_up; }
const std::vector<std::string>& RecordingsPage::problems() const { return st_->faults; }

void RecordingsPage::open(RecordingsSetup setup) {
  State& st = *st_;
  st.setup = std::move(setup);
  st.places = st.setup.game_places;
  for (const vfs::Place& p :
       st.setup.player_places.empty() ? vfs::user_places() : st.setup.player_places)
    st.places.push_back(p);
  st.browser.set_extensions(st.setup.extensions);
  st.browser.set_places(st.places);
  st.browser.set_order(st.order);
  st.browser.set_note({});
  st.facts = {};
  st.chosen = {};
  st.top_row = 0;
  st.packs_up = false;
  st.pack_row = std::min(st.pack_row, std::max(0, static_cast<int>(st.setup.packed.size()) - 1));
  std::vector<std::string> tries;
  if (!st.folder.empty()) tries.push_back(st.folder);
  for (const vfs::Place& p : st.places) tries.push_back(p.path);
  for (const std::string& dir : tries)
    if (st.browser.open(dir)) break;
}

std::vector<std::string> RecordingsPage::place_labels() const {
  const std::vector<vfs::Place>& all = st_->places;
  const auto label = [](const vfs::Place& p) { return p.name; };
  const auto game_end = all.begin() + std::min<std::ptrdiff_t>(st_->packs_slot(), std::ssize(all));
  std::vector<std::string> out;
  std::transform(all.begin(), game_end, std::back_inserter(out), label);
  if (st_->has_packs()) out.emplace_back(kPackPlace);  // PACKS follows the game's own places
  std::transform(game_end, all.end(), std::back_inserter(out), label);
  return out;
}

int RecordingsPage::lit_place() const {
  const State& st = *st_;
  if (st.packs_up) return st.packs_slot();
  const int b = st.browser.place();
  const bool shifted = st.has_packs() && b >= st.packs_slot();
  return b < 0 ? -1 : b + (shifted ? 1 : 0);
}

RecordingsResult RecordingsPage::input(const RecordingsInput& given) {
  State& st = *st_;
  RecordingsInput in = given;
  int step = (in.keys.right ? 1 : 0) - (in.keys.left ? 1 : 0);
  if (in.click) {
    for (const LookButton& b : st.buttons) {
      if (!b.box.contains(in.pointer.x, in.pointer.y)) continue;
      in.click = false;
      if (b.press == LookPress::leave) return RecordingsResult::leave;
      if (b.press == LookPress::open) in.keys.accept = true;
      if (b.press == LookPress::previous_place) step = -1;
      if (b.press == LookPress::next_place) step = 1;
      break;
    }
  }
  if (in.click && st.chips_click) {
    for (int k = 0; k < static_cast<int>(st.chips_hit.size()); ++k) {
      if (!st.chips_hit[static_cast<size_t>(k)].contains(in.pointer.x, in.pointer.y)) continue;
      st.browser.set_note({});
      st.go(k);
      return RecordingsResult::none;
    }
  }
  if (step != 0) {
    st.browser.set_note({});
    const int n = st.shown_count(), lit = lit_place();
    for (int tried = 0; tried < n; ++tried) {
      const int next = lit < 0 ? (step > 0 ? tried : n - 1 - tried) : lit + step * (tried + 1);
      if (st.go(((next % n) + n) % n)) break;
    }
    return RecordingsResult::none;
  }
  int under = -1;
  if (in.pointer_moved || in.click)
    for (size_t k = 0; k < st.rows_hit.size(); ++k)
      if (st.rows_hit[k].contains(in.pointer.x, in.pointer.y))
        under = st.top_row + static_cast<int>(k);
  return st.packs_up ? press_packs(in, under) : press_folder(in, under);
}

RecordingsResult RecordingsPage::press_packs(const RecordingsInput& in, int under) {
  State& st = *st_;
  if (in.keys.back) return RecordingsResult::leave;
  const int count = static_cast<int>(st.setup.packed.size());
  if (count == 0) return RecordingsResult::none;
  int row = under >= 0 ? under : st.pack_row;
  if (in.keys.down) ++row;
  if (in.keys.up) --row;
  st.pack_row = std::clamp(row, 0, count - 1);
  if (!in.keys.accept && !(in.click && under >= 0)) return RecordingsResult::none;
  st.chosen = st.setup.packed[static_cast<size_t>(st.pack_row)].path;
  st.facts = std::string(kPackedNote);
  return RecordingsResult::play;
}

RecordingsResult RecordingsPage::press_folder(const RecordingsInput& in, int under) {
  State& st = *st_;
  if (in.relist) {
    st.browser.set_order(st.order);
    st.browser.rescan();
    return RecordingsResult::none;
  }
  vfs::BrowseInput keys = in.keys;
  keys.pointed = under;
  keys.click = in.click && under >= 0;
  switch (st.browser.input(keys)) {
    case vfs::BrowseAction::leave:
      return RecordingsResult::leave;
    case vfs::BrowseAction::moved:
    case vfs::BrowseAction::opened:
      st.browser.set_note({});
      return RecordingsResult::none;
    case vfs::BrowseAction::chosen:
      break;
    default:
      return RecordingsResult::none;
  }
  std::string words;
  if (st.setup.check && !st.setup.check(st.browser.chosen(), words)) {
    st.browser.set_note(std::move(words));
    return RecordingsResult::none;
  }
  st.chosen = st.browser.chosen();
  st.facts = std::move(words);
  st.folder = st.browser.dir();
  return RecordingsResult::play;
}

std::string RecordingsPage::where() const {
  return st_->packs_up ? std::string(kPackPlaceNote) : st_->browser.dir();
}
std::string RecordingsPage::note() const {
  return st_->packs_up ? std::string() : st_->browser.note();
}
const std::vector<vfs::FolderEntry>& RecordingsPage::rows() const {
  return st_->packs_up ? st_->setup.packed : st_->browser.entries();
}
int RecordingsPage::selected() const {
  return st_->packs_up ? st_->pack_row : st_->browser.selected();
}
const vfs::FolderEntry* RecordingsPage::selection() const {
  const std::vector<vfs::FolderEntry>& list = rows();
  const auto at = static_cast<size_t>(selected());
  return selected() >= 0 && at < list.size() ? &list[at] : nullptr;
}

int RecordingsPage::first_row(int fits) {
  State& st = *st_;
  const int room = std::max(1, fits);
  st.browser.set_page_rows(room);
  const int sel = selected();
  const int lowest = std::max(0, static_cast<int>(rows().size()) - room);
  st.top_row = std::min(std::clamp(st.top_row, sel - room + 1, std::max(sel, 0)), lowest);
  st.top_row = std::max(st.top_row, 0);
  return st.top_row;
}

void RecordingsPage::take_layout(std::vector<Rect> row_boxes, std::vector<LookButton> buttons,
                                 std::vector<std::string> problems) {
  st_->rows_hit = std::move(row_boxes);
  st_->buttons = std::move(buttons);
  st_->faults = std::move(problems);
  st_->chips_hit.clear();
  st_->chips_click = false;
}

namespace {

// One frame's measures and target for the engine's look.
struct Sheet {
  DrawList& out;
  const MenuStyle& st;
  const Font& bold = st.title_font ? *st.title_font : ui_font(Weight::semibold);
  const Font& small = st.small_font ? *st.small_font : ui_font(Weight::medium);
  float w = static_cast<float>(out.width());
  float h = static_cast<float>(out.height());

  bool tall() const { return h > w; }
  float s() const { return std::min(w, h) / 720; }
  float grown() const { return std::max(s(), 0.75f); }
  float edge() const { return s() * (tall() ? 24.0f : 48.0f); }
  float room() const { return w - edge() * 2; }
  float big() const { return grown() * st.title_size; }
  float word() const { return grown() * st.small_size; }
  float side_word() const { return word() * 0.85f; }
  float line() const { return word() * 1.6f; }
  float title_base() const { return edge() + big(); }
  float where_base() const { return tall() ? title_base() + line() : title_base(); }
  float keys_base() const { return h - edge(); }
  float facts_base() const { return keys_base() - line() * 1.3f; }
  std::string dims() const {
    return std::to_string(out.width()) + "x" + std::to_string(out.height());
  }
};

void sheet_head(const Sheet& k, const std::string& where) {
  const float title_w = k.out.text(k.bold, k.big(), k.edge(), k.title_base(), kHeading, k.st.text,
                                   Align::left, k.st.tracking);
  const float width = k.tall() ? k.room() : k.room() - title_w - 32 * k.s();
  const std::string shown = tail_cut(k.small, k.word(), where, width);
  if (k.tall())
    k.out.text(k.small, k.word(), k.edge(), k.where_base(), shown, k.st.text_dim);
  else
    k.out.text(k.small, k.word(), k.w - k.edge(), k.where_base(), shown, k.st.text_dim,
               Align::right);
}

// The place chips, wrapped into rows; their boxes. Returns the last row's top.
float sheet_chips(const Sheet& k, const std::vector<std::string>& names, int lit,
                  std::vector<Rect>& boxes, float& chip_h) {
  chip_h = std::max(k.word() * 1.7f, 30 * k.s());
  const float pad = 14 * k.s(), gap = 8 * k.s();
  Vec2 pen{k.edge(), k.where_base() + k.line() * 0.8f};
  for (size_t i = 0; i < names.size(); ++i) {
    const float width = 2 * pad + k.small.advance(names[i], k.side_word());
    if (i > 0 && pen.x != k.edge() && pen.x + width > k.w - k.edge())
      pen = {k.edge(), pen.y + chip_h + gap};
    const bool on = static_cast<int>(i) == lit;
    boxes.push_back({pen.x, pen.y, width, chip_h});
    k.out.rect(boxes.back(), on ? k.st.accent : k.st.slab, k.st.radius * k.s());
    k.out.text(k.small, k.side_word(), pen.x + pad, pen.y + chip_h / 2 + k.word() * 0.3f, names[i],
               on ? k.st.text_focus : k.st.text);
    pen.x += width + gap;
  }
  return pen.y;
}

void sheet_note(const Sheet& k, const std::string& said) {
  if (k.small.advance(said, k.word()) <= k.room()) {
    k.out.text(k.small, k.word(), k.edge(), k.facts_base(), said, k.st.accent_hi);
    return;
  }
  const size_t stop = k.small.fit(said, k.word(), k.room());
  const size_t space = said.rfind(' ', stop);
  const size_t cut = space != std::string::npos && space > stop / 2 ? space : stop;
  k.out.text(k.small, k.word(), k.edge(), k.facts_base() - k.line(), said.substr(0, cut),
             k.st.accent_hi);
  const std::string_view rest =
      cut + 1 < said.size() ? std::string_view(said).substr(cut + 1) : std::string_view();
  k.out.text(k.small, k.word(), k.edge(), k.facts_base(),
             head_cut(k.small, k.word(), rest, k.room()), k.st.accent_hi);
}

std::string about(const vfs::FolderEntry& e, bool packs) {
  if (packs) return "IN THE PACKS " + e.path;
  if (e.name == "..") return "UP TO " + e.path;
  return (e.folder ? "FOLDER " : "") + e.path;
}

void sheet_footer(const Sheet& k, const std::string& said, const vfs::FolderEntry* e, bool packs,
                  std::vector<std::string>& faults) {
  if (k.small.advance(kKeyHelp, k.word()) > k.room())
    faults.push_back("the keys are wider than the screen at " + k.dims());
  k.out.text(k.small, k.word(), k.edge(), k.keys_base(),
             head_cut(k.small, k.word(), kKeyHelp, k.room()), k.st.text_dim);
  if (!said.empty())
    sheet_note(k, said);
  else if (e != nullptr)
    k.out.text(k.small, k.word(), k.edge(), k.facts_base(),
               tail_cut(k.small, k.word(), about(*e, packs), k.room()), k.st.text_dim);
}

void sheet_row(const Sheet& k, const vfs::FolderEntry& e, const Rect& box, bool on, bool packs) {
  k.out.rect(box, on ? k.st.accent : k.st.slab, k.st.radius * k.s());
  const float base = box.y + box.h / 2 + k.word() * 0.36f;
  const float size_col = 110 * k.s(), age_col = k.tall() ? 0 : 150 * k.s();
  const Color side = on ? k.st.text_focus : k.st.text_dim;
  std::string name = e.name;
  if (e.name == "..")
    name = "..  UP A FOLDER";
  else if (e.folder)
    name += '/';
  k.out.text(k.bold, k.word(), k.edge() + 12 * k.s(), base,
             head_cut(k.bold, k.word(), name, k.room() - 24 * k.s() - size_col - age_col),
             on ? k.st.text_focus : k.st.text);
  const float right = box.right() - 12 * k.s();
  if (e.folder) {
    k.out.text(k.small, k.side_word(), right, base, "FOLDER", side, Align::right);
    return;
  }
  k.out.text(k.small, k.side_word(), right, base, vfs::size_text(e.bytes), side, Align::right);
  if (!packs && !k.tall())
    k.out.text(k.small, k.side_word(), right - size_col, base, vfs::age_text(e.age_s), side,
               Align::right);
}

// The rows' band: from under the chips to above the footer, rows of one height.
struct ListBand {
  float top = 0, bottom = 0, row = 0;
  int fits = 1;
  bool cramped = false;
  Rect slot(const Sheet& k, int i) const {
    return {k.edge(), top + row * static_cast<float>(i), k.room(), row - 4 * k.s()};
  }
};

ListBand list_band(const Sheet& k, float chips_end) {
  ListBand b;
  b.top = chips_end + 0.9f * k.line();
  b.bottom = k.facts_base() - 2.2f * k.line();
  b.row = std::max(1.9f * k.word(), 34 * k.s());
  b.cramped = b.top + b.row > b.bottom;
  b.fits = std::max(1, static_cast<int>((b.bottom - b.top) / b.row));
  return b;
}

void sheet_nothing(const Sheet& k, const ListBand& b, int shown) {
  const float y = b.top + b.row * static_cast<float>(shown) + 2 * k.line();
  const float second = y + 1.4f * k.line();
  if (second >= b.bottom + k.line()) return;
  k.out.text(k.bold, 0.6f * k.big(), k.w / 2, y, kEmptyHeading, k.st.text, Align::center,
             k.st.tracking);
  k.out.text(k.small, k.word(), k.w / 2, second, head_cut(k.small, k.word(), kEmptyNote, k.room()),
             k.st.text_dim, Align::center);
}

void sheet_range(const Sheet& k, const ListBand& b, int from, int shown, int total) {
  if (total <= b.fits) return;
  const std::string range = std::to_string(from + 1) + "-" + std::to_string(from + shown) + " OF " +
                            std::to_string(total);
  k.out.text(k.small, k.side_word(), k.w - k.edge(), b.bottom + 0.8f * k.line(), range,
             k.st.text_dim, Align::right);
}

}  // namespace

void RecordingsPage::draw(DrawList& out, const MenuStyle& style) {
  State& st = *st_;
  st.rows_hit.clear();
  st.chips_hit.clear();
  st.buttons.clear();
  st.faults.clear();
  st.chips_click = true;
  const Sheet k{out, style};
  out.rect({0, 0, k.w, k.h}, black(0.66f));

  sheet_head(k, where());
  float chip_h = 0;
  const float last_chip_top = sheet_chips(k, place_labels(), lit_place(), st.chips_hit, chip_h);

  sheet_footer(k, note(), selection(), st.packs_up, st.faults);

  // The list: its band between the chips and the footer, how many rows fit, the window on it.
  const ListBand band = list_band(k, last_chip_top + chip_h);
  if (band.cramped) st.faults.push_back("no row fits under the places at " + k.dims());
  const int from = first_row(band.fits);
  const std::vector<vfs::FolderEntry>& list = rows();
  const int shown = std::clamp(static_cast<int>(list.size()) - from, 0, band.fits);
  for (int i = 0; i < shown; ++i) {
    const int row = from + i;
    st.rows_hit.push_back(band.slot(k, i));
    sheet_row(k, list[static_cast<size_t>(row)], st.rows_hit.back(), row == selected(),
              st.packs_up);
  }
  if (!st.packs_up && st.browser.files() == 0) sheet_nothing(k, band, shown);
  sheet_range(k, band, from, shown, static_cast<int>(list.size()));
}

}  // namespace ge::ui
