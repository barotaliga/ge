// A demo source listed and a recording fetched (engine/tv/web_index.hpp, web_download.hpp): the
// item, tree and hub readers, a zip's end record and member table, crowds of archives, a hub listed
// page by page over loopback, archives opened over ranges, and recordings fetched whole, out of a
// zip (its data asked again when the header's extra field is long) and out of a game's packed kind.
//
// ge:summary Tests: demo source listings and fetches: readers, zip tables, ranges, hub pages
// ge:keywords test tv demo source listing fetch zip range hub archive packed loopback
// ge:skill net testing
// ge:test tests/tv_web_index_test.cpp
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "mod/sha256.hpp"
#include "tv/web_download.hpp"
#include "tv/web_index.hpp"
#include "tv/web_spans.hpp"
#include "tv_web_server.hpp"
#include "vfs/zip.hpp"

namespace gt = ge::tv;

namespace {

// A game's toy packed kind: "TOYP", the directory's offset and count (32-bit), then entries of a
// 16-byte name, an offset and a size; an entry's bytes are stored backwards.
gt::BundleFormat toy_kind() {
  gt::BundleFormat k;
  k.ending = "toy";
  k.head = [](std::span<const uint8_t> h, uint64_t& at, uint32_t& count, std::string& why) {
    if (h.size() < 12 || std::memcmp(h.data(), "TOYP", 4) != 0) {
      why = "not a toy pack";
      return false;
    }
    uint32_t a = 0;
    std::memcpy(&a, h.data() + 4, 4);
    std::memcpy(&count, h.data() + 8, 4);
    at = a;
    return true;
  };
  k.directory = [](std::span<const uint8_t> d, uint32_t count, std::vector<gt::BundleMember>& out,
                   std::string& why) {
    if (d.size() < size_t{count} * 24) {
      why = "short directory";
      return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
      gt::BundleMember e;
      const uint8_t* p = d.data() + size_t{i} * 24;
      e.name.assign(reinterpret_cast<const char*>(p),
                    strnlen(reinterpret_cast<const char*>(p), 16));
      uint32_t at = 0, size = 0;
      std::memcpy(&at, p + 16, 4);
      std::memcpy(&size, p + 20, 4);
      e.at = at;
      e.packed = e.size = size;
      out.push_back(e);
    }
    return true;
  };
  k.unpack = [](std::span<const uint8_t> packed, const gt::BundleMember&, std::vector<uint8_t>& out,
                std::string&) {
    out.assign(packed.rbegin(), packed.rend());
    return true;
  };
  return k;
}

gt::RecordingKinds kinds() {
  gt::RecordingKinds k;
  k.endings = {"mvd", "ged"};
  k.packed.push_back(toy_kind());
  return k;
}

std::string toy_pack(const std::vector<std::pair<std::string, std::string>>& files) {
  std::string body;
  std::string dir;
  for (const auto& [name, bytes] : files) {
    const uint32_t at = 12 + static_cast<uint32_t>(body.size());
    const auto size = static_cast<uint32_t>(bytes.size());
    body.append(bytes.rbegin(), bytes.rend());
    std::string row(16, '\0');
    row.replace(0, name.size(), name);
    row.append(reinterpret_cast<const char*>(&at), 4);
    row.append(reinterpret_cast<const char*>(&size), 4);
    dir += row;
  }
  const uint32_t dir_at = 12 + static_cast<uint32_t>(body.size());
  const auto count = static_cast<uint32_t>(files.size());
  std::string out = "TOYP";
  out.append(reinterpret_cast<const char*>(&dir_at), 4);
  out.append(reinterpret_cast<const char*>(&count), 4);
  return out + body + dir;
}

std::string as_text(const std::vector<uint8_t>& b) { return {b.begin(), b.end()}; }
std::vector<uint8_t> as_bytes(const std::string& s) { return {s.begin(), s.end()}; }

gt::WebIndex listing_of(const char* source) {
  gt::WebIndex l;
  CHECK(gt::read_web_source(source, l.source));
  return l;
}

}  // namespace

namespace {

// Each recording a listing holds as one line: path, size, address and the key's first letters.
std::string summary(const gt::WebIndex& l) {
  std::string out;
  for (const gt::WebRecording& r : l.recordings)
    out += r.path + " " + std::to_string(r.bytes) + " " + r.url + " " + r.key.substr(0, 8) +
           (r.checked ? " checked" : "") + "\n";
  for (const gt::IndexedBundle& b : l.bundles)
    out += "bundle " + b.path + " " + std::to_string(b.bytes) + (b.zip ? " zip" : "") + "\n";
  return out;
}

}  // namespace

