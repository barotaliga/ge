// Tests: a TV demo source (games/shooters_edge/client/tv/tv_demo_source.hpp). Its addresses read in
// every form and the wrong ones refused; an item's metadata and a repository's tree read into
// recordings and archives; a crowd of small archives taken whole; and, against a web server on
// the loopback holding an item of a loose recording, a Dzip and a zip, the whole listing done by
// ranges (each archive's head and directory), every recording fetched as its own range and
// unpacked to its bytes, the playlists made by folder, and the node's hold fetching a recording a
// viewer asks for into its cache, then reading it from the cache with the server gone.
//
// ge:summary Tests: a TV demo source: addresses, metadata, trees, ranged archives, fetch, cache
// ge:keywords test tv demo-source archive-org github dzip zip range playlist cache source_hold
// ge:skill net replay testing
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "check.hpp"
#include "net/address.hpp"
#include "net/file_server.hpp"
#include "shooters_edge/client/tv/tv_demo_source.hpp"
#include "shooters_edge/client/tv/tv_playlist_host.hpp"
#include "shooters_edge/games/q1/client/q1_demo_dzip.hpp"
#include "temp_dir.hpp"
#include "tv/node.hpp"
#include "tv_web_server.hpp"
#include "vfs/zip.hpp"

namespace cl = shooters_edge::client;
namespace gn = ge::net;

namespace {

std::vector<uint8_t> pattern(size_t n, uint32_t seed) {
  std::vector<uint8_t> b(n);
  for (uint8_t& v : b) {
    seed = seed * 1103515245u + 12345u;
    v = static_cast<uint8_t>(seed >> 24);
  }
  return b;
}

// An item on a web server of our own: a loose recording, a Dzip of two and a zip of two.
struct Item {
  gn::FileServer server;
  std::vector<uint8_t> loose = pattern(5000, 1), a = pattern(70000, 2), b = pattern(300, 3);
  std::vector<uint8_t> c = pattern(9000, 4), d = pattern(1200, 5);
  std::string long_name = "long/" + std::string(1100, 'x') + ".dem";
  std::vector<uint8_t> dz, zip, metadata;

  Item() {
    const std::vector<uint8_t> readme = pattern(100, 6);
    dz = cl::dzip_write(
        {{"runs/a.dem", 0, a, a}, {"runs/b.dem", 0, b, b}, {"notes.txt", 0, readme, readme}});
    zip = ge::vfs::write_stored_zip({{"demos/c.mvd", c}, {"readme.txt", readme}, {long_name, d}});
    metadata = metadata_json();
  }
  std::vector<uint8_t> metadata_json() const {
    const std::string j = R"({"metadata":{"title":"Test runs"},"files":[)"
                          R"({"name":"loose/x.qwd","size":")" +
                          std::to_string(loose.size()) + R"("},{"name":"pack.dz","size":")" +
                          std::to_string(dz.size()) + R"("},{"name":"maps.zip","size":")" +
                          std::to_string(zip.size()) +
                          R"("},{"name":"item_meta.xml","size":"10"}]})";
    return {j.begin(), j.end()};
  }
  bool open() {
    std::string err;
    const bool ok = gn::file_server_open(
        server, gn::loopback_v4(0), {},
        [this](const std::string& path, std::vector<uint8_t>& out) {
          if (path == "metadata/item")
            out = metadata;
          else if (path == "download/item/loose/x.qwd")
            out = loose;
          else if (path == "download/item/pack.dz")
            out = dz;
          else if (path == "download/item/maps.zip")
            out = zip;
          else
            return false;
          return true;
        },
        err);
    if (!ok) ge::test::skip("no loopback TCP socket here: " + err);
    return ok;
  }
  cl::DemoSource source() const {
    cl::DemoSource s;
    CHECK(cl::read_demo_source("archive:item", &s));
    const std::string at = "http://127.0.0.1:" + std::to_string(server.listener.local.port);
    s.files = at + "/download/item/";
    s.list = at + "/metadata/item";
    return s;
  }
};

bool list(Item& item, cl::SourceListing& l, double& now) {
  cl::source_list_start(l, item.source(), {}, now);
  for (int i = 0; i < 400000; ++i) {
    gn::file_server_step(item.server, now);
    now += 0.001;
    if (cl::source_list_step(l, now)) return l.state == cl::SourceState::done;
  }
  return false;
}

