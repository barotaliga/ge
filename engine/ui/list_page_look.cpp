// The look at one row of a list page: a picture over the whole window with a dark band above and
// below it, the words on the bands, and the game's board or the page's own table between.
//
// ge:summary The full-window look at a server or a recording: covering picture, bands, the board
// ge:keywords ui look-page cover-picture crop bands scoreboard-box last-seen
// ge:skill ui
// ge:test tests/ui_list_page_test.cpp
#include <algorithm>

#include "ui/list_page_parts.hpp"

namespace ge::ui {
namespace {

constexpr Color kBand{0, 0, 0, 0.72f};

}  // namespace

void draw_covering(DrawList& out, const Rect& box, const Image& picture) {
  if (picture.empty()) return;
  Box b;
  b.rect = box;
  b.image = &picture;
  b.uv = fit_uv(picture, box.w, box.h, Fit::cover);
  b.feather = 0;
  out.box(b);
}

PageBoxes draw_look_page(DrawList& out, const PageLetters& letters, const LookPage& page) {
  PagePen pen(out, letters, page.frame);
  const Rect& f = page.frame;
  if (!page.picture || !page.picture(out, f)) out.rect(f, {0, 0, 0, 1});
  const float m = page_margin(pen), line = letters.line;
  const Rect in{f.x + m, f.y + m, f.w - 2 * m, f.h - 2 * m};

  // The words are measured first: the bands are under them.
  const float left_w = letters.width(pen.shown(page.left));
  const float right_w = letters.width(pen.shown(page.right));
  const bool one = left_w + right_w + 2 * pen.em <= in.w;
  const float under = (page.left.empty() && page.right.empty() ? 0
                       : one                                   ? 1.0f
                                                               : 2.0f) +
                      (page.standing.empty() ? 0 : 1.0f);
  const float band = m + letters.title + line * (0.5f + under);
  out.rect({f.x, f.y, f.w, band}, kBand);
  // The keys are laid once to a list nobody sees, for how high they stand.
  DrawList unseen;
  unseen.begin(out.width(), out.height());
  PagePen probe(unseen, letters, f);
  const float keys_top = draw_page_keys(probe, in, page.keys).y - line * 0.2f;
  const float foot = keys_top - (page.foot.empty() ? 0 : line);
  out.rect({f.x, foot - line * 0.4f, f.w, f.bottom() - foot + line * 0.4f}, kBand);

  pen.title({in.x, in.y}, in.w, page.title);
  float y = in.y + letters.title + line * 0.3f;
  pen.words({in.x, y}, in.w, page.left, LetterRole::value);
  if (!one) y += line;
  pen.words({one ? in.right() - right_w : in.x, y}, one ? right_w : in.w, page.right,
            LetterRole::value);
  if (!page.standing.empty()) {
    if (!(page.left.empty() && page.right.empty())) y += line;
    pen.words({in.x, y}, in.w, page.standing, LetterRole::lit);
  }
  if (!page.foot.empty()) pen.words({in.x, foot}, in.w, page.foot, LetterRole::value);
  const Rect news = draw_page_keys(pen, in, page.keys);
  pen.words({news.x, news.y}, news.w, page.news, LetterRole::lit);

  PageBoxes boxes;
  const Rect board{in.x, f.y + band + line * 0.5f, in.w,
                   std::max(0.0f, foot - line * 0.9f - (f.y + band + line * 0.5f))};
  if (board.h >= line && !(page.board && page.board(out, board))) {
    if (page.people.empty()) {
      pen.words({board.x, board.y + board.h * 0.42f}, board.w, page.nobody, LetterRole::value,
                Align::center);
    } else {
      // As wide as it holds, in the middle, over a shade of its own.
      const float pad = pen.em;
      const PageTable table(pen, page.heads, page.people, std::min(board.w - 2 * pad, 70 * pen.em));
      const float wide = table.width() + 2 * pad;
      const auto fits = static_cast<size_t>(std::max(1.0f, board.h / line - 1.5f));
      const size_t shown = page.people.size() <= fits ? page.people.size() : fits - 1;
      const size_t lines = shown + (shown < page.people.size() ? 2 : 1);
      const Rect at{board.x + (board.w - wide) / 2, board.y, wide,
                    line * (static_cast<float>(lines) + 0.4f)};
      out.rect(at, kBand);
      float ty = at.y + line * 0.3f;
      table.draw_heads(pen, page.heads, {at.x + pad, ty});
      // The one picked stays in sight.
      const auto on = static_cast<size_t>(std::max(page.picked, 0));
      boxes.first = on >= shown ? on - shown + 1 : 0;
      if (page.first) boxes.first = page.first(shown);
      boxes.first = std::min(boxes.first, page.people.size() - shown);
      for (size_t i = boxes.first; i < boxes.first + shown; i++) {
        ty += line;
        boxes.rows.push_back({at.x, ty - (line - letters.high) / 2, at.w, line});
        const bool lit = static_cast<int>(i) == page.picked;
        if (lit) letters.mark(out, boxes.rows.back());
        table.draw(pen, page.heads, {at.x + pad, ty}, page.people[i],
                   row_role(page.people[i], lit));
        if (page.people[i].rule && i + 1 < boxes.first + shown)
          draw_page_rule(pen, {at.x + pad, boxes.rows.back().bottom() - 0.5f, at.w - 2 * pad, 1});
      }
      if (shown < page.people.size())
        pen.words({at.x + pad, ty + line}, wide - 2 * pad,
                  "and " + std::to_string(page.people.size() - shown) + " more", LetterRole::faded);
      boxes.no_room = table.no_room();
    }
  }
  if (page.check) boxes.faults = pen.faults();
  return boxes;
}

}  // namespace ge::ui
