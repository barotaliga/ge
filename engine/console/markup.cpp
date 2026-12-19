// Text markup: the glyph escapes and the colour codes (markup.hpp states them).
//
// ge:summary Reads glyph escapes into cells and colour codes into runs of shown text
// ge:keywords markup glyph-escapes second-set gold-digits colour-codes tint runs
// ge:skill console
// ge:test tests/console_markup_test.cpp
#include "console/markup.hpp"

#include <array>

#include "console/cvar.hpp"

namespace ge::console {

namespace {

constexpr uint8_t kSecondSet = 0x80;

// The cell a one-character dollar escape gives, by the character typed after the dollar sign;
// 0 for a character that is no escape. Grouped by what the cells are.
constexpr std::array<uint8_t, 128> kDollarCells = [] {
  std::array<uint8_t, 128> t{};
  for (int d = 0; d <= 9; ++d) t[static_cast<size_t>('0' + d)] = static_cast<uint8_t>(18 + d);
  t['['] = 16, t[']'] = 17;                                // gold brackets
  t['G'] = 134, t['R'] = 135, t['Y'] = 136, t['B'] = 137;  // lamps
  t['W'] = 132;                                            // the white lamp
  t['('] = 128, t['='] = 129, t[')'] = 130, t['a'] = 131;  // the second set's bar, its knob
  t['<'] = 29, t['-'] = 30, t['>'] = 31, t[','] = 28;      // the first set's bar, its dot
  t['.'] = 156, t['b'] = 139, t['c'] = 141, t['d'] = 141;  // dot, block, arrow
  t['\\'] = 13, t[':'] = 10;                               // arrow mark, line break
  t['$'] = '$', t['^'] = '^';                              // as typed
  return t;
}();

int hex_digit(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
  return -1;
}

// The code point at `s[i]` and its length in bytes; a byte that starts no well-formed sequence is
// its own code point, one byte long (so raw bytes pass through as they came).
uint32_t code_point(std::string_view s, size_t i, size_t& len) {
  const auto at = [&](size_t k) { return static_cast<uint8_t>(s[k]); };
  const uint8_t lead = at(i);
  len = 1;
  if (lead < 0x80) return lead;
  const size_t extra = (lead & 0xe0) == 0xc0   ? 1
                       : (lead & 0xf0) == 0xe0 ? 2
                       : (lead & 0xf8) == 0xf0 ? 3
                                               : 0;
  if (extra == 0 || i + extra >= s.size()) return lead;
  uint32_t cp = lead & (0x3fu >> extra);
  for (size_t k = 1; k <= extra; ++k) {
    if ((at(i + k) & 0xc0) != 0x80) return lead;
    cp = (cp << 6) | (at(i + k) & 0x3fu);
  }
  len = extra + 1;
  return cp;
}

void append_code_point(std::string& out, uint32_t cp) {
  if (cp < 0x80) {
    out += static_cast<char>(cp);
  } else if (cp < 0x800) {
    out += static_cast<char>(0xc0 | (cp >> 6));
    out += static_cast<char>(0x80 | (cp & 0x3f));
  } else if (cp < 0x10000) {
    out += static_cast<char>(0xe0 | (cp >> 12));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
    out += static_cast<char>(0x80 | (cp & 0x3f));
  } else {
    out += static_cast<char>(0xf0 | (cp >> 18));
    out += static_cast<char>(0x80 | ((cp >> 12) & 0x3f));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
    out += static_cast<char>(0x80 | (cp & 0x3f));
  }
}

// A dollar escape at `text[i]` (which is '$'): its length, and the cell in `cell`; 0 for none.
size_t dollar_escape(std::string_view text, size_t i, uint8_t& cell) {
  if (i + 1 >= text.size()) return 0;
  const char what = text[i + 1];
  if (what == 'x' && i + 3 < text.size()) {
    const int hi = hex_digit(text[i + 2]), lo = hex_digit(text[i + 3]);
    if (hi >= 0 && lo >= 0) {
      const int v = hi * 16 + lo;
      cell = v == 0 ? static_cast<uint8_t>(' ') : static_cast<uint8_t>(v);
      return 4;
    }
  }
  const auto u = static_cast<unsigned char>(what);
  if (u >= kDollarCells.size() || kDollarCells[u] == 0) return 0;
  cell = kDollarCells[u];
  return 2;
}

}  // namespace

void append_cell(std::string& out, uint8_t cell) { append_code_point(out, cell); }

std::string glyph_escapes(std::string_view text, Escapes mode) {
  std::string out;
  out.reserve(text.size());
  size_t i = 0;
  while (i < text.size()) {
    const char ch = text[i];
    uint8_t cell = 0;
    if (ch == '$') {
      if (const size_t n = dollar_escape(text, i, cell); n > 0) {
        append_cell(out, cell);
        i += n;
        continue;
      }
    } else if (ch == '^' && mode == Escapes::all && i + 1 < text.size() && text[i + 1] != ' ') {
      size_t len = 0;
      const uint32_t cp = code_point(text, i + 1, len);
      append_code_point(out, cp < kSecondSet ? (cp | kSecondSet) : cp);
      i += 1 + len;
      continue;
    }
    out += ch;
    ++i;
  }
  return out;
}

std::string cells_text(std::string_view bytes) {
  std::string out;
  out.reserve(bytes.size());
  for (const char b : bytes) append_cell(out, static_cast<uint8_t>(b));
  return out;
}

std::string text_cells(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (size_t i = 0; i < text.size();) {
    size_t len = 0;
    const uint32_t cp = code_point(text, i, len);
    out += cp < 256 ? static_cast<char>(cp) : '?';
    i += len;
  }
  return out;
}

CodeRules code_rules(int color_codes) {
  return {.digits = true, .rgb = color_codes != 0, .tint = color_codes != 2};
}

size_t code_at(std::string_view text, size_t i, const CodeRules& rules, Tint& tint) {
  if (i + 1 >= text.size()) return 0;
  const char lead = text[i], what = text[i + 1];
  if (rules.digits && lead == '^' && what >= '0' && what <= '9') {
    // Black, red, green, yellow, blue, cyan, magenta, white, orange, grey.
    static constexpr std::array<uint32_t, 10> kTen{0x000000, 0xff0000, 0x00ff00, 0xffff00,
                                                   0x0000ff, 0x00ffff, 0xff00ff, 0xffffff,
                                                   0xff8000, 0x808080};
    const uint32_t rgb = kTen[static_cast<size_t>(what - '0')];
    tint = {false, static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8),
            static_cast<uint8_t>(rgb)};
    return 2;
  }
  if (!rules.rgb || lead != '&') return 0;
  if (what == 'r') {
    tint = {};
    return 2;
  }
  if (what != 'c' || i + 4 >= text.size()) return 0;
  const int r = hex_digit(text[i + 2]), g = hex_digit(text[i + 3]), b = hex_digit(text[i + 4]);
  if (r < 0 || g < 0 || b < 0) return 0;
  tint = {false, static_cast<uint8_t>(r * 17), static_cast<uint8_t>(g * 17),
          static_cast<uint8_t>(b * 17)};
  return 5;
}

