// The menu's carved letters cut one by one from the pack's strips (q1_carved_letters.hpp). All of
// it is done on the pack's own pixels; a letter for an enhanced set is then drawn large by its
// outline (classic/letters_relief.hpp), and set in its other size from that large drawing.
//
// ge:summary Cuts the carved letters out of the strips, draws the missing ones, traces them large
// ge:keywords menu classic carved-letters letter-pictures strips speck connected-parts rim traced
// ge:keywords drawn-letters patina copper relief
// ge:skill ui
// ge:test tests/shooters_edge_menu_pages_test.cpp
#include "shooters_edge/games/q1/menu/q1_carved_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/classic/letters_relief.hpp"
#include "shooters_edge/games/q1/menu/q1_copper_letters.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;

// The strips the table was measured on (`ClassicArt::strip_print`).
constexpr uint64_t kStripPrint = 0xb378b8eec94a7f36ULL;
// A part of a piece smaller than this (pixels at the pack's own size) is a speck of a neighbour.
constexpr int kSpeck = 6;
constexpr int kLine = static_cast<int>(kCarvedLine);

// The spacing, measured between the inks of the strips' own words: 1 px between letters (39 of
// the strips' 46 gaps; the rest 2), and a word's space 5 px before a round capital ("New Game":
// the w to the G) and 10 px before a stem ("Single Player": the e to the P).
constexpr float kLetterGap = 1, kSpaceRound = 5, kSpaceStem = 10;
bool round_left(char c) {
  return c == 'G' || c == 'O' || c == 'Q' || c == 'C' || c == 'o' || c == 'c';
}

// A piece of a letter: the box x0..x1, y0..y1 (classic px, inclusive) of `picture`, set at `dx`
// from the letter's left and with the box's top on row `top` of the line. The strips' first band
// (`mainmenu`'s and `sp_menu`'s top row of words) sits a pixel higher than the others, so a piece
// from it is set a row lower than its place in the band. A piece that is `alone` keeps only the
// largest part of the box that no rim parts, with its rim: a letter whose diagonal lies along its
// neighbour's (the v of Save).
struct Piece {
  std::string_view picture;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  int dx = 0, top = 0;
  bool alone = false;
};
struct Letter {
  char c;
  std::span<const Piece> pieces;
};

constexpr Piece kQ[] = {{"mainmenu", 0, 80, 22, 103, 0, 0}};    // Quit's Q, its tail to row 23
constexpr Piece kU[] = {{"mainmenu", 23, 83, 41, 95, 0, 3}};    // Quit's u
constexpr Piece kI[] = {{"mainmenu", 43, 83, 50, 95, 0, 3}};    // Quit's i
constexpr Piece kA[] = {{"mp_menu", 70, 1, 90, 14, 0, 2}};      // the a of "Join a Game", by itself
constexpr Piece kE[] = {{"mainmenu", 153, 63, 169, 75, 0, 3}};  // Ordering's e
constexpr Piece kS[] = {{"mainmenu", 1, 0, 20, 19, 0, 1}};      // Single's S
constexpr Piece kL[] = {{"mainmenu", 40, 60, 56, 79, 0, 0}};    // Help's l
// The c: the left half of Options' o and the ends of its right half's top and foot, open between.
constexpr Piece kC[] = {{"mainmenu", 67, 40, 77, 59, 0, 0},
                        {"mainmenu", 78, 43, 83, 45, 11, 3},
                        {"mainmenu", 78, 53, 83, 55, 11, 13}};
constexpr Piece kT[] = {{"mainmenu", 40, 40, 58, 59, 0, 0}};     // Options' t
constexpr Piece kO[] = {{"mainmenu", 67, 40, 87, 59, 0, 0}};     // Options' o
constexpr Piece kSs[] = {{"mainmenu", 106, 40, 122, 59, 0, 0}};  // Options' s
// Game's G, its tail to row 22; its last two columns only down to the jaw, where the a begins.
constexpr Piece kG[] = {{"sp_menu", 70, 0, 88, 21, 0, 1}, {"sp_menu", 89, 0, 90, 10, 19, 1}};
constexpr Piece kM[] = {{"sp_menu", 107, 0, 127, 19, 0, 1}};  // Game's m
// The capital D: Load's L stem and the right half of Options' O.
constexpr Piece kD[] = {{"sp_menu", 2, 20, 9, 39, 0, 0}, {"mainmenu", 11, 40, 21, 59, 8, 0}};