TEST(an_item_lists_its_files_within_the_kept_path) {
  gt::WebIndex l = listing_of("archive:cup/Finals");
  const std::string json = R"({"metadata":{"title":"The cup"},"files":[
    {"name":"finals/a.mvd","size":"1200"},{"name":"Finals/b.MVD"},{"name":"other/c.mvd"},
    {"name":"finals/d.txt","size":"5"},{"name":"finals/e.zip","size":"900"}]})";
  std::string why;
  CHECK(gt::parse_archive_item(l, kinds(), json, why));
  CHECK(l.title == "The cup");
  const std::string a_key = gt::stable_id("archive:cup/Finals", "finals/a.mvd").substr(0, 8);
  const std::string b_key = gt::stable_id("archive:cup/Finals", "Finals/b.MVD").substr(0, 8);
  CHECK(summary(l) == "finals/a.mvd 1200 https://archive.org/download/cup/finals/a.mvd " + a_key +
                          "\nFinals/b.MVD 0 https://archive.org/download/cup/Finals/b.MVD " +
                          b_key + "\nbundle finals/e.zip 900 zip\n");
}

TEST(an_item_that_does_not_read_says_why) {
  const std::pair<const char*, const char*> cases[] = {
      {R"({"files":[]})", "the item has no files"},
      {"{", "the item's metadata does not read:"},
  };
  for (const auto& [json, start] : cases) {
    gt::WebIndex l = listing_of("archive:cup");
    std::string why;
    CHECK(!gt::parse_archive_item(l, kinds(), json, why));
    CHECK(why.starts_with(start));
  }
}

TEST(a_tree_lists_its_blobs) {
  gt::WebIndex l = listing_of("github:me/d");
  std::string why;
  CHECK(gt::parse_git_tree(l, kinds(), R"({"truncated":true,"tree":[{"path":"x","type":"tree"},
    {"path":"x/a.mvd","type":"blob","size":77},{"path":"x/p.toy","type":"blob","size":-3}]})",
                           why));
  CHECK(l.feed.cut_short && l.title == "me/d" && l.recordings.size() == 1 &&
        l.recordings[0].bytes == 77);
  CHECK(l.bundles.empty());  // the toy pack's size reads as 0, so it is skipped
}

TEST(a_hub_page_names_each_demo_by_server_and_time) {
  const std::string hash(64, 'a');
  std::string json = R"({"pages":3,"demos":[)";
  json += R"({"sha256":"HASH","kind":"demo","file":"/d/aaa/x.ged","server":"a/b",)";
  json += R"("start":1700000000,"mode":"duel","map":"dm/2","size":4096},)";
  json += R"({"sha256":"HASH","kind":"run","file":"/r/x"},)";
  json += R"({"sha256":"short","kind":"demo","file":"/d"}]})";
  for (size_t at = json.find("HASH"); at != std::string::npos; at = json.find("HASH"))
    json.replace(at, 4, hash);
  gt::WebIndex l = listing_of("hub:hub.example.org");
  std::string why;
  CHECK(gt::parse_hub_page(l, json, why));
  CHECK(l.feed.of == 3);
  CHECK(l.title == "hub.example.org's demos");
  CHECK(summary(l) ==
        "a-b/2023-11-14 2213 duel dm-2.ged 4096 http://hub.example.org/d/aaa/x.ged "
        "aaaaaaaa checked\n");
  CHECK(l.recordings.size() == 1 && l.recordings[0].key == hash);
}

// Numbers no page or clock has are held to what the listing can count.
TEST(a_hub_page_of_impossible_numbers_reads) {
  gt::WebIndex l = listing_of("hub:hub.example.org");
  std::string why;
  const std::string json = R"({"pages":1e300,"demos":[{"sha256":")" + std::string(64, 'a') +
                           R"(","kind":"demo","file":"/d","start":1e300,"size":1e300}]})";
  CHECK(gt::parse_hub_page(l, json, why));
  CHECK(l.feed.of == 1000000);
  CHECK(l.recordings.size() == 1 && l.recordings[0].bytes == uint64_t{1} << 53);
}

TEST(a_hub_page_with_no_demos_is_refused) {
  gt::WebIndex l = listing_of("hub:hub.example.org");
  std::string why;
  CHECK(!gt::parse_hub_page(l, R"({"demos":[]})", why));
  CHECK(why.find("hub") != std::string::npos);
}

