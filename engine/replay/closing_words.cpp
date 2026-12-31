// One closing word off a file, and all of them changed (closing_words.hpp).
//
// ge:summary A .ged's closing words defined: walked with seeks, rewritten behind the blocks
// ge:keywords closing-words trailer final-meta seek varint closing_word reclose cut-short
// ge:skill replay
// ge:test tests/replay_pictures_test.cpp
#include "replay/closing_words.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace ge::replay {

namespace {

constexpr int64_t kLongestKey = 4096;

// The file read forward from a place, never past `end`.
struct Walk {
  std::istream& in;
  int64_t left = 0;
  bool bad = false;

  uint64_t u() {
    uint64_t v = 0;
    for (int shift = 0; shift < 64 && !bad; shift += 7) {
      const int c = left > 0 ? in.get() : -1;
      left--;
      if (c < 0) break;
      v |= static_cast<uint64_t>(c & 0x7F) << shift;
      if ((c & 0x80) == 0) return v;
    }
    bad = true;
    return 0;
  }
  // The length of what follows, all of it there.
  int64_t length() {
    const uint64_t n = u();
    if (bad || n > static_cast<uint64_t>(std::max<int64_t>(left, 0))) {
      bad = true;
      return 0;
    }
    return static_cast<int64_t>(n);
  }
  bool take(int64_t n, std::string& out) {
    out.resize(static_cast<size_t>(n));
    left -= n;
    if (n > 0 && !in.read(out.data(), static_cast<std::streamsize>(n))) bad = true;
    return !bad;
  }
  void skip(int64_t n) {
    left -= n;
    if (!in.seekg(n, std::ios::cur)) bad = true;
  }
};

}  // namespace

bool closing_word(std::istream& in, int64_t size, std::string_view key, int64_t most,
                  std::string& value) {
  std::array<uint8_t, 12> tail{};
  in.clear();
  if (size < 20 || !in.seekg(size - 12) || !in.read(reinterpret_cast<char*>(tail.data()), 12))
    return false;
  const std::optional<int64_t> begins = trailer_offset(tail, size);
  if (!begins || !in.seekg(*begins)) return false;
  Walk w{in, size - 12 - *begins};
  std::string text;
  if (w.left < 5 || !w.take(4, text) || text != "LAST") return false;
  w.left = w.length();
  const uint64_t words = w.u();
  for (uint64_t i = 0; i < words && !w.bad; i++) {
    const int64_t k = w.length();
    if (k > kLongestKey) {
      w.skip(k);
      text.clear();
    } else if (!w.take(k, text)) {
      return false;
    }
    const int64_t n = w.length();
    if (w.bad) return false;
    if (text == key) return n <= most && w.take(n, value);
    w.skip(n);
  }
  return false;
}

bool reclose(std::vector<uint8_t>& file, const ChangeWords& change, std::string& error) {
  StreamReader r;
  if (!read_stream_header(file, r, error)) return false;
  StreamWriter w;
  w.header = std::move(r.header);
  w.out = &file;
  Meta words;
  size_t ends = r.at;
  std::optional<Trailer> t = read_trailer(file);
  if (t) {
    ends = static_cast<size_t>(trailer_offset(file, static_cast<int64_t>(file.size())).value_or(0));
    w.index = std::move(t->index);
    words = std::move(t->meta);
  } else {
    BlockPeek b;
    std::string why;
    while (ends < file.size() && peek_block(file, ends, b, why) > 0) {
      w.index.push_back({static_cast<int64_t>(ends), b.time_ms, b.keyframe});
      ends += b.size;
    }
  }
  if (!change(words, !t, error)) return false;
  file.resize(ends);
  stream_finish(w, words);
  return true;
}

}  // namespace ge::replay
