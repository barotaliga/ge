// The gallery's page: the frame's measures, the title row, the footer, the grid, the viewer, the
// question and the empty folder, and the image slots kept between frames.
//
// ge:summary The gallery page drawn: measures, title row, footer, grid, viewer, question, empty
// ge:keywords gallery-page screenshots-page thumbnails viewer delete-question reveal-button
// ge:skill replay ui
// ge:test tests/capture_gallery_page_test.cpp

#include "capture/gallery_page.hpp"

#include <algorithm>
#include <cctype>
#include <deque>
#include <sstream>
#include <vector>

#include "capture/still.hpp"

namespace ge::capture {

namespace {

constexpr std::string_view kTitle = "SCREENSHOTS";
constexpr std::string_view kGridKeys = "ENTER VIEW   DEL DELETE   ESC BACK";
constexpr std::string_view kEmptyKeys = "ESC BACK";  // nothing to view or delete
constexpr std::string_view kViewerKeys = "LEFT/RIGHT PREVIOUS/NEXT   DEL DELETE   ESC BACK";
constexpr std::string_view kAsk = "DELETE THIS SCREENSHOT?";
constexpr std::string_view kAskKeys = "ENTER DELETE   ESC KEEP";
constexpr std::string_view kNone = "NO SCREENSHOTS YET";
constexpr std::string_view kHow = "F12 takes one. They are kept in:";
constexpr std::string_view kUnreadable = "DOES NOT READ";
constexpr std::string_view kDots = "...";
constexpr std::string_view kSep = "  \xC2\xB7  ";  // two spaces, a middle dot, two spaces

std::string upper(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

ui::Color black(float a) { return ui::Color{0, 0, 0, a}; }

}  // namespace

std::string cut_right(const ui::Font& font, float size, std::string_view text, float width) {
  if (font.advance(text, size) <= width) return std::string(text);
  const float room = width - font.advance(kDots, size);
  const size_t keep = room > 0 ? font.fit(text, size, room) : 0;
  return std::string(text.substr(0, keep)).append(kDots);
}

std::string cut_left(const ui::Font& font, float size, std::string_view text, float width) {
  if (font.advance(text, size) <= width) return std::string(text);
  // Every place a letter starts, then the first of them whose tail fits after the dots.
  std::vector<size_t> starts;
  for (size_t at = 0; at < text.size(); ui::next_codepoint(text, at)) starts.push_back(at);
  const auto fits = [&](size_t at) {
    return font.advance(std::string(kDots).append(text.substr(at)), size) <= width;
  };
  const auto found =
      std::partition_point(starts.begin(), starts.end(), [&](size_t at) { return !fits(at); });
  const size_t tail = found == starts.end() ? text.size() : *found;
  return std::string(kDots).append(text.substr(tail));
}

// The picture copies the page keeps between frames: one per grid place and one for the large
// picture, each at a fixed address, recopied only when the gallery's stamp moves.
struct ImageSlot {
  ui::Image image;
  uint64_t stamp = 0;
};

struct ScreenshotGallery::State {
  std::deque<ImageSlot> places;
  ImageSlot large;
  uint64_t counter = 0;
  std::vector<ui::Rect> cells;
  int first = 0;
  std::optional<ui::Rect> reveal;
  std::vector<std::string> faults;

  const ui::Image* take(ImageSlot& slot, const GalleryPicture* pic) {
    if (pic == nullptr) return nullptr;
    const bool fresh = slot.image.revision != 0 && slot.stamp == pic->stamp;
    if (!fresh) {
      const lab::Picture& from = pic->picture;
      slot.image.rgba.assign(from.rgba.begin(), from.rgba.end());
      slot.image.width = from.width;
      slot.image.height = from.height;
      slot.stamp = pic->stamp;
      slot.image.revision = ++counter;
    }
    return &slot.image;
  }
  ImageSlot& place(size_t i) {
    if (places.size() <= i) places.resize(i + 1);
    return places[i];
  }
};

namespace {

// One frame's target, style and fonts; every measure is asked of it as it is needed.
struct Painter {
  ui::DrawList& out;
  const ui::MenuStyle& st;
  const ui::Font& bold;
  const ui::Font& small;
  bool large;  // the large picture up (the viewer, or the question over it)
  std::string manager;
  float w = static_cast<float>(out.width());
  float h = static_cast<float>(out.height());