// The other capitals the strips hold.
constexpr Piece kCapM[] = {{"mainmenu", 1, 20, 22, 39, 0, 0}};    // Multiplayer's M
constexpr Piece kCapH[] = {{"mainmenu", 1, 60, 21, 79, 0, 0}};    // Help's H
constexpr Piece kCapO[] = {{"mainmenu", 91, 60, 113, 79, 0, 0}};  // Ordering's O
constexpr Piece kCapP[] = {{"mainmenu", 114, 0, 133, 19, 0, 1}};  // Player's P
constexpr Piece kCapN[] = {{"sp_menu", 1, 0, 21, 19, 0, 1}};      // New's N
constexpr Piece kCapL[] = {{"sp_menu", 2, 20, 20, 39, 0, 0}};     // Load's L
constexpr Piece kCapJ[] = {{"mp_menu", 3, 0, 12, 19, 0, 1}};      // Join's J, its foot to row 19
// And the other small capitals.
constexpr Piece kN[] = {{"mainmenu", 88, 40, 105, 59, 0, 0}};      // Options' n
constexpr Piece kGs[] = {{"mainmenu", 219, 60, 237, 79, 0, 0}};    // Ordering's g, its tail to 19
constexpr Piece kR[] = {{"mainmenu", 114, 60, 133, 79, 0, 0}};     // Ordering's r
constexpr Piece kP[] = {{"mainmenu", 86, 20, 104, 39, 0, 0}};      // Multiplayer's p
constexpr Piece kDs[] = {{"mainmenu", 134, 60, 152, 79, 0, 0}};    // Ordering's d
constexpr Piece kW[] = {{"sp_menu", 38, 0, 65, 19, 0, 1}};         // New's w
constexpr Piece kV[] = {{"sp_menu", 30, 40, 50, 59, 0, 0, true}};  // Save's v
// Player's y, from the column its foot shares with the a's.
constexpr Piece kY[] = {{"mainmenu", 168, 0, 181, 19, 0, 1}};

constexpr Letter kLetters[] = {{'Q', kQ},    {'u', kU},    {'i', kI},    {'a', kA},    {'e', kE},
                               {'S', kS},    {'l', kL},    {'c', kC},    {'t', kT},    {'o', kO},
                               {'s', kSs},   {'G', kG},    {'m', kM},    {'D', kD},    {'M', kCapM},
                               {'H', kCapH}, {'O', kCapO}, {'P', kCapP}, {'N', kCapN}, {'L', kCapL},
                               {'J', kCapJ}, {'n', kN},    {'g', kGs},   {'r', kR},    {'p', kP},
                               {'d', kDs},   {'w', kW},    {'v', kV},    {'y', kY}};

// The letters the strips hold in one size only, made from the other size: a small capital grown
// into its capital (three rows and 15 % of its columns more), a capital shrunk into its small
// capital (three rows and 13 % of its columns fewer). The rows and columns doubled or dropped are
// the ones most like their neighbour (inside a straight stem or bar), never two side by side and
// never in the three at either edge, so the rim, the bevel and every curve stay the letter's own.
struct Sized {
  char c, from;
  bool grow;
};
constexpr Sized kSized[] = {
    {'A', 'a', true},  {'B', 'b', true},  {'C', 'c', true}, {'E', 'e', true}, {'F', 'f', true},
    {'I', 'i', true},  {'K', 'k', true},  {'R', 'r', true}, {'T', 't', true}, {'U', 'u', true},
    {'V', 'v', true},  {'W', 'w', true},  {'X', 'x', true}, {'Y', 'y', true}, {'Z', 'z', true},
    {'h', 'H', false}, {'j', 'J', false}, {'q', 'Q', false}};

