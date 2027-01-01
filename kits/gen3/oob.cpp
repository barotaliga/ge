// Connectionless packets written and read: the marker, the line and its words, the connect
// packet's packed info, and info string keys.
//
// ge:summary Quake III Arena's connectionless packets: writers, the reader's words, info keys
// ge:keywords q3 oob out-of-band connectionless connect tokenize words info-string
// ge:skill gen3 net
// ge:test tests/gen3_oob_test.cpp
#include "gen3/oob.hpp"

#include <cstring>

#include "gen3/adaptive.hpp"
#include "gen3/bits.hpp"

namespace ge::gen3 {

namespace {

constexpr size_t kMarker = 4;       // the 0xFF bytes
constexpr size_t kPackedFrom = 12;  // a connect packet's packed part: past `connect `
constexpr std::string_view kConnect = "connect";

char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }

// The pair `key` names in `info`: where it starts and ends, or false.
bool find_pair(std::string_view info, std::string_view key, bool any_case, size_t& from, size_t& to,
               std::string_view& value) {
  size_t at = 0;
  while (at < info.size()) {
    from = at;
    if (info[at] == '\\') at++;
    const size_t key_end = info.find('\\', at);
    if (key_end == std::string_view::npos) return false;
    const std::string_view found = info.substr(at, key_end - at);
    size_t value_end = info.find('\\', key_end + 1);
    if (value_end == std::string_view::npos) value_end = info.size();
    value = info.substr(key_end + 1, value_end - key_end - 1);
    to = value_end;
    if (any_case ? same_word(found, key) : found == key) return true;
    at = value_end;
  }
  return false;
}

}  // namespace

// A byte above 127 parts words as a blank does.
void line_words(std::string_view text, std::vector<std::string>& words) {
  size_t at = 0;
  const auto here = [&](size_t i) { return i < text.size() ? text[i] : '\0'; };
  const auto opens_comment = [&](size_t i) {
    return here(i) == '/' && (here(i + 1) == '/' || here(i + 1) == '*');
  };
  while (words.size() < kOobWords) {
    for (;;) {
      while (at < text.size() && int8_t(text[at]) <= ' ') at++;
      if (at >= text.size()) return;
      if (here(at) == '/' && here(at + 1) == '/') return;
      if (here(at) != '/' || here(at + 1) != '*') break;
      while (at < text.size() && (here(at) != '*' || here(at + 1) != '/')) at++;
      if (at >= text.size()) return;
      at += 2;
    }
    std::string& word = words.emplace_back();
    if (text[at] == '"') {
      at++;
      while (at < text.size() && text[at] != '"') word += text[at++];
      if (at >= text.size()) return;
      at++;
      continue;
    }
    // A word ends at a blank, a quote or a comment's start.
    while (at < text.size() && int8_t(text[at]) > ' ' && text[at] != '"' && !opens_comment(at))
      word += text[at++];
    if (at >= text.size()) return;
  }
}

std::vector<uint8_t> oob_text(std::string_view text) {
  std::vector<uint8_t> out(kMarker, 0xFF);
  out.insert(out.end(), text.begin(), text.end());
  return out;
}

std::vector<uint8_t> oob_connect_plain(std::string_view info) {
  std::string text = "connect \"";
  text.append(info).append("\"");
  return oob_text(text);
}

std::vector<uint8_t> oob_connect(std::string_view info) {
  std::vector<uint8_t> out = oob_text("connect ");
  std::string quoted;
  quoted.reserve(info.size() + 2);
  quoted += '"';
  quoted += info;
  quoted += '"';
  const std::vector<uint8_t> packed =
      adaptive_pack({reinterpret_cast<const uint8_t*>(quoted.data()), quoted.size()});
  out.insert(out.end(), packed.begin(), packed.end());
  return out;
}

