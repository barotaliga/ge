// engine/hub/upload.hpp: the demo master. The operator's list is read (and a bad line refused by
// its number); an upload's head is refused for no archive, a stranger's key, a forged signature,
// a stale claim, a file over the cap, too many at once and a key over its hourly or daily cap, and
// a file already kept is answered without its body; ten failed signatures make an address wait.
// The body is held to the claim's size and hash and must be a whole recording (a cut one, a
// damaged block or one with no trailer is refused); a good one is kept by its hash and logged.
//
// ge:summary Test: the demo master: allow list, head checks, caps, strikes, whole demos, the log
// ge:keywords test demo-master upload allow-list quota strikes whole-demo
// ge:skill net testing
#include "hub/upload.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "mod/sha256.hpp"
#include "replay/stream.hpp"

using namespace ge::hub;
namespace gn = ge::net;
namespace gr = ge::replay;
namespace fs = std::filesystem;

namespace {

constexpr int64_t kNow = 1796500000;

gn::SignKeys keys(uint8_t fill) {
  gn::Key seed{};
  seed.fill(fill);
  return gn::sign_keys(seed);
}

std::vector<uint8_t> demo(int salt, bool finished = true, int blocks = 3) {
  gr::StreamHeader h;
  h.game = "test_game";
  h.meta = {{"map", "tower"}, {"mode", "duel"}, {"start", std::to_string(kNow - 600)}};
  h.tracks = {{1, gr::TrackKind::meta, gr::TrackCodec::stored, "meta"}};
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  for (int b = 0; b < blocks; b++) {
    const uint8_t bytes[] = {1, 2, static_cast<uint8_t>(b), static_cast<uint8_t>(salt)};
    gr::stream_add(w, 1, int64_t{b} * 1000, bytes);
    gr::stream_end_block(w, b == 0);
  }
  if (finished) gr::stream_finish(w, {{"duration_ms", std::to_string(blocks * 1000)}});
  return out;
}

struct Rig {
  fs::path dir;
  Archive archive;
  Uploads up;
  gn::SignKeys good = keys(1);
};

Rig rig(const std::string& name, const std::string& list_extra = "") {
  Rig r;
  r.dir = fs::temp_directory_path() / ("ge-hub-upload-" + name);
  fs::remove_all(r.dir);
  std::string err;
  CHECK(archive_open(r.archive, (r.dir / "archive").string(), err));
  std::ofstream(r.dir / "servers.txt") << "# the community's servers\n"
                                       << gn::key_to_hex(r.good.pub) << " night-arena 3 1\n"
                                       << list_extra;
  CHECK(load_upload_servers((r.dir / "servers.txt").string(), r.up, err));
  r.up.log_path = (r.dir / "uploads.log").string();
  return r;
}

std::string value(const std::string& headers, const std::string& name) {
  const size_t at = headers.find(name + ": ");
  const size_t from = at + name.size() + 2;
  return headers.substr(from, headers.find("\r\n", from) - from);
}

// The head of an upload of `bytes` signed by `k` at `when`.
UploadVerdict head(Rig& r, const std::vector<uint8_t>& bytes, const gn::SignKeys& k,
                   int64_t when = kNow, const std::string& from = "198.51.100.7") {
  gn::UploadClaim c{k.pub, when, static_cast<int64_t>(bytes.size()),
                    ge::mod::sha256_hex(bytes.data(), bytes.size())};
  const std::string h = gn::upload_headers(c, k);
  return upload_head(r.up, &r.archive, value(h, "X-Ge-Server"), value(h, "X-Ge-Claim"),
                     value(h, "X-Ge-Signature"), from, kNow);
}

}  // namespace

TEST(the_operators_list_is_read_and_a_bad_line_named) {
  Rig r = rig("list");
  CHECK(r.up.servers.size() == 1 && r.up.servers[0].name == "night-arena");
  CHECK(r.up.servers[0].per_hour == 3 && r.up.servers[0].mb_per_day == 1);
  std::ofstream(r.dir / "bad.txt") << gn::key_to_hex(r.good.pub) << " a\nnot-a-key b\n";
  std::string err;
  CHECK(!load_upload_servers((r.dir / "bad.txt").string(), r.up, err));
  CHECK(err.find("bad.txt:2") != std::string::npos);
  CHECK(r.up.servers.size() == 1);  // a bad file leaves the list it had
  CHECK(!load_upload_servers((r.dir / "none.txt").string(), r.up, err));
}

TEST(a_good_upload_is_kept_by_its_hash_and_logged) {
  Rig r = rig("good");
  const std::vector<uint8_t> d = demo(1);
  const UploadVerdict h = head(r, d, r.good);
  CHECK(h.code == 0 && h.counted && h.name == "night-arena" && r.up.open == 1);
  const UploadVerdict v = upload_body(r.up, r.archive, h, d, "198.51.100.7", kNow);
  CHECK(v.code == 201 && r.up.open == 0 && r.up.stats.kept == 1);
  CHECK(archive_find(r.archive, h.claim.sha) != nullptr);
  CHECK(fs::exists(fs::path(r.archive.dir) / archive_path(h.claim.sha)));
  // Sent again: answered from the head, its body never read.
  const UploadVerdict again = head(r, d, r.good);
  CHECK(again.code == 200 && !again.counted && r.up.stats.duplicates == 1);
  std::ifstream log(r.up.log_path);
  const std::string text((std::istreambuf_iterator<char>(log)), std::istreambuf_iterator<char>());
  CHECK(text.find("night-arena\t198.51.100.7\t" + h.claim.sha) != std::string::npos);
  CHECK(text.find("\t201\tkept") != std::string::npos);
  CHECK(upload_response(v).rfind("HTTP/1.1 201 Created", 0) == 0);
}

