// The engine's look of the recordings page, over the whole frame: the search line, the rows (when,
// the map, who played and the score), the panel of the row picked beside them on a wide screen, the
// scores over the whole screen, and the folders.
//
// ge:summary The recordings page drawn: search line, rows, the picked match, scores, folders
// ge:keywords demos-page recordings-page search-line match-panel full-screen-scores folder-rows
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#include <algorithm>
#include <cmath>

#include "replay/recordings_page_state.hpp"
#include "ui/font.hpp"

namespace ge::replay {

namespace {

using ui::Align;
using ui::Color;
using ui::Font;
using ui::Rect;

constexpr std::string_view kDots = "...";
constexpr Color kShade{0, 0, 0, 0.72f};

// `t` cut to `width`, dots at its end, or at its start where the end says more (a path).
std::string fitted(const Font& f, float size, std::string_view t, float width, bool keep_end) {
  if (f.advance(t, size) <= width) return std::string(t);
  const float room = std::max(0.0f, width - f.advance(kDots, size));
  if (!keep_end) return std::string(t.substr(0, f.fit(t, size, room))).append(kDots);
  size_t from = 0;
  while (from < t.size() && f.advance(t.substr(from), size) > room) {
    from++;
    while (from < t.size() && (static_cast<unsigned char>(t[from]) & 0xC0) == 0x80) from++;
  }
  return std::string(kDots).append(t.substr(from));
}

struct Column {
  float x = 0, width = 0;
  Align align = Align::left;
};

// A frame's measures. Everything stands off the short side, so a phone and a wall screen agree.
struct Sheet {
  ui::DrawList& out;
  const ui::MenuStyle& style;
  const Font& bold = style.title_font ? *style.title_font : ui::ui_font(ui::Weight::semibold);
  const Font& plain = style.small_font ? *style.small_font : ui::ui_font(ui::Weight::medium);
  float w = static_cast<float>(out.width()), h = static_cast<float>(out.height());
  float unit = std::min(w, h) / 720;
  bool tall = h > w;
  float edge = unit * (tall ? 24.0f : 48.0f);
  float word = std::max(unit, 0.6f) * style.small_size;
  float title = std::max(unit, 0.6f) * style.title_size;
  float row = word * 1.9f;
  float foot = h - edge;             // the keys' baseline
  float said = foot - word * 1.7f;   // the note's
  float head = edge + title * 1.5f;  // where what is under the title begins