bool read_oob(std::span<const uint8_t> datagram, OobPacket& out, bool by_server) {
  out = {};
  if (datagram.size() < kMarker) return false;
  for (size_t i = 0; i < kMarker; i++)
    if (datagram[i] != 0xFF) return false;
  // A connect packet's text, unpacked into the room a message has.
  std::vector<uint8_t> plain;
  std::span<const uint8_t> text = datagram.subspan(kMarker);
  if (by_server && text.size() >= kConnect.size() &&
      std::memcmp(text.data(), kConnect.data(), kConnect.size()) == 0 &&
      datagram.size() > kPackedFrom) {
    bool cut = false;
    plain.assign(text.begin(), text.begin() + (kPackedFrom - kMarker));
    const std::vector<uint8_t> info =
        adaptive_unpack(datagram.subspan(kPackedFrom), kMaxMessage - kPackedFrom, cut);
    plain.insert(plain.end(), info.begin(), info.end());
    text = plain;
  }
  size_t at = 0;
  for (; at < text.size() && out.line.size() < kMaxString - 1; at++) {
    const uint8_t c = text[at];
    if (c == 0 || c == '\n') {
      at++;
      break;
    }
    out.line += c == '%' ? '.' : char(c);
  }
  line_words(out.line, out.words);
  for (; at < text.size() && out.rest.size() < kMaxString - 1; at++) {
    const uint8_t c = text[at];
    if (c == 0) break;
    out.rest += c == '%' || c > 127 ? '.' : char(c);
  }
  return true;
}

bool same_word(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++)
    if (lower(a[i]) != lower(b[i])) return false;
  return true;
}

std::string packet_info_value(std::string_view info, std::string_view key) {
  size_t from = 0, to = 0;
  std::string_view value;
  return find_pair(info, key, true, from, to, value) ? std::string(value) : std::string();
}

bool packet_info_set(std::string& info, std::string_view key, std::string_view value) {
  constexpr std::string_view kNever = "\\;\"";
  if (key.find_first_of(kNever) != std::string_view::npos ||
      value.find_first_of(kNever) != std::string_view::npos)
    return false;
  size_t from = 0, to = 0;
  std::string_view old;
  if (find_pair(info, key, false, from, to, old)) info.erase(from, to - from);
  if (value.empty()) return true;
  if (key.size() + value.size() + 2 + info.size() > kInfoChars) return false;
  std::string pair;
  pair.reserve(key.size() + value.size() + 2 + info.size());
  pair += '\\';
  pair += key;
  pair += '\\';
  pair += value;
  info.insert(0, pair);
  return true;
}

bool oob_connect_recode(bool pack, const std::string& in, std::string& out, bool packed) {
  const std::string head = std::string(kMarker, '\xff') + std::string(kConnect);
  if (!in.starts_with(head) || in.size() <= kPackedFrom) return false;
  std::string tail = in.substr(kPackedFrom);
  const std::span<const uint8_t> bytes{reinterpret_cast<const uint8_t*>(tail.data()), tail.size()};
  if (packed) {
    bool cut = false;
    const std::vector<uint8_t> turned =
        pack ? adaptive_pack(bytes) : adaptive_unpack(bytes, kMaxMessage - kPackedFrom, cut);
    if (cut) return false;
    tail.assign(turned.begin(), turned.end());
  }
  const size_t from = pack ? std::string::npos : tail.find('"'), to = tail.rfind('"');
  if (from != std::string::npos && to > from) {
    std::string info = tail.substr(from + 1, to - from - 1);
    std::string letters(packet_info_value(info, "challenge"));
    for (char& c : letters) c = c == '-' ? 'm' : c >= '0' && c <= '9' ? char('a' + (c - '0')) : 'z';
    packet_info_set(info, kFrontKey, letters);
    tail.replace(from + 1, to - from - 1, info);
  }
  out = in.substr(0, kPackedFrom) + tail;
  return true;
}

int32_t take_front_number(std::string& info, int32_t challenge) {
  std::string said(packet_info_value(info, kFrontKey));
  if (said.empty()) return challenge;
  packet_info_set(info, kFrontKey, "");
  for (char& c : said) c = c == 'm' ? '-' : char('0' + (c - 'a'));
  return packet_number(said);
}

int32_t packet_number(std::string_view text) {
  size_t at = 0;
  while (at < text.size() && (text[at] == ' ' || (text[at] >= '\t' && text[at] <= '\r'))) at++;
  bool negative = false;
  if (at < text.size() && (text[at] == '-' || text[at] == '+')) negative = text[at++] == '-';
  uint32_t n = 0;
  for (; at < text.size() && text[at] >= '0' && text[at] <= '9'; at++)
    n = n * 10 + uint32_t(text[at] - '0');
  return int32_t(negative ? 0u - n : n);
}

}  // namespace ge::gen3