MarkupScan::MarkupScan(std::string_view text, const CodeRules& rules, Tint start)
    : text_(text), rules_(rules), tint_(start) {}

bool MarkupScan::next(MarkedRun& out) {
  while (at_ < text_.size()) {
    // Codes first: each sets the colour of the run that follows it.
    Tint t;
    if (const size_t n = code_at(text_, at_, rules_, t); n > 0) {
      tint_ = rules_.tint ? t : Tint{};
      at_ += n;
      continue;
    }
    const size_t from = at_;
    while (at_ < text_.size() && code_at(text_, at_, rules_, t) == 0) ++at_;
    out = {text_.substr(from, at_ - from), tint_};
    return true;
  }
  return false;
}

std::string shown_text(std::string_view text, const CodeRules& rules) {
  std::string out;
  out.reserve(text.size());
  MarkupScan scan(text, rules);
  for (MarkedRun run; scan.next(run);) out += run.text;
  return out;
}

Tint tint_after(std::string_view text, const CodeRules& rules, Tint start) {
  MarkupScan scan(text, rules, start);
  for (MarkedRun run; scan.next(run);) {
  }
  return scan.tint();
}

std::string carry_code(const Tint& tint) {
  if (tint.own) return {};
  static constexpr std::string_view kHex = "0123456789abcdef";
  // 17 times a digit is how a level was made; a level from the ten fixed colours rounds to the
  // nearest digit (none of theirs falls between two).
  const auto digit = [&](uint8_t level) { return kHex[static_cast<size_t>((level + 8) / 17)]; };
  return std::string("&c") + digit(tint.r) + digit(tint.g) + digit(tint.b);
}

void add_markup_cvars(Cvars& cvars, MarkupSettings& s) {
  cvars.bind({.name = "con_escapes",
              .fallback = "0",
              .flags = kArchive,
              .help = "Whether echo and chat read the glyph escapes: ^ before a letter for the "
                      "glyph sheet's second set, $0 to $9 for the gold digits, $xHH for any cell.",
              .kind = CvarKind::boolean,
              .values = "0: text is kept as typed (the default); 1: the escapes are read",
              .related = "con_colorcodes echo say"},
             &s.escapes);
  cvars.bind(
      {.name = "con_colorcodes",
       .fallback = "1",
       .flags = kArchive,
       .help = "Whether &cRGB (a colour, one hex digit a channel) and &r (back to the text's "
               "own colour) colour the console's lines and the text on screen.",
       .kind = CvarKind::integer,
       .min = 0,
       .max = 2,
       .values = "0: shown as typed; 1: coloured (the default); 2: removed, the text "
                 "drawn in its own colour",
       .related = "con_escapes"},
      &s.color_codes);
}

}  // namespace ge::console
