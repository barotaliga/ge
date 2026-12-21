// A source listed a step at a time (web_index.hpp): its listing read, its archives opened.
//
// ge:summary A demo source listed a step at a time: listing readers, archives opened over ranges
// ge:keywords tv demo source listing archive zip directory range hub metadata tree
// ge:skill net
// ge:test tests/tv_web_index_test.cpp
#include "tv/web_index.hpp"
#include "tv/web_spans.hpp"

#include <algorithm>
#include <cstdio>
#include <optional>
#include <utility>

#include "console/cvar.hpp"
#include "core/json_read.hpp"

namespace ge::tv {

namespace {

constexpr int64_t kLeastCap = int64_t{64} << 20;
constexpr uint64_t kTailMost = 65557;  // the end record and the longest comment it may carry
constexpr size_t kHeadBytes = 12;
constexpr double kWholeMost = 9007199254740992.0;  // 2^53: past it a number is no count at all
constexpr double kPagesMost = 1000000;

uint32_t le(std::span<const uint8_t> b, size_t at, int width) {
  uint32_t v = 0;
  for (int i = width - 1; i >= 0; --i) v = (v << 8) | b[at + static_cast<size_t>(i)];
  return v;
}

std::string hyphened(std::string s) {
  std::ranges::replace(s, '/', '-');
  return s;
}

const core::JsonValue* field(const core::FlatJson& j, const std::string& key) {
  const auto it = j.find(key);
  return it == j.end() ? nullptr : &it->second;
}

std::string text_of(const core::FlatJson& j, const std::string& key) {
  const core::JsonValue* v = field(j, key);
  return v ? v->text : std::string();
}

uint64_t decimal(std::string_view s) {
  uint64_t n = 0;
  for (char c : s) {
    if (c < '0' || c > '9') return 0;
    n = n * 10 + static_cast<uint64_t>(c - '0');
  }
  return n;
}

uint64_t whole_number(const core::FlatJson& j, const std::string& key) {
  const core::JsonValue* v = field(j, key);
  if (!v || v->kind != core::JsonValue::Kind::number || !(v->number > 0)) return 0;
  return static_cast<uint64_t>(std::min(v->number, kWholeMost));
}

// Days since 1970-01-01 as a civil date (the proleptic Gregorian calendar).
void civil(int64_t days, int& y, int& m, int& d) {
  days += 719468;
  const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
  const int64_t doe = days - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y = static_cast<int>(yoe + era * 400 + (m <= 2 ? 1 : 0));
}

std::string utc_stamp(int64_t unix_s) {
  const int64_t day = unix_s >= 0 ? unix_s / 86400 : (unix_s - 86399) / 86400;
  const int64_t in_day = unix_s - day * 86400;
  int y = 0, m = 0, d = 0;
  civil(day, y, m, d);
  char out[32];
  std::snprintf(out, sizeof out, "%04d-%02d-%02d %02d%02d", y, m, d,
                static_cast<int>(in_day / 3600), static_cast<int>(in_day / 60 % 60));
  return out;
}

// One row of a zip's member table.
struct ZipRecord {
  vfs::ZipEntry entry;  // `data` is the member header's offset
  std::string name;     // forward slashes
};

// Walks a zip's member table row by row; each row's fixed part is 46 bytes.
class ZipRecordReader {
 public:
  explicit ZipRecordReader(std::span<const uint8_t> table) : table_(table) {}

  bool next(ZipRecord& out) {
    constexpr size_t kFixed = 46;
    const size_t left = pos_ <= table_.size() ? table_.size() - pos_ : 0;
    past_end_ = false;
    if (left < kFixed || le(table_, pos_, 4) != 0x02014b50) return false;
    const std::span<const uint8_t> row = table_.subspan(pos_);
    const size_t name_bytes = le(row, 28, 2);
    if (left - kFixed < name_bytes) {
      past_end_ = true;
      return false;
    }
    out.entry.data = le(row, 42, 4);
    out.entry.size = le(row, 24, 4);
    out.entry.packed = le(row, 20, 4);
    out.entry.crc = le(row, 16, 4);
    out.entry.method = static_cast<uint16_t>(le(row, 10, 2));
    out.name.assign(reinterpret_cast<const char*>(row.data() + kFixed), name_bytes);
    std::ranges::replace(out.name, '\\', '/');
    pos_ += kFixed + name_bytes + le(row, 30, 2) + le(row, 32, 2);
    return true;
  }

