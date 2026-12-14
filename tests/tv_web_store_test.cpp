// A TV node's demo sources held (engine/tv/web_store.hpp): a listing put on the shelf, renewed and
// never taken away, a long playlist kept as a file, and recordings viewers want held from the
// cache, fetched over loopback, or refused.
//
// ge:summary Tests: a TV node's demo sources held: shelf playlists, renewals, cache, fetches
// ge:keywords test tv demo source hold shelf cache fetch remote unfetched loopback
// ge:skill net testing
// ge:test tests/tv_web_store_test.cpp
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "temp_dir.hpp"
#include "tv/web_store.hpp"
#include "tv_web_server.hpp"

namespace gt = ge::tv;
namespace fs = std::filesystem;

namespace {

fs::path scratch(const char* name) {
  const fs::path dir = fs::temp_directory_path() / name;
  ge::test::clear_dir(dir);
  return dir;
}

gt::WebIndex listing(int top, int in_folder, const std::string& url = "u") {
  gt::WebIndex l;
  CHECK(gt::read_web_source("archive:Cup", l.source));
  l.title = "Cup";
  for (int i = 0; i < top + in_folder; ++i) {
    gt::WebRecording d;
    d.path = (i < top ? "" : "f/") + std::to_string(i) + ".mvd";
    d.url = url;
    d.bytes = 3;
    d.key = gt::stable_id(l.source.name, d.path);
    l.recordings.push_back(d);
  }
  return l;
}

}  // namespace

TEST(a_listing_goes_on_the_shelf_and_is_renewed_never_taken_away) {
  gt::WebStore h;
  h.cache = scratch("ge_tv_hold_shelf").string();
  gt::Node node;
  gt::NamedPlaylist theirs;
  theirs.id = "cup-all";
  node.shelf.push_back(theirs);
  std::vector<std::string> said;
  const gt::Say say = [&](const std::string& s) { said.push_back(s); };
  std::string error;
  CHECK(h.add_index(node, listing(1, 2), say, error));
  CHECK(node.shelf.size() == 3 && node.shelf[1].id == "cup-all-2" && node.shelf[2].id == "cup-f");
  CHECK(h.added == 3 && node.remote.size() == 3 && h.owns["archive:Cup"].size() == 2);
  CHECK(said.back() == "playlist cup-f: f, 2 recordings from archive:Cup");
  said.clear();
  CHECK(h.add_index(node, listing(1, 2), say, error) && said.empty() && h.added == 0);
  CHECK(h.add_index(node, listing(1, 3), say, error));
  CHECK(said.size() == 1 && said[0].ends_with("(renewed)") && node.shelf.size() == 3);
  CHECK(node.shelf[2].list.entries.size() == 3 && h.added == 1);
  CHECK(h.add_index(node, listing(1, 0), say, error) && node.shelf.size() == 3);
}

TEST(a_long_playlist_is_kept_as_a_file_named_by_its_entries) {
  gt::WebStore h;
  h.cache = scratch("ge_tv_hold_long").string();
  gt::Node node;
  std::string error;
  CHECK(h.add_index(node, listing(0, static_cast<int>(gt::kShelfInline) + 1), {}, error));
  const gt::NamedPlaylist& p = node.shelf.at(0);
  CHECK(p.entries_key.size() == 64 && p.count == gt::kShelfInline + 1);
  CHECK(node.library.size() == 1 && !node.library[0].listed &&
        node.library[0].name == "cup-f.list");
  CHECK(fs::is_regular_file(node.library[0].path));
  gt::Playlist back;
  std::ifstream in(node.library[0].path, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
  CHECK(gt::playlist_entries_read(bytes, back) && back.entries.size() == p.count);
}

TEST(wanted_recordings_come_from_the_cache_the_web_or_not_at_all) {
  ge::test::WebServer web;
  if (!web.open()) return;
  web.answer = [](const std::string& head) {
    if (head.find("/gone") != std::string::npos) return ge::test::http_reply(404, "");
    return ge::test::http_reply(200, "rec");
  };
  gt::WebStore h;
  h.cache = scratch("ge_tv_hold_serve").string();
  gt::Node node;
  std::string error;
  gt::WebIndex l = listing(3, 0, web.url("/r.mvd"));
  l.recordings[2].url = web.url("/gone");
  CHECK(h.add_index(node, l, {}, error));
  {
    std::ofstream cached(fs::path(h.cache) / l.recordings[0].key, std::ios::binary);
    cached << "old";
  }
  std::vector<std::string> said;
  const gt::Say say = [&](const std::string& s) { said.push_back(s); };
  node.wanted = {l.recordings[0].key, l.recordings[1].key, l.recordings[2].key, "nobody"};
  double now = 0;
  h.serve(node, now, say);
  CHECK(node.library.size() == 1 && node.unfetched.count("nobody") == 1 && node.wanted.empty());
  CHECK(h.running.size() == 2);
  CHECK(web.run(
      [&](double t) {
        h.serve(node, t, say);
        return h.running.empty();
      },
      now));
  CHECK(h.tally.kept == 1 && h.tally.lost == 1 && h.tally.kept_bytes == 3 &&
        node.library.size() == 2);
  CHECK(node.unfetched.count(l.recordings[2].key) == 1);
  CHECK(fs::is_regular_file(fs::path(h.cache) / l.recordings[1].key));
  CHECK(said.size() == 2);
  web.close();
}
