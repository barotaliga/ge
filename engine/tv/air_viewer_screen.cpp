// Spectator controls for tuning in (air_viewer_screen.hpp): layout, input and draw calls.
//
// ge:summary Spectator controls for tuning in: layout of the bar and lists, input, draw calls
// ge:keywords tv playlist viewer screen strip panel page keys draw
// ge:skill ui replay
// ge:test tests/tv_air_viewer_screen_test.cpp
#include "tv/air_viewer_screen.hpp"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <string>
#include <utility>

#include "input/names.hpp"
#include "ui/font.hpp"
#include "ui/paint.hpp"

namespace ge::tv {

namespace {

namespace key = input::key;

constexpr int kItemRowsMost = 12;
constexpr int kMenuRowsMost = 8;
constexpr double kBarStaysS = 4;

const ui::Font& face() { return ui::ui_font(); }

float head_h(float s) { return 48 * s; }

float button_width(std::string_view label, float s) {
  return face().advance(label, 17 * s) + 20 * s;
}

bool went_down(std::span<const uint16_t> keys, uint16_t k) {
  return std::ranges::find(keys, k) != keys.end();
}

ui::Rect& slot(AirScreen& g, AirButton b) { return g.buttons[static_cast<size_t>(b)]; }

// ---- layout ------------------------------------------------------------------------------------

struct RightButton {
  AirButton which;
  std::string_view label;
  bool needs_menu;  // only while the node offers playlists
};

// From the bar's right edge inward.
constexpr std::array<RightButton, 5> kRightSide{{
    {.which = AirButton::page, .label = "PLAYLISTS", .needs_menu = true},
    {.which = AirButton::panel, .label = "PLAYLIST", .needs_menu = false},
    {.which = AirButton::shuffle, .label = "SHUFFLE", .needs_menu = false},
    {.which = AirButton::next, .label = "NEXT >", .needs_menu = false},
    {.which = AirButton::prev, .label = "< PREV", .needs_menu = false},
}};

// The bar's frame; returns the top of its buttons.
float lay_frame(AirScreen& g, float width) {
  const float inner = 6 * g.s;
  g.strip = {g.pad, g.pad, width - 2 * g.pad, 30 * g.s + 2 * inner};
  g.text_y = g.strip.y + inner + 21 * g.s;
  return g.strip.y + inner;
}

// The right-hand buttons packed leftward from the bar's edge; returns where the packing stopped.
float pack_right(AirScreen& g, const AirViewer& v, float top) {
  const float gap = 6 * g.s;
  float edge = g.strip.right();
  for (const RightButton& b : kRightSide) {
    if (b.needs_menu && v.node.shelf.empty()) continue;
    const float w = button_width(b.label, g.s);
    edge -= gap + w;
    slot(g, b.which) = {edge, top, w, 30 * g.s};
  }
  return edge - gap;
}

void lay_bar(AirScreen& g, const AirViewer& v, float width) {
  const float top = lay_frame(g, width);
  ui::Rect& sync = slot(g, AirButton::live);
  sync = {g.strip.x + 6 * g.s, top, 0, 30 * g.s};
  if (air_on(v)) sync.w = button_width("BACK TO LIVE", g.s);
  g.title_right = pack_right(g, v, top) - 6 * g.s;
  g.title_left = sync.right() + 12 * g.s;
}

// What a list box needs to be laid out.
struct ListWant {
  int cursor{0};
  int rows{0};
  int most{0};
  int least{0};
  float row_h{0};
};

// The window the boxes centre in: its size, a box's width and the highest a box may start.
struct ListRoom {
  float width{0}, height{0}, box_w{0}, top{0};
};

int rows_on_view(const ListWant& want) {
  return std::max(want.least, std::min(want.rows, want.most));
}

int top_row(const ListWant& want, int shown) {
  const int lowest_top = std::max(0, want.rows - shown);
  return std::clamp(want.cursor - shown / 2, 0, lowest_top);
}

ui::Rect centred(const ListRoom& room, float box_h) {
  const float x = (room.width - room.box_w) / 2;
  const float y = std::max(room.top, (room.height - box_h) / 2);
  return {x, y, room.box_w, box_h};
}

AirList lay_list(const ListWant& want, const ListRoom& room, float s) {
  const int shown = rows_on_view(want);
  const float rows_h = static_cast<float>(shown) * want.row_h;
  return {.box = centred(room, head_h(s) + rows_h + 10 * s),
          .first = top_row(want, shown),
          .shown = shown,
          .row_h = want.row_h};
}

ui::Rect nth_row(const AirList& l, float s, int r) {
  const float down = head_h(s) + static_cast<float>(r - l.first) * l.row_h;
  return {l.box.x, l.box.y + down, l.box.w, l.row_h};
}

int row_at(const AirList& l, float s, float x, float y) {
  const int last = l.first + l.shown;
  for (int r = l.first; r < last; ++r) {
    if (nth_row(l, s, r).contains(x, y)) return r;
  }
  return -1;
}

}  // namespace

AirScreen air_screen(const AirViewer& v, float width, float height) {
  AirScreen g;
  g.s = std::clamp(height / 720.0f, 0.6f, 2.5f);
  const float s = g.s;
  g.pad = 10 * s;
  lay_bar(g, v, width);
  const ListRoom room{.width = width,
                      .height = height,
                      .box_w = std::min(width - 2 * g.pad, 820 * s),
                      .top = g.strip.bottom() + g.pad};
  g.panel = lay_list({.cursor = v.overlay.panel_row,
                      .rows = air_count(v),
                      .most = kItemRowsMost,
                      .least = 0,
                      .row_h = 34 * s},
                     room, s);
  const float menu_row_h = 58 * s;
  const float spare = height - g.strip.bottom() - 3 * g.pad - head_h(s);
  const int fits = static_cast<int>(spare / menu_row_h);
  g.page = lay_list({.cursor = v.overlay.page_row,
                     .rows = air_page_rows(v),
                     .most = std::min(kMenuRowsMost, fits),
                     .least = 1,
                     .row_h = menu_row_h},
                    room, s);
  return g;
}

namespace {

// ---- input -------------------------------------------------------------------------------------

struct Input {
  const AirHands& h;
  bool click{false};