// A stored zip holding two recordings and a note, its end record read off it.
struct ZipFixture {
  std::vector<uint8_t> bytes = ge::vfs::write_stored_zip({{"two.mvd", as_bytes("second!")},
                                                          {"notes.txt", as_bytes("x")},
                                                          {"m\\one.mvd", as_bytes("first")}});
  gt::ZipTail end = gt::locate_zip_end(bytes, bytes.size()).value_or(gt::ZipTail{});

  [[nodiscard]] std::span<const uint8_t> table() const {
    return std::span(bytes).subspan(end.dir_at, end.dir_bytes);
  }
};

TEST(a_zip_end_record_names_its_member_table) {
  const ZipFixture z;
  CHECK(z.end.count == 3);
  CHECK(z.end.dir_at + z.end.dir_bytes <= z.bytes.size());
  CHECK(!gt::locate_zip_end(z.bytes, z.end.dir_at).has_value());  // runs past a shorter file
}

TEST(a_zip_listing_gives_recordings_with_their_ranges) {
  const ZipFixture z;
  gt::WebIndex l = listing_of("archive:z");
  const gt::IndexedBundle pack{
      .path = "pack.zip", .url = "u", .bytes = z.bytes.size(), .zip = true};
  std::string why;
  CHECK(gt::parse_zip_members(l, kinds(), pack, z.table(), z.end.count, why));
  CHECK(l.recordings.size() == 2);
  if (l.recordings.size() != 2) return;
  const gt::WebRecording& later = l.recordings.back();
  CHECK(later.bytes == 5 && later.path == "pack.zip/m/one.mvd");
  const gt::WebRecording& first = l.recordings.front();
  CHECK(first.to + 1 == static_cast<int64_t>(z.bytes.size()));  // the slack reaches the end
  CHECK(first.pack == gt::Carrier::zip && first.from == 0);
  const std::optional<std::vector<uint8_t>> out =
      gt::extract_recording(first, kinds(), z.bytes, why);
  CHECK(out.has_value() && as_text(*out) == "second!");
}

TEST(a_cut_member_table_is_refused_at_its_entry) {
  const ZipFixture z;
  gt::WebIndex l = listing_of("archive:z");
  const gt::IndexedBundle pack{
      .path = "pack.zip", .url = "u", .bytes = z.bytes.size(), .zip = true};
  std::string why;
  CHECK(!gt::parse_zip_members(l, kinds(), pack, z.table().first(60), z.end.count, why));
  CHECK(why == "damaged at entry 1");
}

TEST(a_crowd_of_archives_leaves_small_ones_unopened) {
  gt::RecordingKinds k = kinds();
  k.packed[0].opened_whole = true;
  gt::WebIndex l = listing_of("archive:z");
  l.options.small = 1000;
  l.options.crowd = 2;
  const std::pair<const char*, uint64_t> files[] = {
      {"a.zip", 10}, {"b.toy", 10}, {"c.zip", 5000}, {"d.toy", 0}};
  for (const auto& [name, size] : files) gt::index_add_file(l, k, name, size);
  gt::index_order_bundles(l, k);
  // Only the big zip is opened; the small toy is played whole; the small zip and the empty go.
  CHECK(l.bundles.size() == 1);
  CHECK(l.bundles.front().path == "c.zip");
  CHECK(l.recordings.size() == 1);
  const gt::WebRecording& kept = l.recordings.front();
  CHECK(kept.pack == gt::Carrier::whole && kept.path == "b.toy");
}

TEST(a_hub_is_listed_page_by_page) {
  ge::test::WebServer web;
  if (!web.open()) return;
  web.answer = [](const std::string& head) {
    const bool second = head.find("page=2") != std::string::npos;
    const std::string hash(64, second ? 'b' : 'a');
    return ge::test::http_reply(200, R"({"pages":2,"demos":[{"sha256":")" + hash +
                                         R"(","kind":"demo","file":"/f","server":"s"}]})");
  };
  gt::WebSource s;
  CHECK(gt::read_web_source("hub:" + web.url("/"), s));
  gt::WebIndex l;
  double now = 0;
  l.begin(s, {}, now);
  CHECK(web.run([&](double t) { return l.step(kinds(), t); }, now));
  CHECK(l.done && l.recordings.size() == 2 && l.recordings[1].key == std::string(64, 'b'));
  CHECK(web.asked.size() == 2 && web.asked[0].find("per=500&page=1") != std::string::npos);
  web.close();
}