  bool portrait() const { return h > w; }
  float s() const { return std::min(w, h) / 720; }
  float grown() const { return std::max(s(), 0.75f); }  // text never below three quarters
  float margin() const { return (portrait() ? 24.0f : 48.0f) * s(); }
  float inner() const { return w - 2 * margin(); }
  float title() const { return grown() * st.title_size; }
  float word() const { return grown() * st.small_size; }
  float line() const { return 1.6f * word(); }
  float title_base() const { return margin() + title(); }
  float keys_base() const { return h - margin(); }
  float facts_base() const { return keys_base() - line(); }
  ui::Rect area() const {
    const float top = title_base() + line() * (portrait() ? 2.2f : 1.2f);
    const float bottom = facts_base() - line() * (portrait() ? 2.6f : 1.6f);
    return {margin(), top, inner(), std::max(0.0f, bottom - top)};
  }
  float put(const ui::Font& f, float size, float x, float y, std::string_view t, ui::Color c,
            ui::Align a = ui::Align::left, float track = 0) const {
    return out.text(f, size, x, y, t, c, a, track);
  }
};

std::string count_words(const Gallery& g, bool large) {
  const int n = g.count();
  if (n <= 0) return {};
  if (large) return std::to_string(g.selected() + 1) + " / " + std::to_string(n);
  std::string out = std::to_string(n) + " SCREENSHOT";
  if (n != 1) out += 'S';
  if (g.pages() > 1) {
    out.append(kSep);
    out += "PAGE " + std::to_string(g.page() + 1) + " / " + std::to_string(g.pages());
  }
  return out;
}

void paint_title(const Painter& p, const Gallery& g) {
  const float title_w = p.put(p.bold, p.title(), p.margin(), p.title_base(), kTitle, p.st.text,
                              ui::Align::left, p.st.tracking);
  const std::string side = count_words(g, p.large);
  if (side.empty()) return;
  const bool below = title_w + p.small.advance(side, p.word()) + 24 * p.s() > p.inner();
  if (below)
    p.put(p.small, p.word(), p.margin(), p.title_base() + p.line(), side, p.st.text_dim);
  else
    p.put(p.small, p.word(), p.w - p.margin(), p.title_base(), side, p.st.text_dim,
          ui::Align::right);
}

std::string facts_of(const GalleryEntry& e) {
  const std::string pieces[] = {
      e.taken,
      e.width > 0 ? std::to_string(e.width) + " x " + std::to_string(e.height) : std::string(),
      upper(still_extension(e.format)),
      size_text(e.bytes),
  };
  std::ostringstream line;
  std::string_view gap;
  for (const std::string& piece : pieces) {
    if (piece.empty()) continue;
    line << gap << piece;
    gap = kSep;
  }
  return line.str();
}

// The keys line: the reveal words on the right when there are pictures, the keys left of them.
void paint_keys(const Painter& p, const Gallery& g, ScreenshotGallery::State& st) {
  if (g.count() == 0) {
    p.put(p.small, p.word(), p.margin(), p.keys_base(),
          cut_right(p.small, p.word(), kEmptyKeys, p.inner() - 24 * p.s()), p.st.text_dim);
    return;
  }
  const std::string_view keys =
      (p.large || g.mode() == GalleryMode::confirm) ? kViewerKeys : kGridKeys;
  const std::string reveal = "O SHOW IN " + p.manager;
  const float right = p.w - p.margin();
  const float used =
      p.put(p.small, p.word(), right, p.keys_base(), reveal, p.st.accent_hi, ui::Align::right);
  st.reveal = ui::Rect{right - used, p.keys_base() - p.word(), used, 1.3f * p.word()};
  p.put(p.small, p.word(), p.margin(), p.keys_base(),
        cut_right(p.small, p.word(), keys, p.inner() - used - 24 * p.s()), p.st.text_dim);
}

// The facts line: the gallery's error, or the selected file's name and what is known of it.
void paint_facts(const Painter& p, const Gallery& g) {
  if (const std::string& error = g.error(); !error.empty()) {
    p.put(p.small, p.word(), p.margin(), p.facts_base(),
          cut_right(p.small, p.word(), error, p.inner()), p.st.accent_hi);
    return;
  }
  const GalleryEntry* e = g.current();
  if (e == nullptr) return;
  const std::string name = cut_right(p.bold, p.word(), e->name, p.inner());
  std::string facts = facts_of(*e);
  const float after_name = p.bold.advance(name, p.word()) + 18 * p.s();
  float name_base = p.facts_base(), facts_x = p.margin() + after_name;
  if (after_name + p.small.advance(facts, p.word()) > p.inner()) {
    name_base -= p.line();
    facts_x = p.margin();
    facts = cut_right(p.small, p.word(), facts, p.inner());
  }
  p.put(p.bold, p.word(), p.margin(), name_base, name, p.st.text);
  p.put(p.small, p.word(), facts_x, p.facts_base(), facts, p.st.text_dim);
}

// Where the grid's first cell starts: its middle on the area's middle across, and down too
// unless the grid is taller than the area (then from the area's top).
ui::Vec2 grid_origin(const ui::Rect& area, const GalleryCells& c) {
  const float step_x = c.cell_w + c.gap, step_y = c.cell_h + c.gap;
  const float half_cols = 0.5f * static_cast<float>(c.columns - 1);
  const float half_rows = 0.5f * static_cast<float>(c.rows - 1);
  const ui::Vec2 mid{area.x + 0.5f * area.w, area.y + 0.5f * area.h};
  const float top = mid.y - half_rows * step_y - 0.5f * c.cell_h;
  return {mid.x - half_cols * step_x - 0.5f * c.cell_w, top < area.y ? area.y : top};
}

ui::Box picture_box(const ui::Image& img, ui::Rect within, float radius, float feather) {
  ui::Box shown;
  shown.feather = feather;
  shown.radius = radius;
  shown.uv.w = static_cast<float>(img.width);
  shown.uv.h = static_cast<float>(img.height);
  shown.image = &img;
  shown.rect = ui::contain_rect(img, within);
  return shown;
}

// One grid place: its slab, its thumbnail or the unreadable word, and its ring.
void paint_cell(const Painter& p, Gallery& g, ScreenshotGallery::State& st, const ui::Rect& cell,
                int index, size_t slot) {
  const float round = p.st.radius * p.s();
  p.out.rect(cell, p.st.slab, round);
  if (const ui::Image* thumb = st.take(st.place(slot), g.thumb(index)))
    p.out.box(picture_box(*thumb, ui::inset(cell, 3 * p.s()), round * 0.6f, 1));
  else if (!g.entries()[static_cast<size_t>(index)].error.empty())
    p.put(p.small, p.word(), cell.x + cell.w / 2, cell.y + cell.h / 2 + p.word() * 0.35f,
          kUnreadable, p.st.text_disabled, ui::Align::center);
  ui::Box ring;
  ring.fill = ui::solid(ui::Color{0, 0, 0, 0});
  ring.radius = round;
  ring.rect = cell;
  ring.border = 1;
  ring.border_color = p.st.slab_border;
  if (index == g.selected()) {
    ring.rect = ui::inset(cell, -3 * p.s());
    ring.border = 4 * p.s();
    ring.border_color = p.st.accent_hi;
  }
  p.out.box(ring);
}

void paint_cells(const Painter& p, Gallery& g, const GalleryCells& c,
                 ScreenshotGallery::State& st) {
  st.first = g.first_on_page();
  const int last = std::min(st.first + g.per_page(), g.count());
  const ui::Vec2 origin = grid_origin(p.area(), c);
  ui::Rect cell{origin.x, origin.y, c.cell_w, c.cell_h};
  for (int index = st.first; index < last; ++index) {
    if (!st.cells.empty() && (index - st.first) % c.columns == 0) {
      cell.x = origin.x;
      cell.y += c.cell_h + c.gap;
    }
    st.cells.push_back(cell);
    paint_cell(p, g, st, cell, index, st.cells.size() - 1);
    cell.x += c.cell_w + c.gap;
  }
}

void paint_large(const Painter& p, const Gallery& g, ScreenshotGallery::State& st) {
  const int at = g.selected() - g.first_on_page();
  const bool has_place = g.selected() >= 0 && at >= 0;
  const ui::Image* candidates[2] = {
      st.take(st.large, g.picture()),
      has_place ? st.take(st.place(static_cast<size_t>(at)), g.thumb(g.selected())) : nullptr};
  for (const ui::Image* img : candidates) {
    if (img == nullptr) continue;
    p.out.box(picture_box(*img, p.area(), 0, 0.5f));
    return;
  }
  const GalleryEntry* e = g.current();
  if (e != nullptr && !e->error.empty())
    p.put(p.bold, p.title() * 0.7f, p.w / 2, p.h / 2, kUnreadable, p.st.text_dim,
          ui::Align::center);
}

void paint_nothing(const Painter& p, const Gallery& g, ScreenshotGallery::State& st) {
  const float mid_x = p.w / 2, mid_y = p.h / 2;
  struct Row {
    bool heading;
    float lines;
    std::string text;
    ui::Color color;
  };
  const Row rows[] = {
      {true, 0, std::string(kNone), p.st.text},
      {false, 1.4f, std::string(kHow), p.st.text_dim},
      {false, 2.4f, cut_left(p.small, p.word(), g.dir(), p.inner()), p.st.text_dim},
  };
  for (const Row& r : rows) {
    if (r.heading)
      p.put(p.bold, p.title() * 0.8f, mid_x, mid_y, r.text, r.color, ui::Align::center,
            p.st.tracking);
    else
      p.put(p.small, p.word(), mid_x, mid_y + r.lines * p.line(), r.text, r.color,
            ui::Align::center);
  }
  const float base = mid_y + 3.6f * p.line();
  const float wide = p.put(p.small, p.word(), mid_x, base, "O OPEN IN " + p.manager, p.st.accent_hi,
                           ui::Align::center);
  st.reveal = ui::Rect{mid_x - wide / 2, base - p.word(), wide, p.word() * 1.3f};
}

void paint_ask(const Painter& p, const Gallery& g, ScreenshotGallery::State& st) {
  p.out.rect({0, 0, p.w, p.h}, black(0.5f));
  const float ask_size = p.title() * 0.7f;
  ui::Box panel;
  panel.rect.w = std::min(p.s() * 560, p.inner());
  panel.rect.h = p.line() * 4.6f + ask_size;
  panel.rect.x = (p.w - panel.rect.w) / 2;
  panel.rect.y = (p.h - panel.rect.h) / 2;
  panel.radius = p.st.radius * p.s();
  panel.fill = ui::solid(ui::hex(0x15100c, 0.96f));
  panel.border = p.s() * 2;
  panel.border_color = p.st.accent;
  p.out.box(panel);

  const float room = panel.rect.w - 2 * p.line();
  const float x = panel.rect.x + panel.rect.w / 2;
  const float first = panel.rect.y + p.line() + ask_size;
  const GalleryEntry* e = g.current();
  const float ask_w =
      p.put(p.bold, ask_size, x, first, kAsk, p.st.text, ui::Align::center, p.st.tracking);
  p.put(p.small, p.word(), x, first + 1.5f * p.line(),
        cut_right(p.small, p.word(), e != nullptr ? std::string_view(e->name) : "", room),
        p.st.text_dim, ui::Align::center);
  p.put(p.bold, p.word(), x, first + 3.0f * p.line(), kAskKeys, p.st.accent_hi, ui::Align::center,
        p.st.tracking);
  if (ask_w > room)
    st.faults.push_back("the delete's question is wider than its box at " +
                        std::to_string(p.out.width()) + "x" + std::to_string(p.out.height()));
}

}  // namespace

ScreenshotGallery::ScreenshotGallery() : state_(std::make_unique<State>()) {}
ScreenshotGallery::~ScreenshotGallery() = default;

void ScreenshotGallery::draw(ui::DrawList& out, Gallery& gallery, const ui::MenuStyle& style) {
  State& st = *state_;
  st.faults.clear();
  st.cells.clear();
  st.reveal.reset();
  const GalleryMode mode = gallery.mode();
  const bool large =
      mode == GalleryMode::viewer || (mode == GalleryMode::confirm && gallery.picture() != nullptr);
  const ui::Font& bold = style.title_font ? *style.title_font : ui::ui_font(ui::Weight::semibold);
  const ui::Font& small = style.small_font ? *style.small_font : ui::ui_font(ui::Weight::medium);
  const Painter p{out,   style, bold,
                  small, large, std::string(file_manager_name(desktop.value_or(this_desktop())))};

  // The grid is settled before anything is drawn: the title row counts its pages.
  const ui::Rect area = p.area();
  const GalleryCells cells = gallery_cells(area.w, area.h, p.s() * (p.portrait() ? 150.0f : 230.0f),
                                           p.w / p.h, p.s() * 14);
  const bool grid = !large && gallery.count() > 0;
  if (grid) gallery.set_grid(cells.columns, cells.rows);

  out.rect({0, 0, p.w, p.h}, black(large ? 0.90f : 0.62f));
  paint_title(p, gallery);
  if (grid)
    paint_cells(p, gallery, cells, st);
  else if (large)
    paint_large(p, gallery, st);
  else
    paint_nothing(p, gallery, st);
  paint_keys(p, gallery, st);
  paint_facts(p, gallery);
  if (mode == GalleryMode::confirm) paint_ask(p, gallery, st);
}

std::optional<int> ScreenshotGallery::hit_entry(float x, float y) const {
  const std::vector<ui::Rect>& cells = state_->cells;
  const auto under = std::find_if(cells.begin(), cells.end(),
                                  [x, y](const ui::Rect& r) { return r.contains(x, y); });
  if (under == cells.end()) return std::nullopt;
  return state_->first + static_cast<int>(under - cells.begin());
}

bool ScreenshotGallery::hit_reveal(float x, float y) const {
  const std::optional<ui::Rect>& reveal = state_->reveal;
  return reveal.has_value() && reveal->contains(x, y);
}

const std::vector<std::string>& ScreenshotGallery::problems() const { return state_->faults; }

}  // namespace ge::capture