const cl::SourceRecording* find(const cl::SourceListing& l, const std::string& path) {
  for (const cl::SourceRecording& r : l.recordings)
    if (r.path == path) return &r;
  return nullptr;
}

}  // namespace

TEST(a_source_is_read_from_every_form_of_its_address) {
  cl::DemoSource s;
  CHECK(cl::read_demo_source("archive:Quake_SDA_collection", &s));
  CHECK(s.kind == cl::DemoSource::Kind::archive && s.item == "Quake_SDA_collection" &&
        s.path.empty());
  CHECK(s.list == "https://archive.org/metadata/Quake_SDA_collection");
  CHECK(s.files == "https://archive.org/download/Quake_SDA_collection/");
  CHECK(cl::read_demo_source("https://archive.org/download/Quake_SDA_collection/", &s));
  CHECK(s.item == "Quake_SDA_collection" && s.path.empty());
  CHECK(cl::read_demo_source("https://archive.org/details/some-item/finals/day1", &s));
  CHECK(s.item == "some-item" && s.path == "finals/day1" &&
        s.page == "https://archive.org/details/some-item");
  CHECK(cl::read_demo_source("github:someone/demos@v2/qw", &s));
  CHECK(s.kind == cl::DemoSource::Kind::github && s.item == "someone/demos");
  CHECK_MSG(s.files == "https://raw.githubusercontent.com/someone/demos/v2/qw/", s.files);
  CHECK_MSG(s.list.find("api.github.com/repos/someone/demos/git/trees/v2:qw/") != std::string::npos,
            s.list);
  CHECK(cl::read_demo_source("https://github.com/someone/demos/tree/main/duels", &s));
  CHECK(s.item == "someone/demos" && s.files.ends_with("/main/duels/"));
  CHECK(!cl::read_demo_source("archive:", &s));
  CHECK(!cl::read_demo_source("archive:bad item", &s));
  CHECK(!cl::read_demo_source("https://example.com/demos", &s));
  CHECK(!cl::read_demo_source("demos", &s));
  CHECK(cl::is_recording_name("RUN.DEM") && cl::is_recording_name("a/b.dm_68") &&
        !cl::is_recording_name("readme.txt") && !cl::is_recording_name("dem"));
}

TEST(a_hubs_demo_list_reads_into_one_folder_per_server) {
  cl::SourceListing l;
  CHECK(cl::read_demo_source("hub:hub.example.org:28500", &l.source));
  CHECK(l.source.kind == cl::DemoSource::Kind::hub);
  const std::string a(64, 'a');
  const std::string b(64, 'b');
  int pages = 0;
  CHECK(cl::source_read_hub(
      l,
      R"({"page":1,"pages":3,"demos":[{"sha256":")" + a +
          R"(","map":"dm2","mode":"4on4","server":"night/arena","start":1796500000,)"
          R"("size":1234,"file":"/d/aa/x.ged","kind":"demo","plays":"q1","duration_ms":600000,)"
          R"("teams":[{"name":"SR","score":231},{"name":"TST"}],)"
          R"("players":[{"name":"ada","team":"SR","score":12}]},)"
          R"({"sha256":")" +
          b + R"(","file":"/r/bb/y.inputs","kind":"run"}]})",
      pages));
  CHECK(pages == 3 && l.recordings.size() == 1);
  CHECK_MSG(l.recordings[0].path.starts_with("night-arena/2026-") &&
                l.recordings[0].path.ends_with(" 4on4 dm2.ged"),
            l.recordings[0].path);
  CHECK(l.recordings[0].key == a && l.recordings[0].check_sha && l.recordings[0].bytes == 1234);
  CHECK_MSG(l.recordings[0].url.ends_with("/d/aa/x.ged"), l.recordings[0].url);
  const auto& told = l.recordings[0].told;
  CHECK(told != nullptr && told->game == "q1" && told->map == "dm2" && told->teamplay);
  CHECK(told->teams[0].score == 231 && told->teams[1].score == ge::replay::kNoFigure);
  CHECK(told->players.size() == 1 && told->players[0].team == "SR");
  cl::SourceListing none;
  none.source = l.source;
  CHECK(!cl::source_read_hub(none, R"({"error":"no archive"})", pages) && !none.error.empty());
}