// THE LETTERS THE STRIPS LACK IN BOTH SIZES, our own drawings in the strips' manner: broad stems
// and falling strokes, thin rising ones, serifs a row thick, a stem parted from its bowl. Eleven
// rows, the small capitals' faces (rows 4 to 14 of the line); their colours come from the strips.
struct Drawn {
  char c;
  std::array<std::string_view, 11> rows;
};
constexpr Drawn kDrawn[] = {
    {'b',
     {"###########....", ".#####...####..", ".#####....####.", ".#####...####..", ".#####.####....",
      ".#####...####..", ".#####....####.", ".#####.....####", ".#####....####.", ".#####...####..",
      "###########...."}},
    {'k',
     {"#######...#####", ".#####.....##..", ".#####....##...", ".#####...##....", ".#####..##.....",
      ".#####.####....", ".#####.#####...", ".#####...####..", ".#####....####.", ".#####.....####",
      "#######.....####"}},
    {'x',
     {"#######..#####", ".#####....##..", "..####...##...", "...####.##....", "....#####.....",
      ".....####.....", "....#.####....", "...##..####...", "..##...#####..", ".###....#####.",
      "#####..#######"}},
    {'z',
     {".############", ".###....####.", ".#.....####..", "......####...", ".....####....",
      "....####.....", "...####......", "..####.....#.", ".####.....##.", "####.....###.",
      "############."}},
};

// --- A letter at the pack's own pixels ---

size_t offset(const ui::Image& img, int x, int y) {
  return (static_cast<size_t>(y) * static_cast<size_t>(img.width) + static_cast<size_t>(x)) * 4;
}
uint8_t* px(ui::Image& img, int x, int y) { return &img.rgba[offset(img, x, y)]; }
const uint8_t* px(const ui::Image& img, int x, int y) { return &img.rgba[offset(img, x, y)]; }
bool seen(const ui::Image& img, int x, int y) {
  return x >= 0 && y >= 0 && x < img.width && y < img.height && px(img, x, y)[3] != 0;
}
float light(const uint8_t* c) {
  return 0.3f * static_cast<float>(c[0]) + 0.6f * static_cast<float>(c[1]) +
         0.1f * static_cast<float>(c[2]);
}

// The rim round every letter is one colour, darker than any of the metal.
constexpr std::array<uint8_t, 4> kRim = {35, 19, 7, 255};
constexpr float kRimLight = 24;
bool metal(const ui::Image& img, int x, int y) {
  return seen(img, x, y) && light(px(img, x, y)) >= kRimLight;
}
// A face or a highlight, never the shade a letter's side runs out in.
constexpr float kFaceLight = 60;
// That shade's own lightness ends here.
constexpr float kShade = 26;

// A clear letter `w` px wide on the carved line.
ui::Image blank(int w) {
  ui::Image out;
  out.width = w;
  out.height = kLine;
  out.rgba.assign(static_cast<size_t>(w) * static_cast<size_t>(kLine) * 4, 0);
  return out;
}

void copy_px(const ui::Image& from, int x, int y, ui::Image& to, int tx, int ty) {
  if (tx >= 0 && ty >= 0 && tx < to.width && ty < to.height)
    std::copy_n(px(from, x, y), 4, px(to, tx, ty));
}

// The 4-connected parts of what `in` holds of `img`: each pixel's part (0 none), and their sizes.
template <typename In>
std::vector<int> parts(const ui::Image& img, In in, std::vector<int>* sizes) {
  std::vector<int> label(static_cast<size_t>(img.width) * static_cast<size_t>(img.height), 0);
  const auto at = [&](int x, int y) -> int& { return label[offset(img, x, y) / 4]; };
  sizes->assign(1, 0);
  std::vector<std::pair<int, int>> stack;
  for (int y = 0; y < img.height; y++)
    for (int x = 0; x < img.width; x++) {
      if (!in(x, y) || at(x, y) != 0) continue;
      const int n = static_cast<int>(sizes->size());
      sizes->push_back(0);
      stack.assign(1, {x, y});
      at(x, y) = n;
      while (!stack.empty()) {
        const auto [a, b] = stack.back();
        stack.pop_back();
        (*sizes)[static_cast<size_t>(n)]++;
        for (const auto& [e, f] :
             {std::pair{a + 1, b}, std::pair{a - 1, b}, std::pair{a, b + 1}, std::pair{a, b - 1}}) {
          if (e < 0 || f < 0 || e >= img.width || f >= img.height || !in(e, f) || at(e, f) != 0)
            continue;
          at(e, f) = n;
          stack.push_back({e, f});
        }
      }
    }
  return label;
}

