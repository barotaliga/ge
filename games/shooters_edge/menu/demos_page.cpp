// The demos page: where it opens, the keys, the check, the places and the list drawn
// (demos_page.hpp).
//
// ge:summary The demos page: its opening folder, keys, check, places, list, footer, empty folder
// ge:keywords demos page browse places rows footer check draw menu_demo_dir menu_demo_sort
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/demos_page.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include "console/console.hpp"
#include "ui/font.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
namespace gv = ge::vfs;

constexpr std::string_view kTitle = "DEMOS";
constexpr std::string_view kHelp =
    "ENTER PLAY   LEFT/RIGHT PLACES   BACKSPACE UP   R RELIST   ESC BACK";

std::string fit(const ui::Font& font, std::string_view text, float size, float width) {
  const size_t n = font.fit(text, size, width);
  if (n >= text.size()) return std::string(text);
  const size_t m = font.fit(text, size, std::max(0.0f, width - font.advance("...", size)));
  return std::string(text.substr(0, m)) + "...";
}

// A path cut from the left to `width`: the folder's own name is what the player needs to see.
std::string fit_left(const ui::Font& font, std::string_view text, float size, float width) {
  if (font.advance(text, size) <= width) return std::string(text);
  const float room = std::max(0.0f, width - font.advance("...", size));
  size_t from = 0;
  while (from < text.size() && font.advance(text.substr(from), size) > room) from++;
  return "..." + std::string(text.substr(from));
}

}  // namespace