TEST(an_items_metadata_and_a_repositorys_tree_read_into_recordings_and_archives) {
  cl::SourceListing l;
  CHECK(cl::read_demo_source("archive:item/finals", &l.source));
  CHECK(cl::source_read_metadata(
      l, R"({"metadata":{"title":"Cup"},"files":[{"name":"finals/a.mvd","size":"10"},)"
         R"({"name":"finals/day2/b.qwd","size":"20"},{"name":"other/c.mvd","size":"5"},)"
         R"({"name":"finals/all.zip","size":"999"},{"name":"finals/notes.txt","size":"1"}]})"));
  CHECK(l.title == "Cup" && l.recordings.size() == 2 && l.archives.size() == 1);
  CHECK(l.recordings[0].path == "finals/a.mvd" && l.recordings[0].bytes == 10 &&
        l.recordings[0].url == "https://archive.org/download/item/finals/a.mvd");
  CHECK(l.archives[0].zip && l.archives[0].bytes == 999);
  // The key is the same every run, and another source's differs.
  cl::SourceListing again;
  again.source = l.source;
  CHECK(cl::source_read_metadata(again, R"({"files":[{"name":"finals/a.mvd","size":"10"}]})"));
  CHECK(again.recordings[0].key == l.recordings[0].key && again.title == "item");
  cl::SourceListing none;
  none.source = l.source;
  CHECK(!cl::source_read_metadata(none, R"({"metadata":{}})") && !none.error.empty());

  cl::SourceListing g;
  CHECK(cl::read_demo_source("github:someone/demos", &g.source));
  CHECK(cl::source_read_tree(
      g, R"({"tree":[{"path":"qw","type":"tree"},{"path":"qw/x 1.qwd","type":"blob","size":7},)"
         R"({"path":"q2/y.dm2","type":"blob","size":8}],"truncated":true})"));
  CHECK(g.recordings.size() == 2 && g.said.size() == 1);
  CHECK_MSG(
      g.recordings[0].url == "https://raw.githubusercontent.com/someone/demos/HEAD/qw/x%201.qwd",
      g.recordings[0].url);

  // A crowd of archives: the small Dzips taken whole as recordings, the large ones opened.
  cl::SourceListing crowd;
  crowd.source = l.source;
  crowd.source.path.clear();
  crowd.options.small_archives = 2;
  CHECK(cl::source_read_metadata(
      crowd, R"({"files":[{"name":"r1.dz","size":"100"},{"name":"r2.dz","size":"200"},)"
             R"({"name":"big.dz","size":"900000000"}]})"));
  CHECK(crowd.recordings.size() == 2 && crowd.archives.size() == 1 &&
        crowd.archives[0].path == "big.dz");
}

TEST(an_item_is_listed_by_ranges_and_each_recording_fetched_as_its_own_range) {
  Item item;
  if (!item.open()) return;
  double now = 1;
  cl::SourceListing l;
  CHECK_MSG(list(item, l, now), l.error);
  CHECK(l.title == "Test runs");
  CHECK_MSG(l.recordings.size() == 5, std::to_string(l.recordings.size()));
  // The metadata, then each archive's head (or tail) and directory: ranges, never whole.
  CHECK_MSG(
      item.server.stats.served == 1 && item.server.stats.partial == 4,
      std::to_string(item.server.stats.served) + " " + std::to_string(item.server.stats.partial));
  const cl::SourceRecording* loose = find(l, "loose/x.qwd");
  const cl::SourceRecording* a = find(l, "pack.dz/runs/a.dem");
  const cl::SourceRecording* c = find(l, "maps.zip/demos/c.mvd");
  const cl::SourceRecording* d = find(l, "maps.zip/" + item.long_name);
  CHECK(loose && a && find(l, "pack.dz/runs/b.dem") && c && d);
  if (!loose || !a || !c || !d) return;
  CHECK(a->pack == cl::SourceRecording::Pack::game && a->from > 0 && a->to >= a->from);
  CHECK(c->pack == cl::SourceRecording::Pack::zip && c->bytes == item.c.size());
  for (const auto& [r, want] : {std::pair{loose, &item.loose}, std::pair{a, &item.a},
                                std::pair{c, &item.c}, std::pair{d, &item.d}}) {
    cl::SourceFetch f;
    cl::source_fetch_start(f, *r, {}, now);
    bool over = false;
    for (int i = 0; i < 400000 && !over; ++i) {
      gn::file_server_step(item.server, now);
      now += 0.001;
      over = cl::source_fetch_step(f, now);
    }
    CHECK_MSG(f.state == cl::SourceState::done, r->path + ": " + f.error);
    CHECK_MSG(f.bytes == *want, r->path);
  }
  // A recording whose bytes do not match the archive's checksum is refused.
  cl::SourceRecording bad = *c;
  bad.check ^= 1;
  std::vector<uint8_t> out;
  std::string error;
  CHECK(!cl::source_unpack(bad, item.zip, 0, out, error) && !error.empty());

  // The playlists: one a folder, titled by its last part, described by the item and the path.
  std::vector<std::string> taken;
  const std::vector<ge::tv::NamedPlaylist> lists = cl::source_playlists(l, taken);
  CHECK_MSG(lists.size() == 4, std::to_string(lists.size()));
  bool runs = false;
  for (const ge::tv::NamedPlaylist& p : lists) {
    if (p.title != "runs") continue;
    runs = true;
    CHECK(p.list.entries.size() == 2 && p.description == "Test runs: pack.dz/runs");
    CHECK(taken.size() == lists.size());
  }
  CHECK(runs);
}