// The piece cut out of its picture as a picture of its box; empty when the picture is too small.
ui::Image piece_of(const ClassicArt& pack, const Piece& p) {
  const ui::Image* src = pack.find(p.picture);
  if (src == nullptr || p.x1 >= src->width || p.y1 >= src->height) return {};
  ui::Image box;
  box.width = p.x1 - p.x0 + 1;
  box.height = p.y1 - p.y0 + 1;
  box.rgba.resize(static_cast<size_t>(box.width) * static_cast<size_t>(box.height) * 4);
  for (int y = 0; y < box.height; y++)
    for (int x = 0; x < box.width; x++) copy_px(*src, p.x0 + x, p.y0 + y, box, x, y);
  const auto drop = [&](const std::vector<int>& label, auto gone) {
    for (size_t i = 0; i < label.size(); i++)
      if (label[i] != 0 && gone(label[i])) box.rgba[i * 4 + 3] = 0;
  };
  std::vector<int> sizes;
  if (p.alone) {
    const auto label = parts(box, [&](int x, int y) { return metal(box, x, y); }, &sizes);
    const auto most = std::max_element(sizes.begin(), sizes.end()) - sizes.begin();
    drop(label, [&](int n) { return n != static_cast<int>(most); });
  }
  const auto label = parts(box, [&](int x, int y) { return seen(box, x, y); }, &sizes);
  drop(label, [&](int n) { return sizes[static_cast<size_t>(n)] < kSpeck; });
  return box;
}

// The rim made whole: what a cut left of a neighbour's (a rim with none of the letter's metal
// beside it) goes, and a face that a cut left open to what is behind gets its own.
void close_rim(ui::Image& img) {
  const ui::Image was = img;
  for (int y = 0; y < img.height; y++)
    for (int x = 0; x < img.width; x++) {
      if (metal(was, x, y)) continue;
      bool beside = false, open = false;
      for (int b = -1; b <= 1; b++)
        for (int a = -1; a <= 1; a++) {
          if (!metal(was, x + a, y + b)) continue;
          beside = true;
          open = open || ((a == 0 || b == 0) && light(px(was, x + a, y + b)) >= kFaceLight);
        }
      if (seen(was, x, y) && !beside) px(img, x, y)[3] = 0;
      if (!seen(was, x, y) && open) std::copy_n(kRim.begin(), 4, px(img, x, y));
    }
}

// The letter trimmed to the columns it fills; empty when it fills none.
ui::Image trim(const ui::Image& img) {
  int left = img.width, right = -1;
  for (int y = 0; y < img.height; y++)
    for (int x = 0; x < img.width; x++)
      if (seen(img, x, y)) {
        left = std::min(left, x);
        right = std::max(right, x);
      }
  if (right < 0) return {};
  ui::Image out = blank(right - left + 1);
  for (int y = 0; y < img.height; y++)
    for (int x = left; x <= right; x++) copy_px(img, x, y, out, x - left, y);
  return out;
}

// The letter cut from the pack's strips; empty when a piece's picture is missing or too small.
ui::Image cut(const ClassicArt& pack, const Letter& letter) {
  int wide = 0;
  for (const Piece& p : letter.pieces) wide = std::max(wide, p.dx + p.x1 - p.x0 + 1);
  ui::Image canvas = blank(wide + 2);  // a column each side for a rim the cut lost
  for (const Piece& p : letter.pieces) {
    const ui::Image box = piece_of(pack, p);
    if (box.empty()) return {};
    for (int y = 0; y < box.height; y++)
      for (int x = 0; x < box.width; x++)
        if (seen(box, x, y)) copy_px(box, x, y, canvas, 1 + p.dx + x, p.top + y);
  }
  close_rim(canvas);
  return trim(canvas);
}

// The f: the e down to its middle bar (row 10), the i's stem and foot under it.
ui::Image make_f(const ui::Image& e, const ui::Image& i) {
  ui::Image out = e;
  for (int y = 11; y < out.height; y++)
    for (int x = 0; x < out.width; x++) {
      px(out, x, y)[3] = 0;
      if (x < i.width) copy_px(i, x, y, out, x, y);
    }
  close_rim(out);
  return trim(out);
}

