// A TV node's playlist (playlist.hpp): the shared clock, the list's text, a viewer's order and a
// shared moment's words.
//
// ge:summary The playlist's clock, its text read, a viewer's order, a shared moment's words
// ge:keywords tv playlist clock parse shuffle share
// ge:skill replay net
// ge:test tests/tv_playlist_test.cpp
#include "tv/playlist.hpp"

#include <algorithm>
#include <cstdio>
#include <numeric>
#include <utility>

#include "core/prng.hpp"

namespace ge::tv {

int64_t playlist_round_ms(const Playlist& p) {
  int64_t sum = 0;
  for (const PlaylistEntry& e : p.entries) sum += std::max<int64_t>(e.length_ms, 0);
  return sum;
}

PlaylistAt playlist_at(const Playlist& p, int64_t now_ms) {
  const int64_t round = playlist_round_ms(p);
  if (round <= 0) return {};
  int64_t at = (now_ms - p.epoch_ms) % round;
  if (at < 0) at += round;
  for (size_t i = 0; i < p.entries.size(); i++) {
    const int64_t len = std::max<int64_t>(p.entries[i].length_ms, 0);
    if (at < len) return {static_cast<int>(i), at};
    at -= len;
  }
  return {};
}

int64_t playlist_epoch(const Playlist& p, int64_t now_ms, int64_t unix_ms) {
  const int64_t round = playlist_round_ms(p);
  if (round <= 0) return now_ms;
  return now_ms - ((unix_ms % round) + round) % round;
}

const std::string& playlist_title(const PlaylistEntry& e) {
  return e.title.empty() ? e.name : e.title;
}

int playlist_find(const Playlist& p, std::string_view hash) {
  if (hash.size() < 6) return -1;
  for (size_t i = 0; i < p.entries.size(); i++)
    if (std::string_view(p.entries[i].sha256).starts_with(hash)) return static_cast<int>(i);
  return -1;
}

bool playlist_parse(std::string_view text, std::vector<PlaylistLine>& out, std::string& error) {
  out.clear();
  int number = 0;
  while (!text.empty()) {
    const size_t nl = text.find('\n');
    std::string_view line = text.substr(0, nl);
    text = nl == std::string_view::npos ? std::string_view() : text.substr(nl + 1);
    number++;
    const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };
    while (!line.empty() && blank(line.front())) line.remove_prefix(1);
    while (!line.empty() && blank(line.back())) line.remove_suffix(1);
    if (line.empty() || line.front() == '#') continue;
    PlaylistLine l;
    l.line = number;
    if (line.front() == '"') {
      const size_t close = line.find('"', 1);
      if (close == std::string_view::npos) {
        error = "line " + std::to_string(number) +
                ": the quoted file name never closes; end it with a second \"";
        return false;
      }
      l.file = std::string(line.substr(1, close - 1));
      line.remove_prefix(close + 1);
    } else {
      size_t end = 0;
      while (end < line.size() && !blank(line[end])) end++;
      l.file = std::string(line.substr(0, end));
      line.remove_prefix(end);
    }
    while (!line.empty() && blank(line.front())) line.remove_prefix(1);
    l.title = std::string(line);
    if (l.file.empty()) {
      error = "line " + std::to_string(number) + ": no file is named; write a recording's file";
      return false;
    }
    if (out.size() >= kMostPlaylist) {
      error = "line " + std::to_string(number) + ": a playlist holds at most " +
              std::to_string(kMostPlaylist) + " recordings; split the list";
      return false;
    }
    out.push_back(std::move(l));
  }
  return true;
}

std::vector<int> playlist_order(int count, bool shuffle, uint32_t seed, int first) {
  std::vector<int> order(static_cast<size_t>(std::max(count, 0)));
  std::iota(order.begin(), order.end(), 0);
  if (!shuffle || count < 2) return order;
  core::Rng rng = core::make_rng(seed);
  for (int i = count - 1; i > 0; i--)
    std::swap(order[static_cast<size_t>(i)], order[static_cast<size_t>(core::int_in(rng, 0, i))]);
  if (const auto it = std::find(order.begin(), order.end(), first); it != order.end())
    std::rotate(order.begin(), it, order.end());
  return order;
}

int playlist_step(const std::vector<int>& order, int entry, int step) {
  if (order.empty()) return -1;
  const int n = static_cast<int>(order.size());
  const auto it = std::find(order.begin(), order.end(), entry);
  const int at = it == order.end() ? 0 : static_cast<int>(it - order.begin());
  return order[static_cast<size_t>((((at + step) % n) + n) % n)];
}

std::string share_text(const PlaylistEntry& e, double t_s) {
  char t[32];
  std::snprintf(t, sizeof t, "%lld", static_cast<long long>(std::max(t_s, 0.0)));
  return "demo=" + e.sha256.substr(0, kShareHash) + "&t=" + t;
}

bool share_parse(std::string_view text, std::string& hash, double& t_s) {
  hash.clear();
  t_s = 0;
  if (!text.empty() && text.front() == '#') text.remove_prefix(1);
  while (!text.empty()) {
    const size_t amp = text.find('&');
    const std::string_view word = text.substr(0, amp);
    text = amp == std::string_view::npos ? std::string_view() : text.substr(amp + 1);
    if (word.starts_with("demo=")) {
      const std::string_view h = word.substr(5);
      const bool hex = std::all_of(h.begin(), h.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
      });
      if (hex && h.size() >= 6 && h.size() <= 64) hash = std::string(h);
    } else if (word.starts_with("t=")) {
      double v = 0;
      bool ok = word.size() > 2 && word.size() < 12;
      for (const char c : word.substr(2)) {
        if (c < '0' || c > '9') ok = false;
        v = v * 10 + (c - '0');
      }
      if (ok) t_s = v;
    }
  }
  return !hash.empty();
}

}  // namespace ge::tv
