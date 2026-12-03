// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE TEXT RULES OF QUAKE III ARENA'S GAME: how a number is read out of a map's or a player's
// text and how a few are written, exactly, since a place read a bit differently is another
// match. Header-only.
//
// - **A float read** (`q3_read_float`): leading bytes up to a space skipped, a sign, then
//   digits gathered in a 32-bit float (value × 10 + digit); after a point each digit adds
//   digit × fraction, the fraction a float starting at 0.1 and multiplied by 0.1 a digit. No
//   exponent. An integer (`q3_read_int`) the same way in a wrapping 32-bit int.
// - **Several floats out of one text** (`q3_scan_floats`): each read where the last one stopped.
//   A number that STARTS with a point is not read past its point (0, and the next ones 0 too).
// - **A float written** (`q3_write_float`): its whole part, then `places` digits each got by
//   dropping the whole part and multiplying by ten in float: cut, never rounded.
// - **Info texts** (`q3_info_get`, `q3_info_set`): `\key\value\key\value`, keys matched without
//   regard to case; a key or value holding a backslash, a semicolon or a quote is refused.
// - **Names compared** without regard to case (`q3_same_text`), and a name's colour marks and
//   unprintable bytes dropped (`q3_clean_text`).
//
// ge:summary Quake III Arena's text rules: numbers read and written, info texts, names compared
// ge:keywords q3 q3-text read-float read-int scan-floats write-float info-string info-get
// ge:keywords info-set case-insensitive clean-name colour-codes
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::server {

namespace q3_text_detail {

// The byte at `at` as a signed char, 0 past the end.
inline int at(std::string_view s, size_t i) {
  return i < s.size() ? static_cast<signed char>(s[i]) : 0;
}

}  // namespace q3_text_detail

// One float from `s` at `pos`, which moves past what was read.
inline float q3_scan_float(std::string_view s, size_t& pos) {
  using q3_text_detail::at;
  size_t i = pos;
  while (at(s, i) <= ' ') {
    if (!at(s, i)) {
      pos = i;
      return 0;
    }
    ++i;
  }
  float sign = 1;
  if (at(s, i) == '+') {
    ++i;
  } else if (at(s, i) == '-') {
    ++i;
    sign = -1;
  }
  float value = 0;
  int c = '0';
  if (at(s, i) != '.') {
    for (;;) {
      c = at(s, i++);
      if (c < '0' || c > '9') break;
      value = value * 10 + static_cast<float>(c - '0');
    }
  }
  if (c == '.') {
    float fraction = 0.1f;
    for (;;) {
      c = at(s, i++);
      if (c < '0' || c > '9') break;
      value += static_cast<float>(c - '0') * fraction;
      fraction *= 0.1f;
    }
  }
  pos = i;
  return value * sign;
}

// A text as one float: unlike a scanned one, a number may start with its point.
inline float q3_read_float(std::string_view s) {
  using q3_text_detail::at;
  size_t i = 0;
  while (at(s, i) <= ' ') {
    if (!at(s, i)) return 0;
    ++i;
  }
  float sign = 1;
  if (at(s, i) == '+') {
    ++i;
  } else if (at(s, i) == '-') {
    ++i;
    sign = -1;
  }
  float value = 0;
  int c = at(s, i);
  if (c != '.') {
    for (;;) {
      c = at(s, i++);
      if (c < '0' || c > '9') break;
      value = value * 10 + static_cast<float>(c - '0');
    }
  } else {
    ++i;
  }
  if (c == '.') {
    float fraction = 0.1f;
    for (;;) {
      c = at(s, i++);
      if (c < '0' || c > '9') break;
      value += static_cast<float>(c - '0') * fraction;
      fraction *= 0.1f;
    }
  }
  return value * sign;
}

inline int32_t q3_read_int(std::string_view s) {
  using q3_text_detail::at;
  size_t i = 0;
  while (at(s, i) <= ' ') {
    if (!at(s, i)) return 0;
    ++i;
  }
  uint32_t sign = 1;
  if (at(s, i) == '+') {
    ++i;
  } else if (at(s, i) == '-') {
    ++i;
    sign = static_cast<uint32_t>(-1);
  }
  uint32_t value = 0;
  for (;;) {
    const int c = at(s, i++);
    if (c < '0' || c > '9') break;
    value = value * 10u + static_cast<uint32_t>(c - '0');
  }
  return static_cast<int32_t>(value * sign);
}

// Three floats out of one text ("x y z").
inline void q3_scan_floats(std::string_view s, float out[3]) {
  size_t pos = 0;
  for (int i = 0; i < 3; ++i) out[i] = q3_scan_float(s, pos);
}

// `v` as text at least `width` wide with `places` digits after the point, cut.
inline std::string q3_write_float(float v, int width, int places) {
  const float signed_v = v;
  if (v < 0) v = -v;
  std::string whole;
  int32_t n = static_cast<int32_t>(v);
  do {
    whole.insert(whole.begin(), static_cast<char>('0' + n % 10));
    n /= 10;
  } while (n);
  if (signed_v < 0) whole.insert(whole.begin(), '-');
  std::string out;
  for (int w = width; static_cast<int>(whole.size()) < w; --w) out += ' ';
  out += whole;
  if (places > 0) out += '.';
  for (int d = 0; d < places; ++d) {
    v -= static_cast<float>(static_cast<int32_t>(v));
    v *= 10.0f;
    out += static_cast<char>('0' + static_cast<int32_t>(v) % 10);
  }
  return out;
}

inline int q3_lower(int c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; }

inline bool q3_same_text(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (q3_lower(static_cast<unsigned char>(a[i])) != q3_lower(static_cast<unsigned char>(b[i])))
      return false;
  return true;
}

// The value of `key` in an info text ("" when it has none).
inline std::string q3_info_get(std::string_view info, std::string_view key) {
  size_t i = 0;
  if (i < info.size() && info[i] == '\\') ++i;
  while (i <= info.size()) {
    const size_t key_end = info.find('\\', i);
    if (key_end == std::string_view::npos) return {};
    const std::string_view k = info.substr(i, key_end - i);
    size_t value_end = info.find('\\', key_end + 1);
    if (value_end == std::string_view::npos) value_end = info.size();
    if (q3_same_text(k, key)) return std::string(info.substr(key_end + 1, value_end - key_end - 1));
    if (value_end >= info.size()) return {};
    i = value_end + 1;
  }
  return {};
}

// Takes `key` out of an info text.
inline void q3_info_remove(std::string& info, std::string_view key) {
  if (key.find('\\') != std::string_view::npos) return;
  size_t i = 0;
  for (;;) {
    const size_t start = i;
    if (i < info.size() && info[i] == '\\') ++i;
    const size_t key_end = info.find('\\', i);
    if (key_end == std::string::npos) return;
    const std::string_view k = std::string_view(info).substr(i, key_end - i);
    size_t value_end = info.find('\\', key_end + 1);
    if (value_end == std::string::npos) value_end = info.size();
    if (k == key) {
      info.erase(start, value_end - start);
      return;
    }
    if (value_end >= info.size()) return;
    i = value_end;
  }
}

// Sets `key` to `value` at the front of an info text of at most `limit` bytes (an empty value
// only removes the key); false when either is refused or the text would grow past the limit.
inline bool q3_info_set(std::string& info, std::string_view key, std::string_view value,
                        size_t limit = 1024) {
  for (const char bad : {'\\', ';', '"'})
    if (key.find(bad) != std::string_view::npos || value.find(bad) != std::string_view::npos)
      return false;
  q3_info_remove(info, key);
  if (value.empty()) return true;
  if (info.size() + key.size() + value.size() + 2 > limit) return false;
  std::string front;
  front += '\\';
  front += key;
  front += '\\';
  front += value;
  info.insert(0, front);
  return true;
}

// A name with its colour marks (a caret and the byte after it) and every byte outside the
// printable ASCII range dropped.
inline std::string q3_clean_text(std::string_view s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (c == '^' && i + 1 < s.size() && s[i + 1] != '^') {
      ++i;
      continue;
    }
    if (c >= 0x20 && c <= 0x7e) out += c;
  }
  return out;
}

// A typed line's words, as a console splits one: at spaces, a quoted run one word.
inline std::vector<std::string_view> q3_split_words(std::string_view line) {
  std::vector<std::string_view> out;
  size_t at = 0;
  while (at < line.size()) {
    if (line[at] == ' ') {
      ++at;
      continue;
    }
    if (line[at] == '"') {
      const size_t close = std::min(line.find('"', at + 1), line.size());
      out.push_back(line.substr(at + 1, close - at - 1));
      at = close + 1;
      continue;
    }
    const size_t stop = std::min(line.find_first_of(" \"", at), line.size());
    out.push_back(line.substr(at, stop - at));
    at = stop;
  }
  return out;
}

}  // namespace shooters_edge::server