// --- The metal's colours ---

// Copper is half again as red as it is green; the rest of a letter is the patina on it.
bool patina(const uint8_t* c) { return 2 * c[0] < 3 * c[1]; }

// A drawn letter in the copper, lit as the strips' letters are: from above, a little from the
// left; its top and its foot catch the light, the underside of a stroke is dark.
ui::Image draw_letter(const Drawn& d, const ge::classic::MetalRamp& copper) {
  constexpr int kTop = 4, kRows = 11;
  size_t wide = 0;
  for (const std::string_view row : d.rows) wide = std::max(wide, row.size());
  const auto in = [&](int x, int y) {
    return y >= 0 && y < kRows && x >= 0 && x < static_cast<int>(d.rows[size_t(y)].size()) &&
           d.rows[size_t(y)][size_t(x)] == '#';
  };
  ui::Image out = blank(static_cast<int>(wide) + 2);
  for (int y = 0; y < kRows; y++)
    for (int x = 0; x < static_cast<int>(wide); x++) {
      if (!in(x, y)) continue;
      float up = 0, side = 0;  // which way what is open lies
      for (int b = -1; b <= 1; b++)
        for (int a = -1; a <= 1; a++)
          if (!in(x + a, y + b)) up -= static_cast<float>(b), side += static_cast<float>(a);
      const float far = std::sqrt(up * up + side * side);
      float step = 6.5f;
      if (far > 0) step += (4.5f * up - 1.5f * side) / far;
      if (y == 0) step = 13;
      if (y == kRows - 1) step = 11;
      const std::array<float, 3> c = copper.at(8 * step + 4);
      uint8_t* to = px(out, x + 1, y + kTop);
      for (size_t k = 0; k < 3; k++) to[k] = static_cast<uint8_t>(std::lround(c[k]));
      to[3] = 255;
    }
  close_rim(out);
  return trim(out);
}

// The letter with its patina rubbed off: each stained pixel the mean of the copper round it. Large,
// the stains of a pixel each would be blots.
ui::Image polished(const ui::Image& img) {
  ui::Image out = img;
  for (int y = 0; y < img.height; y++)
    for (int x = 0; x < img.width; x++) {
      if (!metal(img, x, y) || !patina(px(img, x, y))) continue;
      std::array<float, 4> sum{};
      for (int r = 1; r <= 3 && sum[3] <= 0; r++)
        for (int b = -r; b <= r; b++)
          for (int a = -r; a <= r; a++) {
            if (!metal(img, x + a, y + b) || patina(px(img, x + a, y + b))) continue;
            for (size_t k = 0; k < 3; k++) sum[k] += static_cast<float>(px(img, x + a, y + b)[k]);
            sum[3] += 1;
          }
      if (sum[3] > 0)
        for (size_t k = 0; k < 3; k++) px(out, x, y)[k] = static_cast<uint8_t>(sum[k] / sum[3]);
    }
  return out;
}

// --- The letters made from the other size ---

// The lines (rows, or columns when `cols`) of `img` to double or drop: `k` of the lines lo to
// hi - 1, each the one most like the line after it, then the nearest the middle, never two side by
// side.
std::vector<int> alike_lines(const ui::Image& img, bool cols, int lo, int hi, int k) {
  struct Line {
    int cost;
    float off;
    int at;
  };
  const auto ink = [&](int line, int t) { return cols ? seen(img, line, t) : seen(img, t, line); };
  std::vector<Line> lines;
  for (int i = lo; i < hi; i++) {
    int cost = 0;
    for (int t = 0; t < (cols ? img.height : img.width); t++) cost += ink(i, t) != ink(i + 1, t);
    lines.push_back({cost, std::abs(static_cast<float>(i) - static_cast<float>(lo + hi) / 2), i});
  }
  std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) {
    if (a.cost != b.cost) return a.cost < b.cost;
    if (a.off != b.off) return a.off < b.off;
    return a.at < b.at;
  });
  std::vector<int> out;
  for (const Line& l : lines) {
    if (static_cast<int>(out.size()) == k) break;
    if (std::none_of(out.begin(), out.end(), [&](int o) { return std::abs(o - l.at) <= 1; }))
      out.push_back(l.at);
  }
  return out;
}