TEST(a_recording_a_viewer_asks_for_is_fetched_into_the_cache_and_read_from_it_later) {
  const std::filesystem::path cache =
      std::filesystem::temp_directory_path() / "ge_tv_demo_source_test_cache";
  ge::test::clear_dir(cache);
  std::string key;
  std::vector<uint8_t> want;
  {
    Item item;
    if (!item.open()) return;
    double now = 1;
    cl::SourceListing l;
    CHECK_MSG(list(item, l, now), l.error);
    const cl::SourceRecording* a = find(l, "pack.dz/runs/a.dem");
    CHECK(a != nullptr);
    if (a == nullptr) return;
    key = a->key;
    want = item.a;
    cl::SourceHold h;
    h.cache = cache.string();
    ge::tv::Node node;
    std::vector<std::string> log;
    std::string error;
    CHECK_MSG(cl::source_hold_add(h, node, l, log, error), error);
    CHECK(node.shelf.size() == 4 && node.remote.count(key) == 1);
    node.wanted = {key, std::string(64, '0')};  // a recording and a key no source offers
    bool held = false;
    for (int i = 0; i < 400000 && !held; ++i) {
      gn::file_server_step(item.server, now);
      now += 0.001;
      cl::source_hold_step(h, node, now, log);
      for (const ge::tv::LibraryFile& f : node.library) held = held || f.sha256 == key;
    }
    CHECK(held && h.fetched == 1 && node.unfetched.count(std::string(64, '0')) == 1);
    std::ifstream in(cache / key, std::ios::binary);
    const std::vector<uint8_t> kept((std::istreambuf_iterator<char>(in)),
                                    std::istreambuf_iterator<char>());
    CHECK(kept == want);
  }
  // The server gone, the next run's node reads it from the cache.
  cl::SourceListing l;
  cl::SourceRecording r;
  r.path = "pack.dz/runs/a.dem";
  r.url = "http://127.0.0.1:1/gone";
  r.key = key;
  l.source.named = "archive:item";
  l.title = "Test runs";
  l.recordings.push_back(r);
  cl::SourceHold h;
  h.cache = cache.string();
  ge::tv::Node node;
  std::vector<std::string> log;
  std::string error;
  CHECK_MSG(cl::source_hold_add(h, node, l, log, error), error);
  node.wanted = {key};
  cl::source_hold_step(h, node, 1, log);
  CHECK(node.library.size() == 1 && node.library[0].sha256 == key && h.fetched == 0);
  ge::test::clear_dir(cache);
}

namespace {

// A hub's demo list: `per_server[i]` demos from server i, each its own hash.
std::string hub_json(const std::vector<std::pair<std::string, int>>& per_server) {
  std::string demos;
  for (const auto& [server, n] : per_server) {
    for (int i = 0; i < n; i++) {
      char sha[65];
      std::snprintf(sha, sizeof sha, "%016x%048d",
                    static_cast<unsigned>(std::hash<std::string>{}(server)), i);
      if (!demos.empty()) demos += ",";
      demos += R"({"sha256":")" + std::string(sha) + R"(","map":"dm)" + std::to_string(i) +
               R"(","mode":"duel","server":")" + server + R"(","start":)" +
               std::to_string(1796500000 + i * 600) + R"(,"size":100,"file":"/d/)" +
               std::string(sha) + R"(.ged","kind":"demo"})";
    }
  }
  return R"({"page":1,"pages":1,"demos":[)" + demos + "]}";
}

}  // namespace

