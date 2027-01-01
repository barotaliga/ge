// A menu laid out and drawn, defined: the scale from the screen's shape, the column's place in
// landscape and portrait, the fit-to-screen shrink, a long page's rows in sight, the problems a
// screenshot would show, the highlight's glide, the page's fade, and the slabs, values, sliders and
// small print drawn.
//
// ge:summary The menu view defined: responsive layout, problems, the glide, slabs and values drawn
// ge:keywords ui menu view layout scale portrait landscape problems overflow glide fade slab slider
// ge:keywords scroll long-page rows-in-sight more-mark
// ge:skill ui
// ge:test tests/ui_menu_test.cpp
#include "ui/menu_view.hpp"

#include <algorithm>
#include <utility>

#include "core/libm/libm.hpp"

namespace ge::ui {

namespace {

const Font& title_font(const MenuStyle& s) {
  return s.title_font ? *s.title_font : ui_font(Weight::semibold);
}
const Font& item_font(const MenuStyle& s) {
  return s.item_font ? *s.item_font : ui_font(Weight::semibold);
}
const Font& small_font(const MenuStyle& s) {
  return s.small_font ? *s.small_font : ui_font(Weight::medium);
}

float text_size(const Item& it, const MenuStyle& st) {
  if (it.kind == ItemKind::label) return st.small_size;
  return it.prominent ? st.prominent_size : st.item_size;
}

// A slab's height at the reference scale keeping `share` of its slack: at 1 the style's, at 0
// its words with three twentieths of their size above and below.
float item_height(const Item& it, const MenuStyle& st, float share) {
  if (it.kind == ItemKind::label) return st.small_size * 1.7f;
  const float ease = it.prominent ? st.prominent_height : st.item_height;
  const float tight = std::min(ease, text_size(it, st) * 1.3f);
  return tight + (ease - tight) * share;
}

float item_gap(const MenuStyle& st, float share) { return st.gap * (0.25f + 0.75f * share); }

// The title and the items' height at the reference scale (the hint under them is the small
// print's, apart).
float block_height(const Page& p, const std::vector<size_t>& rows, bool root, const MenuStyle& st,
                   float share) {
  float h = (root ? st.logo_size : st.title_size) * 1.25f + st.gap * 2;
  for (size_t k = 0; k < rows.size(); k++)
    h += item_height(p.items[rows[k]], st, share) + (k ? item_gap(st, share) : 0);
  return h;
}

// The baseline that centres a line of `size` in a box from y to y + h.
float centred_baseline(const Font& f, float size, float y, float h) {
  const VMetrics m = f.metrics(size);
  // Capitals sit between the baseline and about 0.7 of the ascent: centre those, not the ascent.
  const float cap = m.ascent * 0.72f;
  return y + h / 2 + cap / 2;
}

// A box with something in it: a row in sight, a mark that is up.
bool shown(Rect r) { return r.w > 0 && r.h > 0; }

// The rows of a long page in sight, by their place among the rows shown: `from` up to `to`.
struct Stretch {
  size_t from = 0, to = 0;
};

// The stretch of closed-up rows that fits `room` (at the reference scale): from where the page
// stood, moved as little as shows the focus, the heading over it, and the notes under the last
// stop. At least one row, and as many as fit at the page's end.
Stretch rows_in_sight(const Page& p, const std::vector<size_t>& rows, const MenuStyle& st,
                      float room) {
  const size_t n = rows.size();
  if (n == 0) return {};
  // Where an item stands among the rows shown (the last one for an item past them all).
  const auto place = [&](int item) {
    const auto at = std::lower_bound(rows.begin(), rows.end(), static_cast<size_t>(item));
    return std::min(static_cast<size_t>(at - rows.begin()), n - 1);
  };
  const auto stops = [&](size_t k) { return p.items[rows[k]].stop(); };
  const auto row = [&](size_t k) { return item_height(p.items[rows[k]], st, 0); };
  const float gap = item_gap(st, 0);
  const auto down_from = [&](size_t from) {
    size_t to = from + 1;
    for (float h = row(from); to < n && h + gap + row(to) <= room; ++to) h += gap + row(to);
    return to;
  };
  const auto back_from = [&](size_t last) {
    size_t from = last;
    for (float h = row(last); from > 0 && h + gap + row(from - 1) <= room; --from)
      h += gap + row(from - 1);
    return from;
  };
  const size_t stood = place(std::max(p.shown_from, 0));
  size_t from = stood;
  if (p.focus >= 0) {
    const size_t focus = place(p.focus);
    size_t head = focus, tail = focus;
    while (head > 0 && !stops(head - 1)) head--;
    size_t next = focus + 1;
    while (next < n && !stops(next)) next++;
    if (next == n) tail = n - 1;
    from = std::min(from, head);
    if (tail >= down_from(from)) from = back_from(tail);
    // More headings or notes round the focus than the screen holds: the focus itself.
    if (focus < from) from = focus;
    if (focus >= down_from(from)) from = back_from(focus);
  }
  from = std::min(from, back_from(n - 1));
  return {from, down_from(from)};
}

// An arrow head filling the middle of `r`, pointing up or down, over its own shadow as the title
// is, so it reads over a bright backdrop too.
void more_mark(DrawList& dl, Rect r, bool up, Color c, Color shadow) {
  const float half = r.h * 0.9f, deep = r.h * 0.62f, drop = r.h * 0.12f;
  const float mid = r.x + r.w / 2, base = r.y + (r.h + (up ? deep : -deep)) / 2;
  for (const auto& [off, paint] : {std::pair{drop, shadow}, {0.0f, c}}) {
    const float x = mid + off, y = base + off;
    const Vec2 head[3] = {{x - half, y}, {x + half, y}, {x, y + (up ? -deep : deep)}};
    dl.polygon(head, solid(paint));
  }
}

}  // namespace

MenuLayout layout_menu(const Menu& menu, int width, int height, const MenuStyle& st, Rect safe) {
  MenuLayout L;
  L.width = width, L.height = height;
  L.safe = safe.w > 0 && safe.h > 0 ? safe : Rect{0, 0, float(width), float(height)};
  L.portrait = height > width;
  const float size = st.size.clamped();
  // The screen's scale at size 1, then the player's size of it.
  const float full = L.portrait ? L.safe.w / 440.0f : L.safe.h / 720.0f;
  float s = std::max(full, 0.72f) * size;
  const MenuInset keep = menu_inset(height, L.safe.w * (1 - size), L.safe.h * (1 - size), st.size);
  if (st.size.fill) {
    L.safe = {L.safe.x + keep.across, L.safe.y + keep.down, L.safe.w - 2 * keep.across,
              L.safe.h - 2 * keep.down};
  } else if (size < 1) {
    const float w = L.safe.w * size, h = L.safe.h * size;
    const float down = st.size.top ? keep.down : (L.safe.h - h) / 2;
    L.safe = {L.safe.x + (L.safe.w - w) / 2, L.safe.y + down, w, h};
  }
  const Page& p = menu.top();
  const bool root = menu.at_root();
  std::vector<size_t> rows;
  for (size_t i = 0; i < p.items.size(); i++)
    if (menu.shown(p, i)) rows.push_back(i);
  // The small print (the hint, the help, the footer) stays at the screen's scale: a long page
  // shrinks its column, never the words under it.
  const float print = s;
  L.print_scale = print;
  const float margin_of_short = std::min(L.safe.w, L.safe.h) * 0.08f;
  const float help_h = st.small_size * print * 1.8f, hint_h = st.small_size * print * 2.2f;
  float m = 0, avail = 0, share = 1;
  // A column too tall for the screen first closes its slabs up (each gives up the same share of
  // its slack), then shrinks until it fits between the margins and the help line (twice settles
  // it: the margins scale too).
  for (int pass = 0; pass < 3; pass++) {
    m = std::min(st.margin * s, std::max(margin_of_short, 16.0f));
    avail = L.safe.h - 2 * m - help_h - hint_h;
    const float ease = block_height(p, rows, root, st, 1) * s;
    if (ease <= avail) {
      share = 1;
      break;
    }
    const float tight = block_height(p, rows, root, st, 0) * s;
    if (tight <= avail) {
      share = (avail - tight) / (ease - tight);
      break;
    }
    share = 0;
    s *= avail / tight;
  }
  // Past what a player reads, the column shows a stretch of its rows at a size that reads well.
  const float title_block = (root ? st.logo_size : st.title_size) * 1.25f + st.gap * 2;
  const float mark = st.small_size;
  // A player who asks for a smaller menu than that gets it: its rows scroll at the size asked for.
  const float reads_well = std::min(std::max(print * kScrollShare, kLeastScale), print);
  const bool scrolls = s < reads_well * kFitShare;
  Stretch seen{0, rows.size()};
  if (scrolls) {
    s = reads_well, share = 0;
    m = std::min(st.margin * s, std::max(margin_of_short, 16.0f));
    avail = L.safe.h - 2 * m - help_h - hint_h;
    seen = rows_in_sight(p, rows, st, avail / s - title_block - 2 * mark);
  }
  L.scale = s;
  L.squeeze = share;
  const float wider = st.size.fill ? 1 / size : 1;  // the width it had at size 1
  const float cw =
      L.portrait ? L.safe.w - 2 * m : std::min(st.column_width * s * wider, L.safe.w * 0.46f);
  const float bh = (scrolls ? avail : block_height(p, rows, root, st, share) * s) + hint_h;
  float x = st.side == Side::right && !L.portrait ? L.safe.right() - m - cw : L.safe.x + m;
  float y =
      L.portrait ? L.safe.bottom() - m - help_h - bh : L.safe.y + m + (avail + hint_h - bh) / 2;
  if (st.size.top && size < 1) y = L.safe.y + m;
  L.column = {x, y, cw, bh};
  const float title_h = (root ? st.logo_size : st.title_size) * s * 1.25f;
  L.title = {x, y, cw, title_h};
  y += title_h + st.gap * 2 * s;
  L.items.clear();
  if (scrolls) {
    if (seen.from > 0) L.more_above = {x, y, cw, mark * s};
    y += mark * s;
  }
  for (size_t i = 0, k = 0; i < p.items.size(); i++) {  // `k`: this row's place among those shown
    const bool stands = k < rows.size() && rows[k] == i;
    const size_t place = stands ? k++ : k;
    if (!stands || place < seen.from || place >= seen.to) {
      L.items.push_back({x, y, 0, 0});
      continue;
    }
    if (place > seen.from) y += item_gap(st, share) * s;
    const float h = item_height(p.items[i], st, share) * s;
    L.items.push_back({x, y, cw, h});
    y += h;
  }
  if (scrolls) {
    if (seen.to < rows.size()) L.more_below = {x, y, cw, mark * s};
    y = L.column.y + avail;
  }
  L.hint = {x, y + st.gap * s, cw, st.small_size * print * 1.6f};
  const float line = st.small_size * print * 1.6f;
  L.help = {L.safe.x + m, L.safe.bottom() - m * 0.5f - line, L.safe.w / 2 - m, line};
  L.footer = {L.safe.x + L.safe.w / 2, L.help.y, L.safe.w / 2 - m, line};
  // The picture's place: the open side beside the column (landscape), or above it (portrait).
  if (L.portrait) {
    const float top = L.safe.y + m;
    L.preview = {L.safe.x + m, top, L.safe.w - 2 * m, std::max(0.0f, L.column.y - top - m)};
  } else {
    const float left = st.side == Side::right ? L.safe.x + m : L.column.right() + m;
    const float right = st.side == Side::right ? L.column.x - m : L.safe.right() - m;
    const float top = L.safe.y + m, bottom = L.help.y - m * 0.5f;
    L.preview = {left, top, std::max(0.0f, right - left), std::max(0.0f, bottom - top)};
  }
  return L;
}

std::vector<std::string> layout_problems(const Menu& menu, const MenuLayout& L,
                                         const MenuStyle& st) {
  std::vector<std::string> out;
  const Page& p = menu.top();
  const float s = L.scale;
  auto outside = [&](Rect r) {
    return r.x < L.safe.x - 0.5f || r.y < L.safe.y - 0.5f || r.right() > L.safe.right() + 0.5f ||
           r.bottom() > L.safe.bottom() + 0.5f;
  };
  const bool root = menu.at_root();
  const std::string& title = root ? st.logo : p.title;
  const float title_w = title_font(st).advance(title, (root ? st.logo_size : st.title_size) * s);
  if (title_w > L.column.w + 0.5f)
    out.push_back("page '" + p.id + "': its title is " + std::to_string(int(title_w)) +
                  " px wide in a " + std::to_string(int(L.column.w)) +
                  " px column; shorten it or lower MenuStyle::logo_size/title_size");
  const float small = st.small_size * L.print_scale;
  const float corners = small_font(st).advance(st.help, small, st.tracking * L.print_scale * 0.5f) +
                        small_font(st).advance(st.footer, small) + 2 * st.pad * L.print_scale;
  if (corners > L.footer.right() - L.help.x + 0.5f)
    out.push_back("the help and the footer need " + std::to_string(int(corners)) +
                  " px on one line of " + std::to_string(int(L.footer.right() - L.help.x)) +
                  " px; shorten MenuStyle::help or MenuStyle::footer");
  if (p.focus >= 0 && p.focus < static_cast<int>(L.items.size()) &&
      !shown(L.items[static_cast<size_t>(p.focus)]))
    out.push_back("page '" + p.id + "': the focused item is out of sight; lay the page out again " +
                  "after the focus moves");
  float above = L.safe.y - 1;  // the bottom of the row in sight before this one
  for (size_t i = 0; i < p.items.size() && i < L.items.size(); i++) {
    const Item& it = p.items[i];
    const Rect r = L.items[i];
    if (!shown(r)) continue;  // its words are held to their slab when they scroll into sight
    if (outside(r))
      out.push_back("page '" + p.id + "' item '" + it.id +
                    "': its slab leaves the safe area; the page has too many items for the screen");
    if (r.y < above - 0.5f)
      out.push_back("page '" + p.id + "' item '" + it.id + "' overlaps the item above it");
    above = r.bottom();
    if (it.kind == ItemKind::label) continue;
    const float size = text_size(it, st) * s;
    float need = item_font(st).advance(it.text, size, st.tracking * s) + 2 * st.pad * s;
    if (it.disabled && !it.why.empty()) {
      need += item_font(st).advance(it.why, size) + st.pad * s;
    } else if (it.kind == ItemKind::slider) {
      need += r.w * 0.36f;
    } else if (it.kind != ItemKind::action && it.kind != ItemKind::back) {
      need += item_font(st).advance("< " + item_value(it, st.on, st.off) + " >", size) + st.pad * s;
    }
    if (need > r.w + 0.5f)
      out.push_back("page '" + p.id + "' item '" + it.id + "': its words need " +
                    std::to_string(int(need)) + " px in a " + std::to_string(int(r.w)) +
                    " px slab; shorten the text or widen MenuStyle::column_width");
  }
  return out;
}

void MenuView::frame(const Menu& menu, const MenuLayout& layout, double dt_s) {
  const Page& p = menu.top();
  if (p.id != page_) {
    page_ = p.id;
    page_in_ = 0;
    placed_ = false;
  }
  page_in_ = std::min(1.0f, page_in_ + static_cast<float>(dt_s / 0.22));
  if (p.focus < 0 || p.focus >= static_cast<int>(layout.items.size())) return;
  const Rect target = layout.items[static_cast<size_t>(p.focus)];
  if (!shown(target)) return;  // a layout from before the focus moved: the next one shows it
  if (!placed_) {
    glow_ = target;
    placed_ = true;
    return;
  }
  // Closes most of the way in a tenth of a second, whatever the frame rate.
  const auto k = static_cast<float>(1 - core::libm::exp(-dt_s * 30));
  glow_.x += (target.x - glow_.x) * k;
  glow_.y += (target.y - glow_.y) * k;
  glow_.w += (target.w - glow_.w) * k;
  glow_.h += (target.h - glow_.h) * k;
}

void MenuView::settle(const Menu& menu, const MenuLayout& layout) {
  page_ = menu.top().id;
  page_in_ = 1;
  placed_ = false;
  frame(menu, layout, 0);
}

void MenuView::draw(DrawList& dl, const Menu& menu, const MenuLayout& L,
                    const MenuStyle& st) const {
  const Page& p = menu.top();
  const float s = L.scale;
  const bool same_page = p.id == page_;
  const float in = same_page ? page_in_ : 1;
  // A page eases in: it fades up and slides the last few pixels from the column's outer side.
  const float ease = 1 - (1 - in) * (1 - in);
  const float dx = (1 - ease) * 28 * s * (st.side == Side::right && !L.portrait ? 1.0f : -1.0f);
  auto fade = [&](Color c) { return with_alpha(c, c.a * ease); };
  auto moved = [&](Rect r) { return Rect{r.x + dx, r.y, r.w, r.h}; };

  // The title: the game's name on the root page, the page's own above any other.
  const bool root = menu.at_root();
  const std::string& title = root ? st.logo : p.title;
  if (!title.empty()) {
    const float size = (root ? st.logo_size : st.title_size) * s;
    const Rect t = moved(L.title);
    const float base = t.y + t.h * 0.8f;
    const Font& f = title_font(st);
    dl.text(f, size, t.x + 2 * s, base + 3 * s, title, fade(st.shadow), Align::left,
            st.tracking * s);
    dl.text(f, size, t.x, base, title, fade(st.text), Align::left, st.tracking * s);
  }

  // The slabs, then the highlight over the focused one, then the words over both.
  for (size_t i = 0; i < p.items.size() && i < L.items.size(); i++) {
    const Item& it = p.items[i];
    if (it.kind == ItemKind::label || !shown(L.items[i])) continue;
    Box b;
    b.rect = moved(L.items[i]);
    b.radius = st.radius * s;
    b.fill = solid(fade(st.slab));
    b.border = 1;
    b.border_color = fade(st.slab_border);
    dl.box(b);
  }
  const Item* focused = menu.focused();
  if (focused != nullptr && placed_ && same_page) {
    const Rect g = moved(glow_);
    Box shadow;
    shadow.rect = {g.x, g.y + 4 * s, g.w, g.h};
    shadow.radius = st.radius * s;
    shadow.fill = solid(fade(st.shadow));
    shadow.feather = 14 * s;
    dl.box(shadow);
    Box hi;
    hi.rect = g;
    hi.radius = st.radius * s;
    hi.fill = linear(0, 0, 0, g.h, fade(st.accent_hi), fade(st.accent));
    dl.box(hi);
  }
  const Font& f = item_font(st);
  for (size_t i = 0; i < p.items.size() && i < L.items.size(); i++) {
    const Item& it = p.items[i];
    if (!shown(L.items[i])) continue;
    const Rect r = moved(L.items[i]);
    const bool is_focus = focused == &it;
    if (it.kind == ItemKind::label) {
      const Font& sf = small_font(st);
      const float size = st.small_size * s;
      dl.text(sf, size, r.x, r.bottom() - size * 0.45f, it.text, fade(st.text_dim), Align::left,
              st.tracking * s);
      continue;
    }
    const Color c = fade(it.disabled ? st.text_disabled : is_focus ? st.text_focus : st.text);
    const float size = text_size(it, st) * s;
    const float base = centred_baseline(f, size, r.y, r.h);
    dl.text(f, size, r.x + st.pad * s, base, it.text, c, Align::left, st.tracking * s);
    const float right = r.right() - st.pad * s;
    if (it.disabled && !it.why.empty()) {  // why it cannot be changed, where its value would be
      dl.text(f, size, right, base, it.why, c, Align::right);
    } else if (it.kind == ItemKind::slider) {
      const float tw = r.w * 0.3f, th = std::max(3.0f, 5 * s);
      const float tx = right - tw, ty = r.y + r.h / 2 - th / 2;
      const float span = static_cast<float>(it.max - it.min);
      const float share = span > 0 ? static_cast<float>((it.value - it.min) / span) : 0;
      dl.rect({tx, ty, tw, th}, fade(st.track), th / 2);
      dl.rect({tx, ty, tw * share, th}, c, th / 2);
      Box knob;
      knob.rect = {tx + tw * share - th * 1.4f, ty - th * 0.9f, th * 2.8f, th * 2.8f};
      knob.radius = th * 1.4f;
      knob.fill = solid(c);
      dl.box(knob);
      dl.text(f, size * 0.85f, tx - st.pad * s * 0.6f, base, item_value(it, st.on, st.off), c,
              Align::right);
    } else if (it.kind == ItemKind::toggle || it.kind == ItemKind::choice) {
      const std::string v = item_value(it, st.on, st.off);
      const std::string shown = is_focus ? "< " + v + " >" : v;
      dl.text(f, size, right, base, shown, is_focus ? c : fade(st.text_dim), Align::right);
    } else if (it.kind == ItemKind::text) {  // the words typed, a caret after them while focused
      const std::string shown = it.entry + (is_focus ? "_" : "");
      dl.text(f, size, right, base, shown, is_focus ? c : fade(st.text_dim), Align::right);
    }
  }

  if (shown(L.more_above)) more_mark(dl, moved(L.more_above), true, fade(st.text), fade(st.shadow));
  if (shown(L.more_below))
    more_mark(dl, moved(L.more_below), false, fade(st.text), fade(st.shadow));

  // The focused item's picture, framed, in its place.
  const bool kept = focused != nullptr && focused->picture != nullptr && !focused->picture->empty();
  const bool live = focused != nullptr && !kept && focused->paints && focused->paints_aspect > 0;
  if ((kept || live) && L.preview.w > 8 && L.preview.h > 8) {
    const Rect r = kept ? contain_rect(*focused->picture, L.preview)
                        : contain_rect(focused->paints_aspect, L.preview);
    Box shadow;
    shadow.rect = {r.x, r.y + 6 * s, r.w, r.h};
    shadow.radius = st.radius * s;
    shadow.fill = solid(fade(st.shadow));
    shadow.feather = 18 * s;
    dl.box(shadow);
    Box pic;
    pic.rect = r;
    pic.radius = st.radius * s;
    if (kept) {
      pic.fill = solid(fade(Color{1, 1, 1, 1}));
      pic.image = focused->picture;
      pic.uv = {0, 0, float(pic.image->width), float(pic.image->height)};
    } else {  // drawn by the item, then framed
      focused->paints(dl, r, fade(Color{1, 1, 1, 1}).a);
      pic.fill = solid({0, 0, 0, 0});
    }
    pic.border = std::max(1.0f, 2 * s);
    pic.border_color = fade(st.slab_border);
    dl.box(pic);
  }

  // The focused item's hint under the column, and the small print in the corners, at the
  // screen's scale however far the column shrank.
  const Font& sf = small_font(st);
  const float small = st.small_size * L.print_scale;
  if (focused != nullptr && !focused->hint.empty()) {
    const Rect h = moved(L.hint);
    dl.text(sf, small, h.x, h.y + small, focused->hint, fade(st.text_dim));
  }
  if (!st.help.empty())
    dl.text(sf, small, L.help.x, L.help.bottom() - small * 0.45f, st.help, st.text_dim, Align::left,
            st.tracking * L.print_scale * 0.5f);
  if (!st.footer.empty())
    dl.text(sf, small, L.footer.right(), L.footer.bottom() - small * 0.45f, st.footer, st.text_dim,
            Align::right);
}

}  // namespace ge::ui