void DemosPage::add_cvars(ge::console::Console& con) {
  con_ = &con;
  con.cvars().bind({.name = "menu_demo_dir",
                    .fallback = "",
                    .flags = ge::console::kArchive,
                    .help = "The folder DEMOS opens on, the one the last demo played from.",
                    .kind = ge::console::CvarKind::text,
                    .values = "\"\": the game's folder (the default); TEXT: that folder"},
                   &last_dir_);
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

void DemosPage::open() {
  std::vector<gv::Place> places = game_places_;
  for (gv::Place& p : player_places_.empty() ? gv::user_places() : player_places_)
    places.push_back(std::move(p));
  browser_.set_places(places);
  browser_.set_order(order_);
  facts_.clear();
  refused_ = false;
  first_ = 0;
  packs_place_ = packed_.empty() ? -1 : static_cast<int>(game_places_.size());
  in_packs_ = false;
  packed_at_ = std::clamp(packed_at_, 0, std::max(0, static_cast<int>(packed_.size()) - 1));
  if (!last_dir_.empty() && browser_.open(last_dir_)) return;
  for (const gv::Place& p : places)
    if (browser_.open(p.path)) return;
}

int DemosPage::hit_row(float x, float y) const {
  for (size_t i = 0; i < cells_.size(); i++)
    if (cells_[i].contains(x, y)) return first_ + static_cast<int>(i);
  return -1;
}

int DemosPage::hit_place(float x, float y) const {
  for (size_t i = 0; i < chips_.size(); i++)
    if (chips_[i].contains(x, y)) return static_cast<int>(i);
  return -1;
}

const gv::FolderEntry* DemosPage::selection() const {
  if (!in_packs_) return browser_.selection();
  return packed_.empty() ? nullptr : &packed_[static_cast<size_t>(packed_at_)];
}

std::vector<std::string> DemosPage::place_names() const {
  std::vector<std::string> out;
  for (const gv::Place& p : browser_.places()) out.push_back(p.name);
  if (packs_place_ >= 0)
    out.insert(out.begin() + std::min<ptrdiff_t>(packs_place_, out.size()), "PACKS");
  return out;
}

int DemosPage::place() const {
  if (in_packs_) return packs_place_;
  const int at = browser_.place();
  return at >= 0 && packs_place_ >= 0 && at >= packs_place_ ? at + 1 : at;
}

bool DemosPage::show_place(int index) {
  if (index == packs_place_ && packs_place_ >= 0) {
    in_packs_ = true;
    first_ = 0;
    return true;
  }
  const int folder = packs_place_ >= 0 && index > packs_place_ ? index - 1 : index;
  const std::vector<gv::Place>& places = browser_.places();
  if (folder < 0 || folder >= static_cast<int>(places.size())) return false;
  if (!browser_.open(places[static_cast<size_t>(folder)].path)) return false;
  in_packs_ = false;
  return true;
}

void DemosPage::step_place(int by) {
  const int count = static_cast<int>(browser_.places().size()) + (packs_place_ >= 0 ? 1 : 0);
  if (count == 0) return;
  const int from = place() < 0 ? (by > 0 ? -1 : count) : place();
  for (int k = 1; k <= count; k++)  // a place that no longer opens is passed over
    if (show_place(((from + by * k) % count + count) % count)) return;
}

DemosAction DemosPage::input_packs(const ui::MenuInput& in) {
  if (in.back) return DemosAction::leave;
  const int n = static_cast<int>(packed_.size());
  if (in.up) packed_at_--;
  if (in.down) packed_at_++;
  bool go = in.accept;
  if (in.pointer_moved || in.click) {
    const int pointed = hit_row(in.pointer_x, in.pointer_y);
    if (pointed >= 0 && pointed < n) {
      packed_at_ = pointed;
      go = go || in.click;
    }
  }
  packed_at_ = std::clamp(packed_at_, 0, std::max(0, n - 1));
  if (!go || n == 0) return DemosAction::none;
  packed_chosen_ = packed_[static_cast<size_t>(packed_at_)].path;
  facts_ = "from the game's own files";
  return DemosAction::play;
}

int DemosPage::first_row(int fits) {
  fits = std::max(1, fits);
  browser_.set_page_rows(fits);
  const int n = static_cast<int>(rows().size()), at = selected();
  if (at < first_) first_ = at;
  if (at >= first_ + fits) first_ = at - fits + 1;
  first_ = std::clamp(first_, 0, std::max(0, n - fits));
  return first_;
}

void DemosPage::set_boxes(std::vector<ui::Rect> rows, std::vector<DemosButton> buttons,
                          std::vector<std::string> problems) {
  cells_ = std::move(rows);
  chips_.clear();
  buttons_ = std::move(buttons);
  problems_ = std::move(problems);
}

DemosAction DemosPage::input(const ui::MenuInput& in) {
  if (in.click) {  // a look's own buttons first
    for (const DemosButton& b : buttons_) {
      if (!b.box.contains(in.pointer_x, in.pointer_y)) continue;
      if (b.press == DemosPress::leave) return DemosAction::leave;
      if (b.press == DemosPress::open) {
        ui::MenuInput go;
        go.accept = true;
        return input(go);
      }
      ui::MenuInput turn;
      (b.press == DemosPress::next_place ? turn.right : turn.left) = true;
      return input(turn);
    }
  }
  if (in.click) {
    if (const int p = hit_place(in.pointer_x, in.pointer_y); p >= 0) {
      show_place(p);
      refused_ = false;
      return DemosAction::none;
    }
  }
  if (in.left || in.right) {
    step_place(in.right ? 1 : -1);
    if (refused_) browser_.set_note({});
    refused_ = false;
    return DemosAction::none;
  }
  if (in_packs_) return input_packs(in);
  if (in.refresh) {
    browser_.set_order(order_);
    browser_.rescan();
    return DemosAction::none;
  }
  gv::BrowseInput bi;
  bi.up = in.up;
  bi.down = in.down;
  bi.accept = in.accept;
  bi.back = in.back;
  bi.parent = in.del;
  if (in.pointer_moved || in.click) bi.pointed = hit_row(in.pointer_x, in.pointer_y);
  bi.click = in.click && bi.pointed >= 0;
  const std::string before = browser_.dir();
  const gv::BrowseAction a = browser_.input(bi);
  if (a == gv::BrowseAction::leave) return DemosAction::leave;
  if (a == gv::BrowseAction::opened || a == gv::BrowseAction::moved || browser_.dir() != before) {
    if (refused_) browser_.set_note({});
    refused_ = false;
  }
  if (a != gv::BrowseAction::chosen) return DemosAction::none;
  std::string facts, why;
  if (check_ && !check_(browser_.chosen(), facts, why)) {
    browser_.set_note(why);
    refused_ = true;
    return DemosAction::none;
  }
  facts_ = facts;
  if (con_ != nullptr)
    con_->cvars().set("menu_demo_dir", browser_.dir(), ge::console::Source::code);
  return DemosAction::play;
}

void DemosPage::draw(ui::DrawList& list, int width, int height, const ui::MenuStyle& style) {
  problems_.clear();
  cells_.clear();
  chips_.clear();
  buttons_.clear();
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  const float s = std::min(w, h) / 720.0f;
  const bool portrait = h > w;
  const ui::Font& bold = style.title_font ? *style.title_font : ui::ui_font(ui::Weight::semibold);
  const ui::Font& small = style.small_font ? *style.small_font : ui::ui_font(ui::Weight::medium);
  const float margin = (portrait ? 24.0f : 48.0f) * s;
  const float ts = std::max(s, 0.75f);
  const float title = style.title_size * ts, word = style.small_size * ts;
  const float line = word * 1.6f;
  const float inner = w - 2 * margin;
  list.rect({0, 0, w, h}, ui::hex(0x000000, 0.66f));

  // The title row: the page's name, then the folder open (its tail kept when it is long).
  const float title_base = margin + title;
  list.text(bold, title, margin, title_base, kTitle, style.text, ui::Align::left, style.tracking);
  const float title_w = bold.advance(kTitle, title, style.tracking);
  const std::string dir = where();
  float row_y = title_base;
  if (portrait) {
    row_y += line;
    list.text(small, word, margin, row_y, fit_left(small, dir, word, inner), style.text_dim);
  } else {
    list.text(small, word, w - margin, title_base,
              fit_left(small, dir, word, inner - title_w - 32 * s), style.text_dim,
              ui::Align::right);
  }

  // The places: chips in a row (wrapped on a narrow screen), the one the folder is in lit.
  const int here = place();
  const float chip_h = std::max(word * 1.7f, 30 * s);
  const float pad = 14 * s, gap = 8 * s;
  float cx = margin, cy = row_y + line * 0.8f;
  const std::vector<std::string> places = place_names();
  for (size_t i = 0; i < places.size(); i++) {
    const float cw = small.advance(places[i], word * 0.85f) + 2 * pad;
    if (cx > margin && cx + cw > margin + inner) {
      cx = margin;
      cy += chip_h + gap;
    }
    const ui::Rect chip{cx, cy, cw, chip_h};
    chips_.push_back(chip);
    const bool lit = static_cast<int>(i) == here;
    list.rect(chip, lit ? style.accent : style.slab, style.radius * s);
    list.text(small, word * 0.85f, cx + pad, cy + chip_h * 0.5f + word * 0.3f, places[i],
              lit ? style.text_focus : style.text);
    cx += cw + gap;
  }

  // The footer: what the check said, or the selected entry's facts, over the keys.
  const float help_base = h - margin;
  const float facts_base = help_base - line * 1.3f;
  list.text(small, word, margin, help_base, fit(small, kHelp, word, inner), style.text_dim);
  const gv::FolderEntry* sel = selection();
  if (!note().empty()) {  // two lines at most, cut at a word, over the keys
    const std::string& note = this->note();
    size_t cut = small.fit(note, word, inner);
    if (cut < note.size()) {
      const size_t space = note.rfind(' ', cut);
      if (space != std::string::npos && space > cut / 2) cut = space;
      list.text(small, word, margin, facts_base - line, note.substr(0, cut), style.accent_hi);
      list.text(small, word, margin, facts_base, fit(small, note.substr(cut + 1), word, inner),
                style.accent_hi);
    } else {
      list.text(small, word, margin, facts_base, note, style.accent_hi);
    }
  } else if (sel != nullptr) {
    const std::string about = in_packs_           ? "IN THE PACKS " + sel->path
                              : sel->name == ".." ? "UP TO " + sel->path
                              : sel->folder       ? "FOLDER " + sel->path
                                                  : sel->path;
    list.text(small, word, margin, facts_base, fit_left(small, about, word, inner), style.text_dim);
  }

  // The rows.
  const float top = cy + chip_h + line * 0.9f;
  const float bottom = facts_base - line * 2.2f;  // room for a two-line note
  const float row_h = std::max(word * 1.9f, 34 * s);
  const int fits = std::max(1, static_cast<int>((bottom - top) / row_h));
  browser_.set_page_rows(fits);
  const std::vector<gv::FolderEntry>& rows = this->rows();
  const int n = static_cast<int>(rows.size());
  const int selected = this->selected();
  if (selected < first_) first_ = selected;
  if (selected >= first_ + fits) first_ = selected - fits + 1;
  first_ = std::clamp(first_, 0, std::max(0, n - fits));
  if (!in_packs_ && browser_.files() == 0) {  // under the folders, when there is room
    const float y = top + static_cast<float>(std::min(n, fits)) * row_h + line * 2;
    if (y + line * 1.4f < bottom + line) {
      list.text(bold, title * 0.6f, w * 0.5f, y, "NO DEMOS HERE", style.text, ui::Align::center,
                style.tracking);
      list.text(
          small, word, w * 0.5f, y + line * 1.4f,
          fit(small, "Recorded games, plain or packed (.gz, .zip, .7z, .rar, .dz, .lzh, .bz2).",
              word, inner),
          style.text_dim, ui::Align::center);
    }
  }
  const float size_w = 110 * s, age_w = portrait ? 0.0f : 150 * s;
  for (int r = first_; r < n && r < first_ + fits; r++) {
    const gv::FolderEntry& e = rows[static_cast<size_t>(r)];
    const ui::Rect cell{margin, top + static_cast<float>(r - first_) * row_h, inner, row_h - 4 * s};
    cells_.push_back(cell);
    const bool on = r == selected;
    list.rect(cell, on ? style.accent : style.slab, style.radius * s);
    const float base = cell.y + cell.h * 0.5f + word * 0.36f;
    const ui::Color tc = on ? style.text_focus : style.text;
    const ui::Color dim = on ? style.text_focus : style.text_dim;
    const float name_w = inner - 24 * s - size_w - age_w;
    if (e.folder) {
      const std::string name = e.name == ".." ? "..  UP A FOLDER" : e.name + "/";
      list.text(bold, word, margin + 12 * s, base, fit(bold, name, word, name_w), tc);
      list.text(small, word * 0.85f, cell.right() - 12 * s, base, "FOLDER", dim, ui::Align::right);
      continue;
    }
    list.text(bold, word, margin + 12 * s, base, fit(bold, e.name, word, name_w), tc);
    if (age_w > 0 && !in_packs_)
      list.text(small, word, cell.right() - 12 * s - size_w, base, gv::age_text(e.age_s), dim,
                ui::Align::right);
    list.text(small, word, cell.right() - 12 * s, base, gv::size_text(e.bytes), dim,
              ui::Align::right);
  }
  if (n > fits) {
    const std::string more = std::to_string(first_ + 1) + "-" +
                             std::to_string(std::min(n, first_ + fits)) + " OF " +
                             std::to_string(n);
    list.text(small, word * 0.85f, w - margin, bottom + line * 0.8f, more, style.text_dim,
              ui::Align::right);
  }
  if (small.advance(kHelp, word) > inner)
    problems_.push_back("the keys are wider than the screen at " + std::to_string(width) + "x" +
                        std::to_string(height));
  if (top + row_h > bottom)
    problems_.push_back("no row fits under the places at " + std::to_string(width) + "x" +
                        std::to_string(height));
}

}  // namespace shooters_edge::menu