TEST(the_head_refuses_strangers_forgeries_stale_claims_and_large_files) {
  Rig r = rig("head");
  const std::vector<uint8_t> d = demo(2);
  CHECK(head(r, d, keys(9)).code == 403);  // not on the list
  {  // a signature by another key over the listed server's claim
    gn::UploadClaim c{r.good.pub, kNow, static_cast<int64_t>(d.size()),
                      ge::mod::sha256_hex(d.data(), d.size())};
    const std::string forged = gn::upload_headers(c, keys(9));
    const UploadVerdict v =
        upload_head(r.up, &r.archive, value(forged, "X-Ge-Server"), value(forged, "X-Ge-Claim"),
                    value(forged, "X-Ge-Signature"), "198.51.100.8", kNow);
    CHECK(v.code == 403 && v.what.find("signature") != std::string::npos);
  }
  CHECK(head(r, d, r.good, kNow - 3600).code == 400);  // a claim an hour old: a replay
  CHECK(head(r, d, r.good, kNow + 3600).code == 400);
  r.up.config.max_bytes = 10;
  const UploadVerdict big = head(r, d, r.good);
  CHECK(big.code == 413 && big.what.find("most 10") != std::string::npos);
  CHECK(upload_head(r.up, nullptr, "", "", "", "x", kNow).code == 503);  // no archive
  CHECK(upload_head(r.up, &r.archive, "", "", "", "x", kNow).code == 400);
  CHECK(r.up.open == 0 && r.archive.rows.empty());
}

TEST(caps_an_hour_a_day_and_at_once) {
  Rig r = rig("caps", gn::key_to_hex(keys(2).pub) + " big-server 100 1000\n");
  // Three an hour for night-arena.
  for (int i = 0; i < 3; i++) {
    const UploadVerdict h = head(r, demo(10 + i), r.good);
    CHECK(h.code == 0);
    upload_release(r.up, h, "198.51.100.7");
  }
  const UploadVerdict over = head(r, demo(20), r.good);
  CHECK(over.code == 429 && over.retry_s > 0 && over.retry_s <= 3600);
  CHECK(upload_response(over).find("Retry-After: ") != std::string::npos);
  // Bytes a day: 1 MB for night-arena's next hour is spent by one large claim.
  Rig day = rig("day");
  day.up.config.max_bytes = int64_t{4} << 20;
  std::vector<uint8_t> large = demo(30);
  large.resize(1500000);  // the head reads the claim's size alone
  CHECK(head(day, large, day.good).code == 429);
  // At once: two from one address, then a third waits.
  const gn::SignKeys big = keys(2);
  const UploadVerdict a = head(r, demo(40), big);
  const UploadVerdict b = head(r, demo(41), big);
  const UploadVerdict c = head(r, demo(42), big);
  CHECK(a.code == 0 && b.code == 0 && c.code == 503 && c.retry_s == 30);
  CHECK(head(r, demo(43), big, kNow, "203.0.113.9").code == 0);  // another address goes on
  upload_release(r.up, a, "198.51.100.7");
  CHECK(head(r, demo(44), big).code == 0);
}

TEST(failed_signatures_make_an_address_wait) {
  Rig r = rig("strikes");
  const std::vector<uint8_t> d = demo(3);
  for (int i = 0; i < 10; i++) CHECK(head(r, d, keys(9), kNow, "192.0.2.66").code == 403);
  const UploadVerdict v = head(r, d, r.good, kNow, "192.0.2.66");  // even a good one now
  CHECK(v.code == 429 && v.retry_s > 0);
  CHECK(head(r, d, r.good, kNow, "192.0.2.67").code == 0);  // others are not held
}

TEST(only_whole_recordings_are_kept) {
  Rig r = rig("whole");
  std::string err;
  CHECK(upload_whole(demo(4), err));
  CHECK(!upload_whole(demo(4, false), err) && err.find("not finished") != std::string::npos);
  std::vector<uint8_t> cut = demo(5);
  cut.resize(cut.size() / 2);
  CHECK(!upload_whole(cut, err));
  std::vector<uint8_t> damaged = demo(6);
  gr::StreamReader rd;
  CHECK(gr::read_stream_header(damaged, rd, err));
  damaged[rd.at + 8] ^= 0x5a;  // inside the first block: its sum fails
  CHECK(!upload_whole(damaged, err) && err.find("block 0") != std::string::npos);
  const std::vector<uint8_t> junk(200, 'x');
  CHECK(!upload_whole(junk, err));

  const std::vector<uint8_t> d = demo(7);
  UploadVerdict h = head(r, d, r.good);
  std::vector<uint8_t> other = demo(8);
  other.resize(d.size(), 0);
  CHECK(upload_body(r.up, r.archive, h, other, "198.51.100.7", kNow).code == 400);  // not its hash
  h = head(r, d, r.good);
  CHECK(upload_body(r.up, r.archive, h, std::span(d).first(d.size() - 1), "198.51.100.7", kNow)
            .code == 400);
  const std::vector<uint8_t> unfinished = demo(9, false);
  h = head(r, unfinished, r.good);
  const UploadVerdict v = upload_body(r.up, r.archive, h, unfinished, "198.51.100.7", kNow);
  CHECK(v.code == 422 && r.archive.rows.empty() && r.up.open == 0);
}