  void text(const Font& f, float size, const Column& c, float base, std::string_view t, Color ink,
            bool keep_end = false) const {
    const float x = c.align == Align::left    ? c.x
                    : c.align == Align::right ? c.x + c.width
                                              : c.x + c.width / 2;
    out.text(f, size, x, base, fitted(f, size, t, c.width, keep_end), ink, c.align);
  }
  float base(const Rect& r) const { return r.y + r.h / 2 + word * 0.34f; }
  Rect inner(const Rect& r) const {
    return {r.x + word * 0.6f, r.y, std::max(0.0f, r.w - word * 1.2f), r.h};
  }
};

std::string number(int32_t v) { return v == kNoFigure ? std::string("-") : std::to_string(v); }

void title(const Sheet& k, std::string_view left, std::string_view right) {
  const float base = k.edge + k.title * 0.8f;
  const float used =
      k.out.text(k.bold, k.title, k.edge, base, left, k.style.text, Align::left, k.style.tracking);
  const float from = k.edge + used + k.word;
  k.text(k.plain, k.word, {from, std::max(0.0f, k.w - k.edge - from), Align::right}, base, right,
         k.style.text_dim);
}

void footer(const Sheet& k, std::string_view keys, std::string_view note, std::string_view about,
            std::vector<std::string>& faults) {
  const Column all{k.edge, k.w - 2 * k.edge};
  if (k.plain.advance(keys, k.word) > all.width)
    faults.push_back("the keys are wider than the screen at " + std::to_string(k.out.width()) +
                     "x" + std::to_string(k.out.height()));
  k.text(k.plain, k.word, all, k.foot, keys, k.style.text_dim);
  if (!note.empty())
    k.text(k.plain, k.word, all, k.said, note, k.style.accent_hi);
  else
    k.text(k.plain, k.word, all, k.said, about, k.style.text_dim, true);
}

// The scores of a match in `box`: its teams when it had them, then who played. As many as fit.
void scores(const Sheet& k, const RecordingsPage& page, const RecordingFacts& f, const Rect& box) {
  const Rect in = k.inner(box);
  const float figure = k.word * 3.4f;
  const bool wide = in.w > figure * 6;
  const Column name{in.x, in.w - figure * (wide ? 3.0f : 1.0f)};
  const auto col = [&](float from_right) {
    return Column{in.x + in.w - figure * from_right, figure, Align::right};
  };
  float y = box.y;
  const auto line = [&] {
    const Rect r{box.x, y, box.w, k.row * 0.9f};
    y += r.h;
    return r;
  };
  const auto room = [&] { return y + k.row * 0.9f <= box.bottom() + 0.5f; };
  std::vector<RecordedTeam> teams = f.teams;
  std::stable_sort(teams.begin(), teams.end(),
                   [](const RecordedTeam& a, const RecordedTeam& b) { return a.score > b.score; });
  for (const RecordedTeam& t : teams) {
    if (!room()) return;
    const float base = k.base(line());
    k.text(k.bold, k.word * 1.15f, name, base, page.plain(t.name), k.style.text);
    k.text(k.bold, k.word * 1.15f, col(1), base, number(t.score), k.style.text);
  }
  if (f.players.empty() || !room()) return;
  const float head = k.base(line());
  k.text(k.plain, k.word * 0.8f, name, head, "PLAYER", k.style.text_dim);
  k.text(k.plain, k.word * 0.8f, col(wide ? 3.0f : 1.0f), head, "SCORE", k.style.text_dim);
  if (wide) {
    k.text(k.plain, k.word * 0.8f, col(2), head, "DEATHS", k.style.text_dim);
    k.text(k.plain, k.word * 0.8f, col(1), head, "PING", k.style.text_dim);
  }
  bool shaded = false;
  for (const size_t i : board_order(f)) {
    if (!room()) return;
    const RecordedPlayer& p = f.players[i];
    const Rect r = line();
    if (shaded) k.out.rect(r, k.style.slab, 0);
    shaded = !shaded;
    const float base = k.base(r);
    const Color ink = p.spectator ? k.style.text_dim : k.style.text;
    std::string who = page.plain(p.name);
    if (f.teamplay && !p.team.empty() && !p.spectator) who += "   " + page.plain(p.team);
    k.text(k.plain, k.word, name, base, who, ink);
    k.text(k.plain, k.word, col(wide ? 3.0f : 1.0f), base,
           p.spectator ? "WATCHED" : number(p.score), ink);
    if (wide && !p.spectator) {
      k.text(k.plain, k.word, col(2), base, number(p.deaths), ink);
      k.text(k.plain, k.word, col(1), base, number(p.ping), ink);
    }
  }
}

std::string map_line(const RecordingFacts& f) {
  if (f.map.empty()) return f.name;
  return f.map_title.empty() ? f.map : f.map + "   " + f.map_title;
}

std::string match_line(const RecordingFacts& f) {
  std::string out = when_text(f);
  for (const std::string& part : {length_text(f), f.mode, f.server})
    if (!part.empty()) out += "   " + part;
  return out;
}

std::string about_line(const RecordingFacts& f) {
  if (f.read == ReadState::refused) return f.why;
  return f.path;
}

void search_line(const Sheet& k, const RecordingsPage& page, const Rect& box) {
  k.out.rect(box, k.style.slab, k.style.radius * k.unit);
  const Rect in = k.inner(box);
  const float base = k.base(box);
  const bool none = page.words().empty();
  const std::string shown = fitted(
      k.plain, k.word, none ? "Type a map, a player, a team, a score or a date" : page.words(),
      in.w - k.word, !none);
  const float end =
      in.x + k.out.text(k.plain, k.word, in.x, base, shown, none ? k.style.text_dim : k.style.text);
  if (page.typing())
    k.out.rect(
        {end + k.word * 0.12f, box.y + box.h * 0.22f, std::max(1.0f, k.word * 0.1f), box.h * 0.56f},
        k.style.accent_hi);
}

void list_row(const Sheet& k, const RecordingsPage& page, const RecordingFacts& f, const Rect& box,
              bool on) {
  k.out.rect(box, on ? k.style.accent : k.style.slab, k.style.radius * k.unit);
  const Rect in = k.inner(box);
  const Color ink = on ? k.style.text_focus : k.style.text;
  const Color dim = on ? k.style.text_focus : k.style.text_dim;
  const float base = k.base(box), gap = k.word * 0.8f;
  const float date = std::min(k.word * 4.8f, in.w * 0.3f), map = in.w * (k.tall ? 0.24f : 0.2f);
  k.text(k.plain, k.word * 0.9f, {in.x, date}, base, when_text(f).substr(0, 10), dim);
  const float at = in.x + date + gap, rest = in.x + in.w - (at + map + gap);
  std::string who = sides_text(f, [&](std::string_view s) { return page.plain(s); }, 4);
  if (f.read == ReadState::waiting) who = "NOT READ YET";
  if (f.read == ReadState::refused) who = "CANNOT BE READ";
  if (f.map.empty()) {  // it says little of itself: its file's name does
    k.text(k.bold, k.word, {at, map + gap + rest * 0.55f}, base, f.name, ink);
    k.text(k.plain, k.word * 0.9f, {at + map + gap + rest * 0.6f, rest * 0.4f, Align::right}, base,
           who, dim);
    return;
  }
  k.text(k.bold, k.word, {at, map}, base, f.map, ink);
  k.text(k.plain, k.word, {at + map + gap, rest}, base, who, ink);
}

std::string range(size_t from, size_t shown, size_t all) {
  if (shown >= all) return std::to_string(all);
  return std::to_string(from + 1) + "-" + std::to_string(from + shown) + " OF " +
         std::to_string(all);
}

// Rows from `top` down to the footer: how many fit and where each stands.
struct Band {
  Rect box;
  float row = 0;
  size_t fits = 1;
  Rect slot(size_t i, float gap) const {
    return {box.x, box.y + row * static_cast<float>(i), box.w, row - gap};
  }
};

Band band(const Sheet& k, float top, float width) {
  const float end = k.said - k.word * 1.6f;
  Band b{{k.edge, top, width, std::max(k.row, end - top)}, k.row};
  b.fits = std::max<size_t>(1, static_cast<size_t>(b.box.h / b.row));
  return b;
}

std::string at_work(const LibraryState& s) {
  if (s.paused) return "READING WAITS FOR THE MATCH";
  if (!s.at_work) return {};
  return "READING " + std::to_string(s.read + s.refused) + " OF " + std::to_string(s.found);
}

void nothing(const Sheet& k, const RecordingsPage& page, const Rect& box) {
  const LibraryState s = page.library_state();
  const bool asked = !page.words().empty();
  const float y = box.y + box.h * 0.4f;
  const Column mid{box.x, box.w, Align::center};
  k.text(k.bold, k.title * 0.7f, mid, y, asked ? "NOTHING FOUND" : "NO DEMOS YET", k.style.text);
  k.text(k.plain, k.word, mid, y + k.word * 1.8f,
         s.at_work ? "Your folders are still being read."
         : asked   ? "Try fewer words, or part of a name."
                   : "Record a match, or press TAB and add a folder that has some.",
         k.style.text_dim);
}

void list_view(const Sheet& k, RecordingsPage& page, std::vector<Rect>& boxes) {
  const float full = k.w - 2 * k.edge;
  const Rect search{k.edge, k.head, full, k.row};
  search_line(k, page, search);
  // On a wide screen the row picked is told of beside the list.
  const float gap = k.word * 1.2f, list_w = k.tall ? full : full * 0.6f;
  const Band b = band(k, search.bottom() + k.word * 0.7f, list_w);
  const size_t from = page.first_row(b.fits), all = page.count();
  const size_t shown = std::min(b.fits, all - std::min(from, all));
  for (size_t i = 0; i < shown; i++) {
    boxes.push_back(b.slot(i, 3 * k.unit));
    list_row(k, page, page.row(from + i), boxes.back(), from + i == page.selected());
  }
  if (all == 0) nothing(k, page, {k.edge, b.box.y, full, b.box.h});
  title(k, "DEMOS",
        all == 0 ? at_work(page.library_state())
                 : range(from, shown, all) + "   " + at_work(page.library_state()));
  const RecordingFacts* f = page.selection();
  if (f == nullptr || k.tall) return;
  const Rect panel{k.edge + list_w + gap, b.box.y, full - list_w - gap, b.box.h};
  k.out.rect(panel, k.style.slab, k.style.radius * k.unit);
  const Rect in = k.inner(panel);
  float y = panel.y + k.word * 1.7f;
  k.text(k.bold, k.word * 1.3f, {in.x, in.w}, y, map_line(*f), k.style.text);
  y += k.word * 1.4f;
  k.text(k.plain, k.word * 0.9f, {in.x, in.w}, y, match_line(*f), k.style.text_dim);
  y += k.word * 0.8f;
  scores(k, page, *f, {panel.x, y, panel.w, panel.bottom() - k.word * 0.5f - y});
}

void board_view(const Sheet& k, const RecordingsPage& page) {
  const RecordingFacts* f = page.selection();
  if (f == nullptr) return;
  title(k, map_line(*f), "");
  const float width = std::min(k.w - 2 * k.edge, k.word * 52), x = (k.w - width) / 2;
  k.text(k.plain, k.word, {k.edge, k.w - 2 * k.edge}, k.head + k.word * 0.4f, match_line(*f),
         k.style.text_dim);
  const float top = k.head + k.word * 1.6f;
  const Rect box{x, top, width, k.said - k.word * 1.6f - top};
  if (f->players.empty() && f->teams.empty())
    k.text(k.plain, k.word, {x, width, Align::center}, top + box.h * 0.4f,
           "This demo does not say who played.", k.style.text_dim);
  else
    scores(k, page, *f, box);
}

void folder_view(const Sheet& k, RecordingsPage& page, std::vector<Rect>& boxes) {
  title(k, "FOLDERS", at_work(page.library_state()));
  const Band b = band(k, k.head, k.w - 2 * k.edge);
  const std::vector<RecordingsPage::Folder>& all = page.folders();
  const size_t from = page.first_row(b.fits);
  for (size_t i = from; i < std::min(from + b.fits, all.size() + 1); i++) {
    const bool on = i == page.folder_selected();
    boxes.push_back(b.slot(i - from, 3 * k.unit));
    k.out.rect(boxes.back(), on ? k.style.accent : k.style.slab, k.style.radius * k.unit);
    const Rect in = k.inner(boxes.back());
    const float base = k.base(boxes.back()), side = k.word * 7;
    const Color ink = on ? k.style.text_focus : k.style.text;
    if (i == all.size()) {
      k.text(k.bold, k.word, {in.x, in.w}, base, "ADD A FOLDER", ink);
      continue;
    }
    k.text(k.plain, k.word, {in.x, in.w - side}, base, all[i].path, ink, true);
    if (all[i].own)
      k.text(k.plain, k.word * 0.9f, {in.x + in.w - side, side, Align::right}, base,
             "THE GAME'S OWN", on ? k.style.text_focus : k.style.text_dim);
  }
}

std::string_view keys_of(const RecordingsPage& page, bool tall) {
  switch (page.view()) {
    case RecordingsView::board:
      return tall ? "ENTER PLAY   SPACE BACK" : "ENTER PLAY   UP/DOWN NEXT DEMO   SPACE BACK";
    case RecordingsView::folders:
      return tall ? "ENTER CHOOSE   DEL REMOVE   ESC BACK"
                  : "ENTER CHOOSE A FOLDER   DEL REMOVE FROM THE LIST   ESC BACK";
    default:
      if (tall) return "ENTER PLAY   SPACE SCORES   TAB FOLDERS";
      return page.typing() ? "ENTER PLAY   UP/DOWN PICK   ESC CLEAR   TAB FOLDERS"
                           : "ENTER PLAY   SPACE SCORES   TAB FOLDERS   TYPE TO SEARCH   ESC BACK";
  }
}

}  // namespace

void RecordingsPage::draw(ui::DrawList& out, const ui::MenuStyle& style) {
  refresh();
  State& st = *st_;
  st.faults.clear();
  const Sheet k{out, style};
  out.rect({0, 0, k.w, k.h}, kShade);
  std::vector<Rect> boxes;
  if (st.view == RecordingsView::board)
    board_view(k, *this);
  else if (st.view == RecordingsView::folders)
    folder_view(k, *this, boxes);
  else
    list_view(k, *this, boxes);
  const RecordingFacts* f = st.view == RecordingsView::folders ? nullptr : selection();
  footer(k, keys_of(*this, k.tall), st.note, f != nullptr ? about_line(*f) : "", st.faults);
  take_rows(std::move(boxes));
}

}  // namespace ge::replay