  [[nodiscard]] bool on(const ui::Rect& r) const { return click && r.contains(h.x, h.y); }
  [[nodiscard]] bool key(uint16_t k) const { return went_down(h.keys, k); }
  [[nodiscard]] bool asks(uint16_t k, const ui::Rect& r) const { return key(k) || on(r); }
};

// This frame's hands read against the last frame's: a press that began, and any sign of life.
struct Touch {
  bool press{false};
  bool stirred{false};
};

Touch read_touch(const AirOverlay& o, const AirHands& h) {
  const bool same_place = h.x == o.pointer_x && h.y == o.pointer_y;
  const bool glided = h.x >= 0 && !same_place;
  return Touch{.press = !o.was_down && h.button, .stirred = !h.keys.empty() || h.button || glided};
}

// Keeps the hands for the next frame; a stir holds the bar up a while longer.
void keep_touch(AirOverlay& o, const AirHands& h, const Touch& t, double now_s) {
  o.was_down = h.button;
  o.pointer_x = h.x;
  o.pointer_y = h.y;
  o.strip_until_s = t.stirred ? now_s + kBarStaysS : o.strip_until_s;
}

int schedule_rows(const AirViewer& v) { return air_on(v) ? 1 : 0; }

void open_menu(AirViewer& v, bool open) {
  AirOverlay& o = v.overlay;
  o.panel = false;
  o.page = open;
  if (open) o.page_row = v.play.list < 0 ? 0 : v.play.list + schedule_rows(v);
}

void open_items(AirViewer& v, bool open) {
  AirOverlay& o = v.overlay;
  o.page = false;
  o.panel = open;
  if (open) o.panel_row = std::max(0, v.play.playing);
}

void flip_lists(AirViewer& v, const AirScreen& g, const Input& in) {
  AirOverlay& o = v.overlay;
  const bool menu_key = in.asks(key::a, g.at(AirButton::page)) && !v.node.shelf.empty();
  const bool items_key = in.asks(key::tab, g.at(AirButton::panel)) && air_count(v) > 0;
  const bool back = in.key(key::escape);
  if (menu_key) return open_menu(v, !o.page);
  if (o.page && back) {
    o.page = false;
    return;
  }
  if (items_key) return open_items(v, !o.panel);
  if (back) o.panel = false;
}

// The cursor moved by the arrows; the row chosen by Enter or a click, else -1.
int choose(const AirList& l, float s, int& cursor, int rows, const Input& in) {
  if (in.key(key::down)) cursor = std::min(rows - 1, cursor + 1);
  if (in.key(key::up)) cursor = std::max(0, cursor - 1);
  if (in.key(key::enter)) return cursor;
  if (!in.click) return -1;
  return row_at(l, s, in.h.x, in.h.y);
}

bool clicked_away(const AirList& l, const AirScreen& g, const Input& in) {
  return in.click && !l.box.contains(in.h.x, in.h.y) && !g.strip.contains(in.h.x, in.h.y);
}

void menu_input(AirViewer& v, const AirScreen& g, const Input& in) {
  AirOverlay& o = v.overlay;
  const int lead = schedule_rows(v);
  const int pick = choose(g.page, g.s, o.page_row, air_page_rows(v), in);
  if (pick < 0) {
    const bool started = v.play.playing >= 0 || v.play.wanted >= 0;
    if (started && clicked_away(g.page, g, in)) o.page = false;
    return;
  }
  o.page = false;
  if (pick >= lead) {
    air_open_list(v, pick - lead, 0, 0);
  } else {
    air_live_again(v);
  }
}

void items_input(AirViewer& v, const AirScreen& g, const Input& in) {
  AirOverlay& o = v.overlay;
  const int pick = choose(g.panel, g.s, o.panel_row, air_count(v), in);
  if (pick >= 0) {
    o.panel = false;
    air_play(v, pick, 0);
  } else if (clicked_away(g.panel, g, in)) {
    o.panel = false;
  }
}

void bar_input(AirViewer& v, const AirScreen& g, const Input& in, bool synced) {
  struct Step {
    uint16_t k;
    AirButton b;
    int by;
  };
  for (const Step& st :
       {Step{key::period, AirButton::next, 1}, Step{key::comma, AirButton::prev, -1}}) {
    if (in.asks(st.k, g.at(st.b))) air_skip(v, st.by);
  }
  if (in.asks(key::s, g.at(AirButton::shuffle))) air_shuffle(v, !v.play.shuffled);
  const bool resync = in.asks(key::b, g.at(AirButton::live));
  if (resync && air_on(v) && !synced) air_live_again(v);
}

}  // namespace

bool air_hands(AirViewer& v, const AirScreen& g, const AirHands& h, double now_s,
               double timeline_s) {
  if (!air_showing(v)) return false;
  AirOverlay& o = v.overlay;
  const Touch t = read_touch(o, h);
  keep_touch(o, h, t, now_s);
  const Input in{.h = h, .click = t.press};
  const bool menu_before = o.page;
  const bool items_before = o.panel;
  flip_lists(v, g, in);
  if (menu_before && o.page) menu_input(v, g, in);
  if (o.page) return true;
  if (air_count(v) == 0) return false;
  bar_input(v, g, in, air_live(v, now_s, timeline_s));
  if (items_before && o.panel) items_input(v, g, in);
  return items_before || o.panel;
}

namespace {

// ---- drawing -----------------------------------------------------------------------------------

struct Colours {
  ui::Color box{ui::hex(0x0c1014, 0.92f)};
  ui::Color chosen{ui::hex(0x6cc4ff)};
  ui::Color toggled{ui::hex(0x2f8fdd, 0.85f)};
  ui::Color live{ui::hex(0xe5322d)};
  ui::Color bar{ui::hex(0x0c1014, 0.78f)};
  ui::Color idle{1, 1, 1, 0.16f};
  ui::Color quiet{1, 1, 1, 0.7f};
  ui::Color white{1, 1, 1, 1};
};

// `text`, or as much of it as fits `room` followed by two dots.
std::string shortened(std::string_view text, float px, float room) {
  if (face().advance(text, px) <= room) return std::string(text);
  const float dots = face().advance("..", px);
  const size_t keep = face().fit(text, px, std::max(0.0f, room - dots));
  return std::string(text.substr(0, keep)) + "..";
}

std::string clock_text(int64_t ms) {
  const long long whole_s = static_cast<long long>(ms / 1000);
  char out[24];
  std::snprintf(out, sizeof out, "%lld:%02lld", whole_s / 60, whole_s % 60);
  return out;
}

std::string recordings_text(size_t n) {
  return std::to_string(n) + (n == 1 ? " recording" : " recordings");
}

class Canvas {
 public:
  Canvas(ui::DrawList& out, float s) : out_(out), s_(s) {}