TEST(a_source_listed_again_renews_its_playlists_in_place) {
  const std::filesystem::path cache =
      std::filesystem::temp_directory_path() / "ge-tv-source-refresh";
  std::filesystem::remove_all(cache);
  cl::SourceHold h;
  h.cache = cache.string();
  ge::tv::Node node;
  ge::tv::NamedPlaylist finals;  // a playlist file's, kept first
  finals.id = "finals";
  finals.title = "Finals";
  node.shelf.push_back(finals);
  std::vector<std::string> log;
  std::string error;
  int pages = 0;
  const auto listed = [&](const std::vector<std::pair<std::string, int>>& servers) {
    cl::SourceListing l;
    CHECK(cl::read_demo_source("hub:hub.example.org", &l.source));
    CHECK(cl::source_read_hub(l, hub_json(servers), pages));
    CHECK_MSG(cl::source_hold_add(h, node, l, log, error), error);
  };
  listed({{"alpha", 2}, {"bravo", 1}});
  CHECK(node.shelf.size() == 3 && h.added == 3);
  const std::string alpha = node.shelf[1].id;
  CHECK(node.shelf[1].list.entries.size() == 2);
  // Again: one more from alpha, a new server; alpha's list renewed where it stands.
  log.clear();
  listed({{"alpha", 3}, {"bravo", 1}, {"charlie", 1}});
  CHECK(h.added == 2 && node.shelf.size() == 4);
  CHECK(node.shelf[1].id == alpha && node.shelf[1].list.entries.size() == 3);
  CHECK(node.shelf[0].id == "finals");
  bool renewed = false;
  for (const std::string& line : log)
    renewed = renewed || line.find("(renewed)") != std::string::npos;
  CHECK(renewed);
  // Nothing new: nothing said, nothing changed.
  log.clear();
  listed({{"alpha", 3}, {"bravo", 1}, {"charlie", 1}});
  CHECK(h.added == 0 && log.empty() && node.shelf.size() == 4);
  // A server gone from the hub: its playlist stays (a viewer may be watching it).
  listed({{"alpha", 3}, {"charlie", 1}});
  CHECK(node.shelf.size() == 4);
  // A long list's entries go by the hash of the entries, so a longer one is a new file.
  const int many = static_cast<int>(ge::tv::kShelfInline) + 2;
  listed({{"alpha", many}});
  const std::string first_key = node.shelf[1].entries_key;
  listed({{"alpha", many + 1}});
  CHECK(!first_key.empty() && node.shelf[1].entries_key != first_key);
  CHECK(std::filesystem::exists(cache / (node.shelf[1].entries_key + ".list")));
  std::filesystem::remove_all(cache);
}

TEST(a_hub_with_no_recording_yet_is_waited_for_when_it_is_listed_again) {
  ge::test::WebServer w;
  if (!w.open()) return;
  std::atomic<bool> played = false, over = false;
  w.answer = [&](const std::string&) {
    return ge::test::http_reply(200, played ? hub_json({{"dm6", 2}}) : hub_json({}));
  };
  std::thread web([&] {
    while (!over) {
      w.serve();
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  });
  const std::vector<std::string> sources{"hub:127.0.0.1:" + std::to_string(w.listener.local.port)};
  cl::PlaylistTv p;
  const std::filesystem::path cache = std::filesystem::temp_directory_path() / "ge-tv-waits";
  p.sources.cache = cache.string();
  std::string error;
  // Listed once, an empty hub gives nothing to show.
  CHECK(!cl::playlist_tv_sources(sources, p.sources, p.host.tv, p.log, error));
  CHECK(cl::playlist_tv_sources(sources, p.sources, p.host.tv, p.log, error, &p.watching));
  CHECK(p.watching.size() == 1 && p.host.tv.shelf.empty());
  played = true;
  p.config.source_refresh_s = 1;
  double now_s = 1;
  for (int i = 0; i < 5000 && p.host.tv.shelf.empty(); i++, now_s += 0.01) {
    cl::playlist_tv_refresh(p, now_s);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  over = true;
  web.join();
  w.close();
  CHECK_MSG(p.host.tv.shelf.size() == 1, p.log.empty() ? "" : p.log.back());
  CHECK(p.host.tv.remote.size() == 2);
}