  [[nodiscard]] std::string trouble(uint32_t i) const {
    const std::string n = std::to_string(i);
    return past_end_ ? "entry " + n + " runs past its end" : "damaged at entry " + n;
  }

 private:
  std::span<const uint8_t> table_;
  size_t pos_{0};
  bool past_end_{false};
};

// A member worth listing as a recording, with its span: the member header (30 bytes and the
// name) plus the stored data, and 1 KiB of slack for the header's variable part.
std::optional<WebRecording> member_recording(const RecordingKinds& kinds,
                                             const IndexedBundle& bundle, const ZipRecord& rec) {
  const vfs::ZipEntry& z = rec.entry;
  if (rec.name.empty() || rec.name.back() == '/' || z.packed == 0xFFFFFFFFu) return std::nullopt;
  const uint64_t end = uint64_t{z.data} + 30 + rec.name.size() + z.packed;
  if (end > bundle.bytes || !is_recording(kinds, rec.name)) return std::nullopt;
  WebRecording r;
  r.pack = Carrier::zip;
  r.zip = z;
  r.bytes = z.size;
  r.url = bundle.url;
  r.path = bundle.path + "/" + rec.name;
  r.from = z.data;
  r.to = static_cast<int64_t>(std::min(end + 1023, bundle.bytes - 1));
  return r;
}

std::string row_key(std::string_view list, size_t i, std::string_view name) {
  return std::string(list) + "." + std::to_string(i) + "." + std::string(name);
}

bool flat_or_say(std::string_view json, std::string_view what, core::FlatJson& j,
                 std::string& why) {
  std::string err;
  if (core::read_flat(json, j, err, true)) return true;
  why = std::string(what) + " does not read: " + err;
  return false;
}

// "<date> <mode> <map>" for a hub's demo, the parts it lacks left out.
std::string hub_label(const core::FlatJson& j, size_t i) {
  std::string label =
      utc_stamp(static_cast<int64_t>(whole_number(j, row_key("demos", i, "start"))));
  for (const std::string_view part : {"mode", "map"}) {
    const std::string word = text_of(j, row_key("demos", i, part));
    label += word.empty() ? "" : " " + word;
  }
  return label;
}

// The hub's fields for one listed demo, read once.
struct HubFields {
  std::string sha, file, kind, server;
  uint64_t size = 0;
};

HubFields hub_fields(const core::FlatJson& j, size_t i) {
  auto field = [&](std::string_view name) { return text_of(j, row_key("demos", i, name)); };
  return {field("sha256"), field("file"), field("kind"), field("server"),
          whole_number(j, row_key("demos", i, "size"))};
}

// Only recordings with a full hash, served from a path on the hub itself, are kept.
bool hub_keeps(const HubFields& f) {
  constexpr size_t kHashLetters = 64;
  return f.kind == "demo" && f.sha.size() == kHashLetters && f.file.starts_with('/');
}

// One demo of a hub's feed; nothing for a run, a short hash or a file outside the site.
std::optional<WebRecording> hub_row(const core::FlatJson& j, size_t i, const std::string& files) {
  HubFields f = hub_fields(j, i);
  if (!hub_keeps(f)) return std::nullopt;
  const std::string folder = hyphened(f.server.empty() ? "unnamed server" : f.server);
  WebRecording r;
  r.path = folder + "/" + hyphened(hub_label(j, i)) + ".ged";
  r.url = files + f.file.substr(1);
  r.bytes = f.size;
  r.checked = true;
  r.key = std::move(f.sha);
  return r;
}

void push_recording(WebIndex& l, WebRecording d) {
  const bool room = l.recordings.size() < kIndexMost;
  if (room) {
    d.key = d.key.empty() ? stable_id(l.source.name, d.path) : d.key;
    l.recordings.emplace_back(std::move(d));
  } else if (!l.feed.capped_said) {
    l.feed.capped_said = true;
    l.log.emplace_back(l.source.name + ": more than " + std::to_string(kIndexMost) +
                       " recordings; the rest are passed over");
  }
}

void ask(WebIndex& l, const std::string& url, int64_t from, int64_t to, double now_s) {
  l.walk.range_start = from;
  const net::HttpOptions o = to < 0 ? l.options.http : range_options(l.options.http, from, to);
  net::http_start(l.http, url, o, now_s);
}

bool answered(const net::HttpFetch& f, bool ranges_too) {
  if (f.state != net::HttpState::done) return false;
  return f.status == 200 || (ranges_too && f.status == 206);
}

std::string answer_trouble(const net::HttpFetch& f) {
  return f.state == net::HttpState::done ? net::http_status_text(f.status) : f.error;
}

}  // namespace

bool index_open_bundles(WebIndex& l, const RecordingKinds& /*kinds*/, double now_s) {
  if (l.walk.bundle >= l.bundles.size()) {
    l.running = false;
    l.done = true;
    return true;
  }
  const IndexedBundle& a = l.bundles[l.walk.bundle];
  l.walk.step = 1;
  const auto size = static_cast<int64_t>(a.bytes);
  if (a.zip) {
    const int64_t tail = std::min(size, static_cast<int64_t>(kTailMost));
    ask(l, a.url, size - tail, size - 1, now_s);
  } else {
    ask(l, a.url, 0, static_cast<int64_t>(kHeadBytes) - 1, now_s);
  }
  return false;
}

namespace {

// The archive now open is passed over with `why`; the listing goes on to the next.
bool pass_over(WebIndex& l, const RecordingKinds& kinds, std::string_view why, double now_s) {
  const IndexedBundle& a = l.bundles[l.walk.bundle];
  l.log.push_back(l.source.name + ": " + a.path + " is passed over: " + std::string(why));
  ++l.walk.bundle;
  return index_open_bundles(l, kinds, now_s);
}

// Sends for the bundle's member table, `size` bytes at `at`, unless it is over the options' limit.
bool ask_directory(WebIndex& l, const RecordingKinds& kinds, uint64_t at, uint64_t size,
                   double now_s) {
  const bool too_big = size > l.options.largest_dir;
  if (too_big) return pass_over(l, kinds, "its directory is too large", now_s);
  const auto first = static_cast<int64_t>(at);
  const int64_t last = first + static_cast<int64_t>(size) - 1;
  l.walk.step = 2;
  l.walk.table_at = at;
  ask(l, l.bundles[l.walk.bundle].url, first, last, now_s);
  return false;
}

bool archive_head(WebIndex& l, const RecordingKinds& kinds, std::span<const uint8_t> got,
                  double now_s) {
  const IndexedBundle& a = l.bundles[l.walk.bundle];
  if (a.zip) {
    const std::optional<ZipTail> end = locate_zip_end(got, a.bytes);
    if (!end) return pass_over(l, kinds, "no zip directory", now_s);
    l.walk.table_count = end->count;
    return ask_directory(l, kinds, end->dir_at, end->dir_bytes, now_s);
  }
  const BundleFormat& k = kinds.packed[static_cast<size_t>(a.kind)];
  uint64_t dir_at = 0;
  std::string why;
  if (!k.head || !k.head(got, dir_at, l.walk.table_count, why))
    return pass_over(l, kinds, why, now_s);
  if (dir_at >= a.bytes) return pass_over(l, kinds, "its directory is past its end", now_s);
  return ask_directory(l, kinds, dir_at, a.bytes - dir_at, now_s);
}

// A game bundle's member worth listing: a stored file with bytes, named like a recording.
bool wanted_member(const RecordingKinds& kinds, const BundleMember& e) {
  return e.file && e.packed != 0 && is_recording(kinds, e.name);
}

// The recording one member of a game bundle becomes, fetched later by its byte span.
WebRecording packed_member(const IndexedBundle& a, const BundleMember& e) {
  WebRecording d;
  d.pack = Carrier::game;
  d.kind = a.kind;
  d.entry = e;
  d.bytes = e.size;
  d.url = a.url;
  d.path = a.path + "/" + e.name;
  d.from = static_cast<int64_t>(e.at);
  d.to = d.from + static_cast<int64_t>(e.packed) - 1;
  return d;
}

void take_packed(WebIndex& l, const RecordingKinds& kinds, const IndexedBundle& a,
                 std::span<const BundleMember> entries) {
  for (const BundleMember& e : entries) {
    if (wanted_member(kinds, e)) push_recording(l, packed_member(a, e));
  }
}

bool archive_directory(WebIndex& l, const RecordingKinds& kinds, std::span<const uint8_t> got,
                       double now_s) {
  const IndexedBundle& a = l.bundles[l.walk.bundle];
  std::string why;
  if (a.zip) {
    if (!parse_zip_members(l, kinds, a, got, l.walk.table_count, why)) {
      return pass_over(l, kinds, why, now_s);
    }
  } else {
    std::vector<BundleMember> entries;
    const BundleFormat& k = kinds.packed[static_cast<size_t>(a.kind)];
    if (!k.directory || !k.directory(got, l.walk.table_count, entries, why)) {
      return pass_over(l, kinds, why, now_s);
    }
    take_packed(l, kinds, a, entries);
  }
  ++l.walk.bundle;
  return index_open_bundles(l, kinds, now_s);
}

bool fail(WebIndex& l, std::string why) {
  l.running = false;
  l.error = std::move(why);
  return true;
}

bool listing_answer(WebIndex& l, const RecordingKinds& kinds, double now_s) {
  if (!answered(l.http, false)) {
    return fail(l, "its listing (" + l.http.url + ") did not come: " + answer_trouble(l.http));
  }
  const std::string_view json(reinterpret_cast<const char*>(l.http.body.data()),
                              l.http.body.size());
  std::string why;
  bool ok = false;
  switch (l.source.kind) {
    case WebKind::hub:
      ok = parse_hub_page(l, json, why);
      break;
    case WebKind::archive:
      ok = parse_archive_item(l, kinds, json, why);
      break;
    case WebKind::github:
      ok = parse_git_tree(l, kinds, json, why);
      break;
  }
  if (!ok) return fail(l, why);
  if (l.source.kind != WebKind::hub) return index_open_bundles(l, kinds, now_s);
  if (l.feed.at < l.feed.of && l.recordings.size() < kIndexMost) {
    ++l.feed.at;
    ask(l, l.source.listing + std::to_string(l.feed.at), 0, -1, now_s);
    return false;
  }
  l.running = false;
  l.done = true;
  return true;
}

}  // namespace

net::HttpOptions range_options(const net::HttpOptions& base, int64_t from, int64_t to) {
  net::HttpOptions o = base;
  o.from = from;
  o.to = to;
  o.most_bytes = static_cast<size_t>(std::max(to - from + 1, kLeastCap));
  return o;
}

std::span<const uint8_t> range_slice(const net::HttpFetch& f, int64_t from) {
  const int64_t skip = from - f.offset;
  if (skip < 0 || skip > static_cast<int64_t>(f.body.size())) return {};
  return std::span<const uint8_t>(f.body).subspan(static_cast<size_t>(skip));
}

void WebIndex::begin(const WebSource& from, const IndexOptions& with, double now_s) {
  *this = WebIndex{};
  source = from;
  options = with;
  running = true;
  const std::string first = from.kind == WebKind::hub ? from.listing + "1" : from.listing;
  ask(*this, first, 0, -1, now_s);
}

bool WebIndex::step(const RecordingKinds& kinds, double now_s) {
  WebIndex& l = *this;
  if (!running) return true;
  if (!net::http_step(http, now_s)) return false;
  if (walk.step == 0) return listing_answer(l, kinds, now_s);
  if (!answered(http, true)) return pass_over(l, kinds, answer_trouble(http), now_s);
  const std::span<const uint8_t> got = range_slice(http, walk.range_start);
  return walk.step == 1 ? archive_head(l, kinds, got, now_s)
                        : archive_directory(l, kinds, got, now_s);
}

void index_add_file(WebIndex& l, const RecordingKinds& kinds, std::string_view path,
                    uint64_t size) {
  const std::string url = l.source.files + net::url_escape(path);
  const int kind = bundle_format_of(kinds, path);
  const bool zip = file_extension(path) == "zip";
  if (zip || kind >= 0) {
    l.bundles.push_back({.path = std::string(path),
                         .url = url,
                         .bytes = size,
                         .zip = zip,
                         .kind = zip ? -1 : kind});
    return;
  }
  if (!is_recording(kinds, path)) return;
  WebRecording d;
  d.path = std::string(path);
  d.url = url;
  d.bytes = size;
  push_recording(l, std::move(d));
}

void index_order_bundles(WebIndex& l, const RecordingKinds& kinds) {
  const bool crowd = l.bundles.size() > l.options.crowd;
  std::vector<IndexedBundle> kept;
  for (IndexedBundle& a : l.bundles) {
    if (a.bytes == 0) continue;
    if (!crowd || a.bytes >= l.options.small) {
      kept.push_back(std::move(a));
      continue;
    }
    if (a.zip || !kinds.packed[static_cast<size_t>(a.kind)].opened_whole) continue;
    WebRecording d;
    d.path = a.path;
    d.url = a.url;
    d.bytes = a.bytes;
    push_recording(l, std::move(d));
  }
  l.bundles = std::move(kept);
  l.walk.bundle = 0;
}

bool parse_archive_item(WebIndex& l, const RecordingKinds& kinds, std::string_view json,
                        std::string& why) {
  core::FlatJson j;
  if (!flat_or_say(json, "the item's metadata", j, why)) return false;
  l.title = text_of(j, "metadata.title");
  if (l.title.empty()) l.title = l.source.item;
  const std::string keep = console::lower(l.source.path);
  size_t i = 0;
  for (;; ++i) {
    const std::string at = "files." + std::to_string(i);
    const std::string name = text_of(j, at + ".name");
    if (name.empty()) break;
    const std::string low = console::lower(name);
    const bool kept = keep.empty() || low == keep || low.starts_with(keep + "/");
    if (kept) index_add_file(l, kinds, name, decimal(text_of(j, at + ".size")));
  }
  if (i == 0) {
    why = "the item has no files";
    return false;
  }
  index_order_bundles(l, kinds);
  return true;
}

bool parse_git_tree(WebIndex& l, const RecordingKinds& kinds, std::string_view json,
                    std::string& why) {
  core::FlatJson j;
  if (!flat_or_say(json, "the repository's listing", j, why)) return false;
  const core::JsonValue* cut = field(j, "truncated");
  l.feed.cut_short = cut && cut->kind == core::JsonValue::Kind::boolean && cut->boolean;
  l.title = l.source.item;
  for (size_t i = 0;; ++i) {
    const std::string at = "tree." + std::to_string(i);
    const std::string path = text_of(j, at + ".path");
    if (path.empty()) break;
    if (text_of(j, at + ".type") == "blob")
      index_add_file(l, kinds, path, whole_number(j, at + ".size"));
  }
  index_order_bundles(l, kinds);
  return true;
}

bool parse_hub_page(WebIndex& l, std::string_view json, std::string& why) {
  core::FlatJson j;
  if (!flat_or_say(json, "the hub's demo list", j, why)) return false;
  const core::JsonValue* count = field(j, "pages");
  if (count == nullptr) {
    why = "it gives no page count; is it a hub with a demo archive?";
    return false;
  }
  l.title = l.source.item + "'s demos";
  l.feed.of = static_cast<int>(std::clamp(count->number, 1.0, kPagesMost));
  for (size_t i = 0; field(j, row_key("demos", i, "sha256")) != nullptr; ++i) {
    if (std::optional<WebRecording> r = hub_row(j, i, l.source.files)) {
      push_recording(l, std::move(*r));
    }
  }
  return true;
}

std::optional<ZipTail> locate_zip_end(std::span<const uint8_t> tail, uint64_t archive_bytes) {
  constexpr size_t kEndBytes = 22;
  constexpr uint32_t kEndMark = 0x06054b50;
  const size_t last = tail.size() < kEndBytes ? 0 : tail.size() - kEndBytes + 1;
  for (size_t back = 0; back < last; ++back) {
    const size_t at = last - 1 - back;
    if (le(tail, at, 4) != kEndMark) continue;
    const ZipTail found{.dir_at = le(tail, at + 16, 4),
                        .dir_bytes = le(tail, at + 12, 4),
                        .count = le(tail, at + 10, 2)};
    if (found.dir_at + found.dir_bytes > archive_bytes) return std::nullopt;
    return found;
  }
  return std::nullopt;
}

bool parse_zip_members(WebIndex& l, const RecordingKinds& kinds, const IndexedBundle& bundle,
                       std::span<const uint8_t> dir, uint32_t count, std::string& why) {
  ZipRecordReader reader{dir};
  for (uint32_t i = 0; i < count; ++i) {
    ZipRecord rec;
    if (!reader.next(rec)) {
      why = reader.trouble(i);
      return false;
    }
    if (std::optional<WebRecording> r = member_recording(kinds, bundle, rec)) {
      push_recording(l, std::move(*r));
    }
  }
  return true;
}

}  // namespace ge::tv