  [[nodiscard]] float s() const { return s_; }
  [[nodiscard]] const Colours& c() const { return c_; }

  float words(float px, float x, float y, std::string_view t, ui::Color ink,
              ui::Align a = ui::Align::left) {
    return out_.text(face(), px * s_, x, y, t, ink, a);
  }

  void fill(const ui::Rect& r, ui::Color ink, float corner) { out_.rect(r, ink, corner * s_); }

  void push(const ui::Rect& r, std::string_view label, ui::Color ink) {
    fill(r, ink, 5);
    words(17, r.x + r.w / 2, r.y + 21 * s_, label, c_.white, ui::Align::center);
  }

  // The red airing mark with its left edge at `x`; `drop` and `line` are offsets from `top`.
  float airing_mark(float x, float top, float drop, float line) {
    const float w = airing_width();
    fill({x, top + drop * s_, w, 18 * s_}, c_.live, 4);
    words(13, x + w / 2, top + line * s_, "ON AIR", c_.white, ui::Align::center);
    return w;
  }
  [[nodiscard]] float airing_width() const { return face().advance("ON AIR", 13 * s_) + 12 * s_; }

  void row_glow(const ui::Rect& r, bool cursor, bool hovered) {
    if (!(cursor || hovered)) return;
    const float inset = 2 * s_;
    const float alpha = cursor ? 0.16f : 0.08f;
    fill({r.x + inset, r.y + inset, r.w - inset * 2, r.h - inset * 2}, ui::Color{1, 1, 1, alpha},
         5);
  }