// The rows 0 .. n - 1 (or columns) with the lines of `lines` doubled, or dropped.
std::vector<int> relined(int from, int to, const std::vector<int>& lines, bool grow) {
  std::vector<int> out;
  for (int i = from; i <= to; i++) {
    const bool has = std::find(lines.begin(), lines.end(), i) != lines.end();
    if (grow || !has) out.push_back(i);
    if (grow && has) out.push_back(i);
  }
  return out;
}

// The rows a letter fills, first and last; {0, -1} when none.
std::pair<int, int> rows_of(const ui::Image& img) {
  int first = img.height, last = -1;
  for (int y = 0; y < img.height; y++)
    for (int x = 0; x < img.width; x++)
      if (seen(img, x, y)) {
        first = std::min(first, y);
        last = std::max(last, y);
      }
  return last < 0 ? std::pair{0, -1} : std::pair{first, last};
}

// `img` grown into a capital or shrunk into a small capital (`kSized`): its body's rows from its
// first, set so that its foot lands on the other size's foot line (15 to 16, or 16 to 15).
ui::Image resize_letter(const ui::Image& img, bool grow) {
  const auto [first, last] = rows_of(img);
  if (last < 0) return {};
  const int w = img.width, foot = grow ? 15 : 16;
  const int k = grow ? (w * 15 + 50) / 100 : (w * 13 + 50) / 100;
  const std::vector<int> ys =
      relined(first, last, alike_lines(img, false, first + 3, foot - 3, 3), grow);
  const std::vector<int> xs = relined(0, w - 1, alike_lines(img, true, 3, w - 4, k), grow);
  const int top = grow ? first - 2 : first + 2;
  ui::Image out = blank(static_cast<int>(xs.size()));
  for (size_t j = 0; j < ys.size(); j++)
    for (size_t i = 0; i < xs.size(); i++)
      copy_px(img, xs[i], ys[j], out, static_cast<int>(i), top + static_cast<int>(j));
  return out;
}

// --- Drawn large ---

// How light the copper is: its face at the middle, how much lighter at a letter's top than at its
// foot, its grain (strokes of a brush, longer than wide, and blots), and an edge's light and dark.
constexpr float kFace = 66, kFall = 22, kGrain = 13, kBlot = 13, kGold = 78, kShaded = 26;

// Even noise in -1 .. 1 off a lattice `w` x `h` texels a cell.
float grain(int x, int y, float w, float h, uint32_t seed) {
  const auto at = [seed](int a, int b) {
    uint32_t n = static_cast<uint32_t>(a) * 0x9e3779b1u ^ static_cast<uint32_t>(b) * 0x85ebca77u;
    n = (n ^ seed) * 0xc2b2ae3du;
    n = (n ^ (n >> 15)) * 0x27d4eb2fu;
    return static_cast<float>((n >> 13) & 1023u) / 511.5f - 1;
  };
  const float fx = static_cast<float>(x) / w, fy = static_cast<float>(y) / h;
  const int cx = static_cast<int>(fx), cy = static_cast<int>(fy);
  const float u = fx - static_cast<float>(cx), v = fy - static_cast<float>(cy);
  const float s = u * u * (3 - 2 * u), t = v * v * (3 - 2 * v);
  return (at(cx, cy) * (1 - s) + at(cx + 1, cy) * s) * (1 - t) +
         (at(cx, cy + 1) * (1 - s) + at(cx + 1, cy + 1) * s) * t;
}

