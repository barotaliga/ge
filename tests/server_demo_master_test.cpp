// engine/server/demo_master.hpp with the hub's side (hub/http.hpp, hub/upload.hpp) on loopback:
// sv_demo_master's forms read as an upload URL; a server's finished recording copied into its
// outbox is sent, signed with the key made in its game folder, and kept in the hub's archive; an
// unfinished one is refused for good and set aside; a server the hub does not list keeps its file
// and tries again later; one the operator then lists gets it through. A sandbox with no loopback
// socket skips the exchanges.
//
// ge:summary Test: a server's recordings sent to a demo master and kept by a hub, over loopback
// ge:keywords test demo-master sv_demo_master outbox upload loopback hub archive retry
// ge:skill net testing
#include "server/demo_master.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/http.hpp"
#include "replay/stream.hpp"

using namespace ge::server;
namespace gh = ge::hub;
namespace gn = ge::net;
namespace gr = ge::replay;
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> demo(int salt, bool finished) {
  gr::StreamHeader h;
  h.game = "test_game";
  h.meta = {{"map", "tower"}, {"mode", "duel"}};
  h.tracks = {{1, gr::TrackKind::meta, gr::TrackCodec::stored, "meta"}};
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  const uint8_t bytes[] = {4, 5, static_cast<uint8_t>(salt)};
  gr::stream_add(w, 1, 0, bytes);
  gr::stream_end_block(w, true);
  if (finished) gr::stream_finish(w, {{"duration_ms", "1000"}});
  return out;
}

fs::path write(const fs::path& p, const std::vector<uint8_t>& bytes) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  return p;
}

struct Hub {
  gh::HttpServer http;
  gh::Archive archive;
  gh::Uploads uploads;
  gh::HubSpec spec;
  gh::Poller poller;
};

// Steps the hub and the sender until the sender has an answer (or `frames` pass).
void exchange(Hub& h, DemoMaster& m, double& now_s, std::vector<std::string>& lines,
              int frames = 20000) {
  for (int i = 0; i < frames; i++) {
    now_s += 0.001;
    demo_master_update(m, now_s, 1796500000, lines);
    h.http.unix_s = 1796500000;
    gh::http_update(h.http, h.poller, h.spec, static_cast<int64_t>(now_s * 1e6));
    if (!m.sending && i > 0) return;
  }
}

}  // namespace

TEST(the_setting_reads_as_an_upload_url) {
  CHECK(demo_master_url("") == "");
  CHECK(demo_master_url("hub.example.org") == "http://hub.example.org/v1/upload");
  CHECK(demo_master_url("203.0.113.7:28080/") == "http://203.0.113.7:28080/v1/upload");
  CHECK(demo_master_url("https://hub.example.org") == "https://hub.example.org/v1/upload");
  CHECK(demo_master_url("https://hub.example.org/demos/in") == "https://hub.example.org/demos/in");
  CHECK(demo_master_url("ftp://nope") == "");
}