  void list_frame(const ui::Rect& box, std::string_view title, std::string_view keys) {
    fill(box, c_.box, 10);
    const float margin = 16 * s_;
    words(15, box.right() - margin, box.y + 31 * s_, keys, c_.quiet, ui::Align::right);
    words(22, box.x + margin, box.y + 32 * s_, title, c_.white);
  }

 private:
  ui::DrawList& out_;
  float s_;
  Colours c_;
};

std::string now_running(const AirViewer& v) {
  const auto shelf_title = [&](int i) { return v.node.shelf[static_cast<size_t>(i)].title; };
  if (v.listing.list >= 0) return "Loading " + shelf_title(v.listing.list) + "...";
  const int item = v.play.wanted < 0 ? v.play.playing : v.play.wanted;
  const int total = air_count(v);
  if (item < 0 || item >= total) return {};
  std::string out = playlist_title(air_entries(v)[static_cast<size_t>(item)]);
  out = std::to_string(item + 1) + "/" + std::to_string(total) + "  " + out;
  if (v.play.list >= 0) out = shelf_title(v.play.list) + "  " + out;
  return v.play.wanted >= 0 ? "Loading " + out : out;
}

void draw_bar(Canvas& cv, const AirViewer& v, const AirScreen& g, bool synced) {
  const Colours& c = cv.c();
  cv.fill(g.strip, c.bar, 8);
  const auto lit = [&](bool on) { return on ? c.toggled : c.idle; };
  if (air_on(v)) {
    cv.push(g.at(AirButton::live), synced ? "LIVE" : "BACK TO LIVE", synced ? c.live : c.idle);
  }
  for (const RightButton& b : kRightSide) {
    if (b.needs_menu && v.node.shelf.empty()) continue;
    bool on = false;
    if (b.which == AirButton::shuffle) on = v.play.shuffled;
    if (b.which == AirButton::panel) on = v.overlay.panel;
    if (b.which == AirButton::page) on = v.overlay.page;
    cv.push(g.at(b.which), b.label, lit(on));
  }
  const float px = 18 * g.s;
  cv.words(18, g.title_left, g.text_y, shortened(now_running(v), px, g.title_right - g.title_left),
           c.white);
}

// One row of the playlist menu, read off the viewer.
struct MenuRow {
  bool schedule{false};
  bool chosen{false};
  std::string title, about;
  size_t items{0};
  int64_t length_ms{0};
};

MenuRow menu_row(const AirViewer& v, int r) {
  MenuRow m;
  const int lead = schedule_rows(v);
  m.schedule = r < lead;
  if (m.schedule) {
    m.chosen = v.play.list < 0;
    m.title = "The broadcast";
    m.about = "What everyone sees now, round and round";
    m.items = v.node.air.entries.size();
    m.length_ms = playlist_round_ms(v.node.air);
    return m;
  }
  const NamedPlaylist& p = v.node.shelf[static_cast<size_t>(r - lead)];
  m.chosen = v.play.list == r - lead;
  m.title = p.title;
  m.about = p.description;
  m.items = named_count(p);
  m.length_ms = named_length_ms(p);
  return m;
}

void draw_menu(Canvas& cv, const AirViewer& v, const AirScreen& g) {
  const float s = g.s;
  const Colours& c = cv.c();
  cv.list_frame(g.page.box, "Playlists", "Up/Down  Enter plays  A closes");
  const int last = std::min(g.page.first + g.page.shown, air_page_rows(v));
  for (int r = g.page.first; r < last; ++r) {
    const ui::Rect row = nth_row(g.page, s, r);
    const MenuRow m = menu_row(v, r);
    cv.row_glow(row, r == v.overlay.page_row,
                row.contains(v.overlay.pointer_x, v.overlay.pointer_y));
    std::string facts = recordings_text(m.items);
    if (m.length_ms > 0) facts += "  " + clock_text(m.length_ms);
    const float margin = 16 * s;
    const float line = row.y + 24 * s;
    const float facts_w =
        cv.words(16, row.right() - margin, line, facts, c.quiet, ui::Align::right);
    float x = row.x + margin;
    if (m.schedule) x += cv.airing_mark(x, row.y, 9, 22.5f) + 10 * s;
    const float title_room = row.right() - margin - facts_w - 14 * s - x;
    cv.words(18, x, line, shortened(m.title, 18 * s, title_room), m.chosen ? c.chosen : c.white);
    cv.words(15, row.x + margin, row.y + 45 * s, shortened(m.about, 15 * s, row.w - 36 * s),
             c.quiet);
  }
}

std::string place_text(const PlaylistEntry& e) {
  if (e.game.empty()) return e.map;
  if (e.map.empty()) return e.game;
  return e.game + " " + e.map;
}

void draw_items(Canvas& cv, const AirViewer& v, const AirScreen& g, double now_s) {
  const float s = g.s;
  const Colours& c = cv.c();
  std::string title = "Playlist";
  if (v.play.list >= 0) {
    title = shortened(v.node.shelf[static_cast<size_t>(v.play.list)].title, 22 * s,
                      g.panel.box.w - 290 * s);
  }
  cv.list_frame(g.panel.box, title, "Up/Down  Enter plays  Tab closes");
  const std::vector<PlaylistEntry>& items = air_entries(v);
  const int airing = v.play.list >= 0 ? -1 : air_broadcast(v, now_s).entry;
  const float gap = 14 * s;
  for (int r = g.panel.first; r < g.panel.first + g.panel.shown; ++r) {
    const ui::Rect row = nth_row(g.panel, s, r);
    const PlaylistEntry& e = items[static_cast<size_t>(r)];
    cv.row_glow(row, r == v.overlay.panel_row,
                row.contains(v.overlay.pointer_x, v.overlay.pointer_y));
    const float line = row.y + 23 * s;
    cv.words(17, row.x + 44 * s, line, std::to_string(r + 1), c.quiet, ui::Align::right);
    const std::array<std::string, 2> right_cols{
        e.length_ms > 0 ? clock_text(e.length_ms) : std::string(), place_text(e)};
    float edge = row.right() - 16 * s;
    for (const std::string& col : right_cols) {
      if (col.empty()) continue;
      edge -= cv.words(16, edge, line, col, c.quiet, ui::Align::right) + gap;
    }
    if (r == airing) {
      const float w = cv.airing_width();
      cv.airing_mark(edge - w, row.y, 8, 21.5f);
      edge -= w + gap;
    }
    const float left = row.x + 56 * s;
    cv.words(17, left, line, shortened(playlist_title(e), 17 * s, edge - left),
             r == v.play.playing ? c.chosen : c.white);
  }
}

}  // namespace

void air_draw(ui::DrawList& list, const AirViewer& v, const AirScreen& g, double now_s,
              double timeline_s) {
  if (!air_showing(v)) return;
  Canvas cv(list, g.s);
  const AirOverlay& o = v.overlay;
  const bool synced = air_live(v, now_s, timeline_s);
  const bool lists_shut = !o.panel && !o.page;
  const bool bar_hidden = lists_shut && now_s >= o.strip_until_s && v.play.playing >= 0;
  if (bar_hidden) {
    if (air_on(v)) {
      const std::string_view word = synced ? "LIVE" : "NOT LIVE";
      ui::Rect r = g.at(AirButton::live);
      r.w = button_width(word, g.s);
      cv.push(r, word, synced ? cv.c().live : cv.c().bar);
    }
    return;
  }
  draw_bar(cv, v, g, synced);
  if (o.page) draw_menu(cv, v, g);
  if (!o.page && o.panel) draw_items(cv, v, g, now_s);
}

}  // namespace ge::tv