// The copper's own light over a letter: lighter toward the top, with a worn metal's grain.
void paint(ge::classic::ReliefLetter* letter, uint32_t seed) {
  letter->light.reserve(letter->in.size());
  for (int y = 0; y < letter->h; y++)
    for (int x = 0; x < letter->w; x++) {
      const float down = static_cast<float>(y) / static_cast<float>(letter->h) - 0.5f;
      letter->light.push_back(kFace - kFall * down + kGrain * grain(x, y, 5, 18, seed) +
                              kBlot * grain(x, y, 22, 26, seed + 1));
    }
}
// The letter `c` drawn `d` times larger in relief, its outline our own (q1_copper_letters.hpp) and
// its room that of `made`, the same letter at the pack's pixels.
ui::Image large(char c, const ui::Image& made, const ge::classic::ReliefLook& look, int d) {
  const ui::Image clean = polished(made);
  int left = made.width, right = -1, top = made.height, bottom = -1;  // where its metal lies
  for (int y = 0; y < clean.height; y++)
    for (int x = 0; x < clean.width; x++)
      // The shade a side runs out in is the rim's here: the slope is lit anew.
      if (metal(clean, x, y) && light(px(clean, x, y)) >= kShade) {
        left = std::min(left, x), right = std::max(right, x);
        top = std::min(top, y), bottom = std::max(bottom, y);
      }
  const char capital = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
  ge::classic::ReliefLetter letter = copper_letter(capital);
  if (right < 0 || letter.in.empty()) return {};
  paint(&letter, static_cast<uint32_t>(c));
  // Room for the rim where a cut left the metal at the picture's side.
  const float from = std::max(static_cast<float>(left), 0.7f);
  const float to = std::min(static_cast<float>(right + 1), static_cast<float>(made.width) - 0.7f);
  const float unit = static_cast<float>(d);
  ge::assets::Image big =
      ge::classic::draw_relief(letter, look, made.width * d, kLine * d,
                               {from * unit, static_cast<float>(top) * unit, (to - from) * unit,
                                static_cast<float>(bottom - top + 1) * unit},
                               d);
  ui::Image out;
  out.width = big.width;
  out.height = big.height;
  out.rgba = std::move(big.rgba);
  return out;
}

}  // namespace

void cut_letters(ClassicArt* art, const ClassicArt& pack) {
  art->letters.clear();
  if (art->strip_print != kStripPrint || pack.density > 1) return;
  std::map<char, ui::Image> own;  // at the pack's pixels
  for (const Letter& l : kLetters)
    if (ui::Image img = cut(pack, l); !img.empty()) own.emplace(l.c, std::move(img));
  if (own.empty()) return;
  ge::classic::ReliefLook look;
  for (const auto& [c, img] : own)
    for (int y = 0; y < img.height; y++)
      for (int x = 0; x < img.width; x++)
        if (metal(img, x, y) && !patina(px(img, x, y))) look.metal.take(px(img, x, y));
  look.rim = {kRim[0], kRim[1], kRim[2]};
  look.painted = 1;
  look.lit = kGold;
  look.dark = kShaded;
  for (const Drawn& d : kDrawn) own.emplace(d.c, draw_letter(d, look.metal));
  if (own.contains('e') && own.contains('i')) own.emplace('f', make_f(own.at('e'), own.at('i')));
  const int d = std::max(1, static_cast<int>(art->letter_density()));
  if (d > 1)
    for (const auto& [c, img] : own) art->letters.emplace(c, large(c, img, look, d));
  for (const Sized& s : kSized)
    if (const auto it = own.find(s.from); it != own.end() && !own.contains(s.c)) {
      ui::Image made = resize_letter(it->second, s.grow);
      if (made.empty()) continue;
      if (d > 1)
        art->letters.emplace(s.c, large(s.c, made, look, d));
      else
        art->letters.emplace(s.c, std::move(made));
    }
  if (d == 1) art->letters.merge(own);
}

float carved_layout(const ClassicArt& art, std::string_view text, std::vector<float>* xs) {
  if (xs != nullptr) xs->assign(text.size(), 0);
  float x = 0;
  bool space = false, first = true;
  for (size_t i = 0; i < text.size(); i++) {
    if (text[i] == ' ') {
      space = true;
      continue;
    }
    const auto it = art.letters.find(text[i]);
    if (it == art.letters.end()) return 0;
    if (!first) x += space ? (round_left(text[i]) ? kSpaceRound : kSpaceStem) : kLetterGap;
    if (xs != nullptr) (*xs)[i] = x;
    x += art.letter_width(it->second);
    space = false;
    first = false;
  }
  return x;
}

float carved_text_width(const ClassicArt& art, std::string_view text) {
  return carved_layout(art, text, nullptr);
}

}  // namespace shooters_edge::menu
