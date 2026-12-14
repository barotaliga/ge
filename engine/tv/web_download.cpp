// Bringing a listed recording down from the web and taking it out of its carrier.
//
// ge:summary Brings one listed recording down over HTTP, by bytes when it sits inside a bundle
// ge:keywords tv web download recording bytes bundle carrier hash
// ge:skill net
// ge:test tests/tv_web_index_test.cpp
#include "tv/web_download.hpp"

#include <algorithm>
#include <optional>

#include "mod/sha256.hpp"
#include "tv/web_index.hpp"
#include "tv/web_spans.hpp"

namespace ge::tv {

namespace {

constexpr size_t kLocalHead = 30;
constexpr uint32_t kLocalMark = 0x04034b50;

uint32_t le(std::span<const uint8_t> b, size_t at, int width) {
  uint32_t v = 0;
  for (int i = width - 1; i >= 0; --i) v = (v << 8) | b[at + static_cast<size_t>(i)];
  return v;
}

// Where a zip entry's data starts after its local header; 0 when `b` holds no local header.
size_t local_data_at(std::span<const uint8_t> b) {
  if (b.size() < kLocalHead || le(b, 0, 4) != kLocalMark) return 0;
  return kLocalHead + le(b, 26, 2) + le(b, 28, 2);
}

void ask(WebDownload& f, int64_t from, int64_t to, double now_s) {
  f.leg.range_start = from;
  const net::HttpOptions o = to < 0 ? f.http_options : range_options(f.http_options, from, to);
  net::http_start(f.http, f.rec.url, o, now_s);
}

bool finish(WebDownload& f, bool ok, std::string why = {}) {
  f.running = false;
  f.done = ok;
  f.error = std::move(why);
  return true;
}

std::optional<std::string> zip_piece_trouble(size_t data_at, uint32_t packed, size_t have) {
  if (data_at == 0) return "its zip entry has no local header where the directory says";
  if (have < data_at || have - data_at < packed) return "its zip entry's data did not all come";
  return std::nullopt;
}

bool unpack_zip(const WebRecording& d, std::span<const uint8_t> piece, std::vector<uint8_t>& out,
                std::string& why) {
  vfs::ZipEntry member = d.zip;
  const size_t data_at = local_data_at(piece);
  member.data = static_cast<uint32_t>(data_at);
  std::optional<std::string> trouble = zip_piece_trouble(data_at, member.packed, piece.size());
  if (!trouble) return vfs::zip_unpack(piece, member, &out, &why);
  why = std::move(*trouble);
  return false;
}

bool unpack_game(const WebRecording& d, const RecordingKinds& kinds, std::span<const uint8_t> piece,
                 std::vector<uint8_t>& out, std::string& why) {
  if (piece.size() < d.entry.packed) {
    why = "short";
    return false;
  }
  const bool known = d.kind >= 0 && static_cast<size_t>(d.kind) < kinds.packed.size();
  if (!known || !kinds.packed[static_cast<size_t>(d.kind)].unpack) {
    why = "the game reads no such packed entry";
    return false;
  }
  return kinds.packed[static_cast<size_t>(d.kind)].unpack(
      piece.first(static_cast<size_t>(d.entry.packed)), d.entry, out, why);
}

// When the bytes fetched stop short of the member's payload (a long extra field), a second
// request goes out for exactly the payload.
bool ask_zip_data(WebDownload& f, std::span<const uint8_t> piece, double now_s) {
  const size_t data_at = local_data_at(piece);
  if (data_at == 0 || data_at + f.rec.zip.packed <= piece.size()) return false;
  f.leg.kept_head.assign(piece.begin(), piece.begin() + kLocalHead);
  f.leg.data_only = true;
  const int64_t start = f.rec.from + static_cast<int64_t>(data_at);
  ask(f, start, start + static_cast<int64_t>(f.rec.zip.packed) - 1, now_s);
  return true;
}

std::optional<std::string> response_problem(const net::HttpFetch& http) {
  if (http.state != net::HttpState::done) return http.error;
  if (http.status != 200 && http.status != 206) return net::http_status_text(http.status);
  return std::nullopt;
}

// Glues the fixed part saved from the first reply to the payload from the second; the name and
// extra lengths become zero since neither travels along.
std::vector<uint8_t> rejoin(std::span<const uint8_t> header, std::span<const uint8_t> data) {
  std::vector<uint8_t> out(header.begin(), header.end());
  std::fill_n(out.begin() + 26, 4, uint8_t{0});
  out.insert(out.end(), data.begin(), data.end());
  return out;
}

bool hash_matches(const WebDownload& f) {
  return !f.rec.checked || mod::sha256_hex(f.bytes.data(), f.bytes.size()) == f.rec.key;
}

}  // namespace

std::optional<std::vector<uint8_t>> extract_recording(const WebRecording& rec,
                                                      const RecordingKinds& kinds,
                                                      std::span<const uint8_t> piece,
                                                      std::string& why) {
  std::vector<uint8_t> out;
  bool made = false;
  switch (rec.pack) {
    case Carrier::whole:
      out.assign(piece.begin(), piece.end());
      made = true;
      break;
    case Carrier::zip:
      made = unpack_zip(rec, piece, out, why);
      break;
    case Carrier::game:
      made = unpack_game(rec, kinds, piece, out, why);
      break;
  }
  return made ? std::optional<std::vector<uint8_t>>(std::move(out)) : std::nullopt;
}

void WebDownload::begin(const WebRecording& what, const net::HttpOptions& options, double now_s) {
  *this = WebDownload{};
  rec = what;
  http_options = options;
  running = true;
  ask(*this, what.to < 0 ? 0 : what.from, what.to, now_s);
}

bool WebDownload::step(const RecordingKinds& kinds, double now_s) {
  if (!running) return true;
  if (!net::http_step(http, now_s)) return false;
  if (std::optional<std::string> bad = response_problem(http)) return finish(*this, false, *bad);
  const bool whole = rec.to < 0;
  const std::span<const uint8_t> got =
      whole ? std::span<const uint8_t>(http.body) : range_slice(http, leg.range_start);
  if (got.empty() && !whole) return finish(*this, false, "the answer does not hold it");
  if (!leg.data_only && rec.pack == Carrier::zip && ask_zip_data(*this, got, now_s)) return false;
  const std::vector<uint8_t> rebuilt =
      leg.data_only ? rejoin(leg.kept_head, got) : std::vector<uint8_t>{};
  const std::span<const uint8_t> source = leg.data_only ? std::span<const uint8_t>(rebuilt) : got;
  std::string why;
  std::optional<std::vector<uint8_t>> file = extract_recording(rec, kinds, source, why);
  const bool made = file.has_value();
  if (made) bytes = std::move(*file);
  if (made && !hash_matches(*this)) why = "not the one the hub listed";
  return finish(*this, made && why.empty(), why);
}

}  // namespace ge::tv