TEST(archives_open_over_ranges_and_a_bad_one_is_passed_over) {
  const std::string toy = toy_pack({{"skip.txt", "no"}, {"t.mvd", "toyed"}});
  const std::string zipped = as_text(ge::vfs::write_stored_zip({{"z.mvd", as_bytes("zipped")}}));
  ge::test::WebServer web;
  if (!web.open()) return;
  const std::map<std::string, std::string> served{{"/a.zip", zipped}, {"/p.toy", toy}};
  web.answer = [&](const std::string& head) {
    for (const auto& [where, body] : served) {
      if (head.find(where) != std::string::npos) return ge::test::serve_file(head, body);
    }
    return ge::test::http_reply(404, "");
  };
  const gt::RecordingKinds k = kinds();
  gt::WebIndex l = listing_of("archive:z");
  l.bundles.push_back(
      {.path = "p.toy", .url = web.url("/p.toy"), .bytes = toy.size(), .zip = false, .kind = 0});
  l.bundles.push_back({.path = "bad.zip", .url = web.url("/bad.zip"), .bytes = 100, .zip = true});
  l.bundles.push_back(
      {.path = "a.zip", .url = web.url("/a.zip"), .bytes = zipped.size(), .zip = true});
  l.running = true;
  double now = 0;
  CHECK(!gt::index_open_bundles(l, k, now));
  CHECK(web.run([&](double t) { return l.step(k, t); }, now));
  CHECK(l.done);
  CHECK(l.log.size() == 1 && l.log.front().starts_with("archive:z: bad.zip is passed over: 404"));
  std::vector<std::string> paths, bodies;
  for (const gt::WebRecording& d : l.recordings) {
    paths.push_back(d.path);
    gt::WebDownload f;
    f.begin(d, {}, now);
    CHECK(web.run([&](double t) { return f.step(k, t); }, now) && f.done);
    bodies.push_back(as_text(f.bytes));
  }
  CHECK((paths == std::vector<std::string>{"p.toy/t.mvd", "a.zip/z.mvd"}));
  CHECK((bodies == std::vector<std::string>{"toyed", "zipped"}));
  web.close();
}

TEST(a_long_extra_field_asks_for_the_data_again) {
  // A stored entry whose local header carries a 2000-byte extra field, past the range's slack.
  const std::string data = "the recording's bytes";
  std::vector<uint8_t> z = ge::vfs::write_stored_zip({{"x.mvd", as_bytes(data)}});
  gt::WebIndex l = listing_of("archive:z");
  const std::optional<gt::ZipTail> tail = gt::locate_zip_end(z, z.size());
  CHECK(tail.has_value());
  const gt::ZipTail end = tail.value_or(gt::ZipTail{});
  const gt::IndexedBundle a{.path = "a.zip", .url = "u", .bytes = z.size() + 2000, .zip = true};
  std::string why;
  CHECK(gt::parse_zip_members(l, kinds(), a, std::span(z).subspan(end.dir_at, end.dir_bytes), 1,
                              why));
  std::vector<uint8_t> grown(z.begin(), z.begin() + 30 + 5);
  grown[28] = 2000 & 0xff;
  grown[29] = 2000 >> 8;
  grown.insert(grown.end(), 2000, 0);
  grown.insert(grown.end(), data.begin(), data.end());
  const std::string file = as_text(grown);
  ge::test::WebServer web;
  if (!web.open()) return;
  web.answer = [&](const std::string& head) { return ge::test::serve_file(head, file); };
  gt::WebRecording d = l.recordings[0];
  d.url = web.url("/a.zip");
  gt::WebDownload f;
  double now = 0;
  f.begin(d, {}, now);
  CHECK(web.run([&](double t) { return f.step(kinds(), t); }, now));
  CHECK(f.done && as_text(f.bytes) == data && web.asked.size() == 2);
  web.close();
}

TEST(a_hub_recording_is_checked_against_its_hash) {
  ge::test::WebServer web;
  if (!web.open()) return;
  web.answer = [](const std::string&) { return ge::test::http_reply(200, "abc"); };
  gt::WebRecording d;
  d.path = "s/x.ged";
  d.url = web.url("/x.ged");
  d.checked = true;
  d.key = ge::mod::sha256_hex("abd", 3);
  gt::WebDownload f;
  double now = 0;
  f.begin(d, {}, now);
  CHECK(web.run([&](double t) { return f.step(kinds(), t); }, now));
  CHECK(!f.done && f.error == "not the one the hub listed");
  d.key = ge::mod::sha256_hex("abc", 3);
  f.begin(d, {}, now);
  CHECK(web.run([&](double t) { return f.step(kinds(), t); }, now));
  CHECK(f.done && as_text(f.bytes) == "abc");
  web.close();
}
