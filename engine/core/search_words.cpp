// Words split off a search line, and plain letters.
//
// ge:summary A search line's words split, and text folded to small letters with no accents
// ge:keywords search words split quotes colon plain-letters fold utf-8
// ge:skill replay net
// ge:test tests/core_search_words_test.cpp
#include "core/search_words.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

namespace ge::core {

namespace {

// U+00C0 to U+017F without their accents; a dot: no letter of its own there, kept as it is.
constexpr std::string_view kLatin =
    "aaaaaa.ceeeeiiiidnooooo.ouuuuy..aaaaaa.ceeeeiiiidnooooo.ouuuuy.y"
    "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiii..jjkk.lllllll"
    "lllnnnnnnnnnoooooo..rrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
static_assert(kLatin.size() == 0x180 - 0xC0);

// One character read off `s` at `i`, which moves past it; a stray byte is itself.
uint32_t next_char(std::string_view s, size_t& i) {
  const auto at = [&](size_t k) { return static_cast<unsigned char>(s[k]); };
  const uint32_t c = at(i++);
  const int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0;
  if (more == 0 || i + static_cast<size_t>(more) > s.size()) return c;
  uint32_t out = c & (0x3Fu >> more);
  for (int k = 0; k < more; k++) {
    if ((at(i + static_cast<size_t>(k)) & 0xC0) != 0x80) return c;
    out = out << 6 | (at(i + static_cast<size_t>(k)) & 0x3F);
  }
  i += static_cast<size_t>(more);
  return out;
}

void put_char(std::string& out, uint32_t c) {
  if (c < 0x80) {
    out += static_cast<char>(c);
  } else if (c < 0x800) {
    out += static_cast<char>(0xC0 | c >> 6);
    out += static_cast<char>(0x80 | (c & 0x3F));
  } else if (c < 0x10000) {
    out += static_cast<char>(0xE0 | c >> 12);
    out += static_cast<char>(0x80 | (c >> 6 & 0x3F));
    out += static_cast<char>(0x80 | (c & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | c >> 18);
    out += static_cast<char>(0x80 | (c >> 12 & 0x3F));
    out += static_cast<char>(0x80 | (c >> 6 & 0x3F));
    out += static_cast<char>(0x80 | (c & 0x3F));
  }
}

}  // namespace

std::string plain_letters(std::string_view utf8) {
  std::string out;
  out.reserve(utf8.size());
  for (size_t i = 0; i < utf8.size();) {
    uint32_t c = next_char(utf8, i);
    if (c < 0x80) {
      if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
      out += c < 0x20 || c == 0x7F ? ' ' : static_cast<char>(c);
      continue;
    }
    if (c == 0xDF) {
      out += "ss";
      continue;
    }
    if (c == 0xC6 || c == 0xE6) {
      out += "ae";
      continue;
    }
    if (c == 0x152 || c == 0x153) {
      out += "oe";
      continue;
    }
    if (c >= 0x300 && c < 0x370) continue;  // an accent sent after its letter
    if (c >= 0xC0 && c < 0x180 && kLatin[c - 0xC0] != '.') {
      out += kLatin[c - 0xC0];
      continue;
    }
    if ((c >= 0x391 && c <= 0x3A9) || (c >= 0x410 && c <= 0x42F)) c += 0x20;
    if (c >= 0x400 && c <= 0x40F) c += 0x50;
    put_char(out, c);
  }
  return out;
}

std::vector<SearchWord> read_search_words(std::string_view typed) {
  const std::string line = plain_letters(typed);
  std::vector<SearchWord> out;
  for (size_t i = 0; i < line.size();) {
    if (line[i] == ' ') {
      i++;
      continue;
    }
    SearchWord w;
    if (line[i] == '-') {
      w.leave_out = true;
      i++;
    }
    size_t colon = std::string::npos;  // in `whole`
    bool open = false;
    for (; i < line.size() && (open || line[i] != ' '); i++) {
      if (line[i] == '"') {
        open = !open;
        w.quoted = true;
        continue;
      }
      if (line[i] == ':' && !open && colon == std::string::npos) colon = w.whole.size();
      w.whole += line[i];
    }
    if (w.whole.empty()) continue;
    if (colon != std::string::npos) w.place = w.whole.substr(0, colon);
    w.text = colon == std::string::npos ? w.whole : w.whole.substr(colon + 1);
    out.push_back(std::move(w));
  }
  return out;
}

}  // namespace ge::core