TEST(a_finished_recording_reaches_the_hubs_archive) {
  const fs::path root = fs::temp_directory_path() / "ge-server-demo-master";
  fs::remove_all(root);
  Hub h;
  std::string err;
  if (!gh::http_open(h.http, gn::loopback_v4(0), err)) {
    ge::test::skip("no loopback TCP socket here: " + err);
    return;
  }
  CHECK(gh::archive_open(h.archive, (root / "archive").string(), err));
  h.http.archive = &h.archive;
  h.http.store = &h.archive;
  h.http.uploads = &h.uploads;
  h.uploads.log_path = (root / "uploads.log").string();
  h.spec.game = "Test";

  // The server: its key made in its game folder when the setting is taken.
  const fs::path game = root / "server" / "base";
  DemoMaster m;
  std::vector<std::string> lines;
  demo_master_set(m, gn::to_string(h.http.listener.local), game, lines);
  CHECK(m.on && fs::exists(game / "server.key"));
  CHECK(!lines.empty() && lines.back().find(gn::key_to_hex(m.keys.pub)) != std::string::npos);

  // Not on the hub's list yet: refused at the head, the file kept to try later.
  const std::vector<uint8_t> good = demo(1, true);
  CHECK(demo_master_add(m, write(game / "demos" / "tower-1.ged", good), lines));
  CHECK(demo_master_waiting(m).size() == 1);
  double now_s = 1000;
  h.uploads.servers.push_back({gn::sign_keys(gn::Key{}).pub, "someone-else", 60, 4096});
  exchange(h, m, now_s, lines);
  CHECK(m.fetch.status == 403 && demo_master_waiting(m).size() == 1);
  CHECK(m.next_try_s >= now_s + kRetryFirstS - 1);

  // Listed: it goes through on the next try.
  h.uploads.servers.push_back({m.keys.pub, "night-arena", 60, 4096});
  m.next_try_s = 0;
  exchange(h, m, now_s, lines);
  CHECK(m.fetch.status == 201 && m.sent == 1 && demo_master_waiting(m).empty());
  CHECK(h.archive.rows.size() == 1 && h.uploads.stats.kept == 1);
  CHECK(lines.back().find("kept") != std::string::npos);

  // An unfinished recording: refused for good, set aside.
  CHECK(demo_master_add(m, write(game / "demos" / "cut.ged", demo(2, false)), lines));
  exchange(h, m, now_s, lines);
  CHECK(m.fetch.status == 422 && m.refused == 1 && demo_master_waiting(m).empty());
  CHECK(!fs::is_empty(m.outbox / "refused"));
  CHECK(h.archive.rows.size() == 1 && h.uploads.open == 0);

  // The same recording again: already kept.
  CHECK(demo_master_add(m, game / "demos" / "tower-1.ged", lines));
  exchange(h, m, now_s, lines);
  CHECK(m.fetch.status == 200 && demo_master_waiting(m).empty());
  gh::http_close(h.http);
}

namespace {

struct FakeGame {
  std::vector<std::string> closed;  // the files the game closed, oldest first
};

bool fake_done(void* game, std::string& path) {
  auto& g = *static_cast<FakeGame*>(game);
  if (g.closed.empty()) return false;
  path = g.closed.front();
  g.closed.erase(g.closed.begin());
  return true;
}

}  // namespace

// The server hands the setting over every frame: one it cannot use is told once.
TEST(a_setting_that_is_no_address_is_told_once) {
  const fs::path root = fs::temp_directory_path() / "ge_demo_master_told_once";
  DemoMaster m;
  std::vector<std::string> lines;
  for (int frame = 0; frame < 5; frame++) demo_master_set(m, "http://", root, lines);
  CHECK(!m.on);
  CHECK_MSG(lines.size() == 1, std::to_string(lines.size()));
  demo_master_set(m, "", root, lines);
  demo_master_set(m, "http://", root, lines);  // set again: told again
  CHECK(lines.size() == 2);
}

TEST(a_games_own_recordings_join_the_outbox) {
  const fs::path root = fs::temp_directory_path() / "ge-server-demo-master-take";
  fs::remove_all(root);
  FakeGame g;
  g.closed = {write(root / "a.ged", demo(11, true)).string(),
              write(root / "b.ged", demo(12, true)).string()};
  std::vector<std::string> lines;
  // No hub set: taken and left alone, so the game's queue empties.
  DemoMaster off;
  CHECK(demo_master_take(off, fake_done, &g, lines) == 2 && g.closed.empty());
  CHECK(demo_master_waiting(off).empty());
  // A hub set: each one in the outbox by its hash; at most `most` a call.
  DemoMaster m;
  demo_master_set(m, "203.0.113.7:28080", root / "base", lines);
  g.closed = {(root / "a.ged").string(), (root / "b.ged").string(), (root / "a.ged").string()};
  CHECK(demo_master_take(m, fake_done, &g, lines, 2) == 2 && g.closed.size() == 1);
  CHECK(demo_master_take(m, fake_done, &g, lines) == 1);
  CHECK(demo_master_waiting(m).size() == 2);  // the same file twice is one upload
  CHECK(demo_master_take(m, nullptr, &g, lines) == 0);
  CHECK(fs::exists(root / "a.ged"));  // the game's own file stays where it is
}
