// A TV node's playlist (engine/tv/playlist.hpp): the broadcast's place on the shared clock, round
// and round; the epoch laid on the wall clock; the list's text; a viewer's order, in the list's
// own and shuffled; a shared moment's words both ways; and the node's answer to a viewer who asks
// for the playlist, read back at the viewer's end.
//
// ge:summary Tests the TV playlist's clock, text, order, shared moment and wire
// ge:keywords test tv playlist clock epoch round parse shuffle order share wire
// ge:skill replay net testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "temp_dir.hpp"
#include "tv/node.hpp"
#include "tv/playlist.hpp"

namespace tv = ge::tv;

namespace {

tv::Playlist three() {
  tv::Playlist p;
  p.entries = {{"aaaaaaaaaaaaaaaa", "one.mvd", "The first", "qw", "dm2", 100, 60000},
               {"bbbbbbbbbbbbbbbb", "two.qwd", "", "qw", "dm4", 200, 30000},
               {"cccccccccccccccc", "three.dm2", "", "q2", "q2dm1", 300, 10000}};
  return p;
}

}  // namespace

TEST(the_broadcast_stands_at_one_place_for_everyone_and_goes_round) {
  tv::Playlist p = three();
  p.epoch_ms = 1000;
  CHECK(tv::playlist_round_ms(p) == 100000);
  tv::PlaylistAt at = tv::playlist_at(p, 1000);
  CHECK(at.entry == 0 && at.offset_ms == 0);
  at = tv::playlist_at(p, 1000 + 59999);
  CHECK(at.entry == 0 && at.offset_ms == 59999);
  at = tv::playlist_at(p, 1000 + 60000);
  CHECK(at.entry == 1 && at.offset_ms == 0);
  at = tv::playlist_at(p, 1000 + 95000);
  CHECK(at.entry == 2 && at.offset_ms == 5000);
  at = tv::playlist_at(p, 1000 + 100000 * 7 + 61000);  // seven rounds on
  CHECK(at.entry == 1 && at.offset_ms == 1000);
  at = tv::playlist_at(p, 0);  // before the epoch: the round before
  CHECK(at.entry == 2 && at.offset_ms == 9000);
  CHECK(tv::playlist_at(tv::Playlist{}, 5).entry == -1);
}

TEST(two_nodes_with_one_list_stand_at_the_same_place_by_the_wall_clock) {
  tv::Playlist a = three(), b = three();
  const int64_t unix_ms = 1796389200123;
  // Each node's own clock reads something else; ten seconds pass between their starts.
  a.epoch_ms = tv::playlist_epoch(a, 500, unix_ms);
  b.epoch_ms = tv::playlist_epoch(b, 90000, unix_ms + 10000);
  const tv::PlaylistAt x = tv::playlist_at(a, 500 + 10000 + 4000);
  const tv::PlaylistAt y = tv::playlist_at(b, 90000 + 4000);
  CHECK(x.entry == y.entry && x.offset_ms == y.offset_ms);
  const int64_t into = (unix_ms + 14000) % 100000;
  CHECK(x.entry == (into < 60000 ? 0 : into < 90000 ? 1 : 2));
}

TEST(the_lists_text_reads_files_titles_quotes_and_comments) {
  std::vector<tv::PlaylistLine> lines;
  std::string error;
  CHECK(
      tv::playlist_parse("# Friday\n\n  a.mvd   SA vs KOFF, the decider \r\n"
                         "\"duel on aerowalk.qwd\"\nb.dm2\tBase",
                         lines, error));
  CHECK(lines.size() == 3);
  CHECK(lines[0].file == "a.mvd" && lines[0].title == "SA vs KOFF, the decider" &&
        lines[0].line == 3);
  CHECK(lines[1].file == "duel on aerowalk.qwd" && lines[1].title.empty());
  CHECK(lines[2].file == "b.dm2" && lines[2].title == "Base");
  CHECK(!tv::playlist_parse("ok.mvd\n\"open.mvd", lines, error));
  CHECK_MSG(error.find("line 2") != std::string::npos, error);
}

TEST(a_viewers_order_is_the_lists_or_a_shuffle_that_holds_every_entry_once) {
  const std::vector<int> plain = tv::playlist_order(5, false, 9, 3);
  CHECK(plain == (std::vector<int>{0, 1, 2, 3, 4}));
  CHECK(tv::playlist_step(plain, 4, 1) == 0 && tv::playlist_step(plain, 0, -1) == 4);
  const std::vector<int> mixed = tv::playlist_order(8, true, 9, 3);
  CHECK(mixed.size() == 8 && mixed.front() == 3);
  std::vector<int> sorted = mixed;
  std::sort(sorted.begin(), sorted.end());
  CHECK(sorted == (std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7}));
  CHECK(mixed != sorted);
  CHECK(tv::playlist_order(8, true, 9, 3) == mixed);  // the same seed, the same order
  CHECK(tv::playlist_order(8, true, 10, 3) != mixed);
  // Next then previous comes back; eight nexts go round.
  CHECK(tv::playlist_step(mixed, tv::playlist_step(mixed, 3, 1), -1) == 3);
  CHECK(tv::playlist_step(mixed, 3, 8) == 3);
  CHECK(tv::playlist_step({}, 0, 1) == -1);
}

TEST(a_shared_moment_names_the_demo_and_the_second) {
  const tv::Playlist p = three();
  const std::string text = tv::share_text(p.entries[1], 83.7);
  CHECK(text == "demo=bbbbbbbbbbbb&t=83");
  std::string hash;
  double t = -1;
  CHECK(tv::share_parse("#" + text, hash, t));
  CHECK(hash == "bbbbbbbbbbbb" && t == 83);
  CHECK(tv::playlist_find(p, hash) == 1);
  CHECK(tv::share_parse("t=5&demo=cccccc", hash, t) && t == 5 && tv::playlist_find(p, hash) == 2);
  CHECK(tv::share_parse("demo=aaaaaaaa&t=soon", hash, t) && t == 0);
  CHECK(!tv::share_parse("", hash, t));
  CHECK(!tv::share_parse("demo=<script>", hash, t));
  CHECK(!tv::share_parse("t=12", hash, t));
  CHECK(tv::playlist_find(p, "dddddd") == -1 && tv::playlist_find(p, "aa") == -1);
}

TEST(a_viewer_who_asks_is_sent_the_playlist_and_where_it_stands) {
  tv::Node n;
  n.playlist = three();
  n.playlist.epoch_ms = 0;
  tv::tv_join(n, 1);
  CHECK(!tv::tv_receive(n, 1, tv::tv_playlist_ask()));  // no hello yet: off the wire
  tv::tv_join(n, 2);
  CHECK(tv::tv_receive(n, 2, tv::tv_hello("ann", false)));
  CHECK(tv::tv_receive(n, 2, tv::tv_playlist_ask()));
  std::map<int, tv::Watch> watch;
  const tv::Send send = [&](int link, std::span<const uint8_t> m) {
    return tv::watch_receive(watch[link], m);
  };
  tv::tv_update(n, 72500, send);
  const tv::Watch& w = watch[2];
  CHECK_MSG(w.error.empty(), w.error);
  CHECK(w.playlists == 1 && w.playlist.entries.size() == 3);
  CHECK(w.playlist.entries[0].title == "The first" && w.playlist.entries[0].map == "dm2");
  CHECK(w.playlist.entries[2].sha256 == "cccccccccccccccc" && w.playlist.entries[2].game == "q2" &&
        w.playlist.entries[2].bytes == 300 && w.playlist.entries[2].length_ms == 10000);
  CHECK(w.on_air.entry == 1 && w.on_air.offset_ms == 12500);
  // Asked again later, it stands further on; a node with no playlist answers an empty one.
  CHECK(tv::tv_receive(n, 2, tv::tv_playlist_ask()));
  tv::tv_update(n, 91000, send);
  CHECK(w.playlists == 2 && w.on_air.entry == 2 && w.on_air.offset_ms == 1000);
  CHECK(tv::tv_viewer_count(n) == 1);  // a playlist's viewer is watching
  tv::Node plain;
  tv::tv_join(plain, 1);
  CHECK(tv::tv_receive(plain, 1, tv::tv_hello("bo", false)));
  CHECK(tv::tv_receive(plain, 1, tv::tv_playlist_ask()));
  tv::tv_update(plain, 5, send);
  CHECK(watch[1].playlists == 1 && watch[1].playlist.entries.empty() &&
        watch[1].on_air.entry == -1);
}

TEST(a_playlist_file_has_a_head_an_id_and_a_word_in_a_link) {
  std::string title, description;
  const std::string rest = tv::playlist_head(
      "# the final\n  title:  9 vs DR \r\ndescription: The whole game\na.mvd Map one\n", title,
      description);
  CHECK(title == "9 vs DR" && description == "The whole game");
  std::vector<tv::PlaylistLine> lines;
  std::string error;
  CHECK(tv::playlist_parse(rest, lines, error));
  CHECK(lines.size() == 1 && lines[0].file == "a.mvd" && lines[0].line == 4);
  CHECK(tv::playlist_head("a.mvd\n", title, description) == "a.mvd\n" && title.empty());
  CHECK(tv::playlist_id("lists/Grand Final (9 vs DR).txt") == "grand-final--9-vs-dr-");
  CHECK(tv::playlist_id("week_1.txt") == "week_1" && tv::playlist_id("").empty());
  CHECK(tv::share_list("#list=grand-final&demo=aaaaaaaa&t=3") == "grand-final");
  CHECK(tv::share_list("demo=aaaaaaaa&t=3").empty() && tv::share_list("list=<b>").empty());
  std::vector<tv::NamedPlaylist> shelf(2);
  shelf[0].id = "a";
  shelf[1].id = "b";
  CHECK(tv::shelf_find(shelf, "b") == 1 && tv::shelf_find(shelf, "c") == -1 &&
        tv::shelf_find(shelf, "") == -1);
}

TEST(a_viewer_who_asks_is_sent_the_playlists_to_browse) {
  tv::Node n;
  tv::NamedPlaylist one;
  one.id = "final";
  one.title = "9 vs DR";
  one.description = "The whole game";
  one.list = three();
  tv::NamedPlaylist empty;
  empty.id = "empty";
  n.shelf = {one, empty};
  tv::tv_join(n, 1);
  CHECK(!tv::tv_receive(n, 1, tv::tv_shelf_ask()));  // no hello yet
  tv::tv_join(n, 2);
  CHECK(tv::tv_receive(n, 2, tv::tv_hello("ann", false)));
  CHECK(tv::tv_receive(n, 2, tv::tv_shelf_ask()));
  tv::Watch w;
  tv::tv_update(n, 5, [&](int, std::span<const uint8_t> m) { return tv::watch_receive(w, m); });
  CHECK_MSG(w.error.empty(), w.error);
  CHECK(w.shelves == 1 && w.shelf.size() == 2);
  CHECK(w.shelf[0].id == "final" && w.shelf[0].title == "9 vs DR" &&
        w.shelf[0].description == "The whole game" && w.shelf[0].list.entries.size() == 3);
  CHECK(w.shelf[0].list.entries[1].sha256 == "bbbbbbbbbbbbbbbb" &&
        w.shelf[0].list.entries[1].length_ms == 30000);
  CHECK(w.shelf[1].id == "empty" && w.shelf[1].list.entries.empty());
}

TEST(a_long_playlist_is_sent_as_its_head_and_its_entries_are_fetched_by_key) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge-tv-long-list";
  std::filesystem::create_directories(dir);
  tv::Node n;
  tv::NamedPlaylist big;
  big.id = "er";
  big.title = "ER";
  big.list = three();
  big.entries_key = "list-er";
  const std::vector<uint8_t> bytes = tv::playlist_entries_bytes(big.list);
  std::ofstream((dir / "er.list").string(), std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  tv::LibraryFile file;
  file.sha256 = "list-er";
  file.name = "er.list";
  file.path = (dir / "er.list").string();
  file.bytes = bytes.size();
  file.listed = false;
  n.library.push_back(file);
  n.shelf = {big};
  tv::tv_join(n, 1);
  CHECK(tv::tv_receive(n, 1, tv::tv_hello("ann", false)));
  CHECK(tv::tv_receive(n, 1, tv::tv_shelf_ask()));
  CHECK(tv::tv_receive(n, 1, tv::tv_list()));
  tv::Watch w;
  const auto run = [&](int64_t at) {
    tv::tv_update(n, at, [&](int, std::span<const uint8_t> m) { return tv::watch_receive(w, m); });
  };
  run(5);
  CHECK_MSG(w.error.empty(), w.error);
  CHECK(w.shelf.size() == 1 && w.shelf[0].list.entries.empty() &&
        w.shelf[0].entries_key == "list-er");
  CHECK(tv::named_count(w.shelf[0]) == 3 &&
        tv::named_length_ms(w.shelf[0]) == tv::playlist_round_ms(big.list));
  CHECK(w.have_list && w.files.empty());  // the entries' file is not in the library's list
  CHECK(tv::tv_receive(n, 1, tv::tv_get("list-er")));
  run(6);
  CHECK(w.fetch_done && !w.fetch_missing);
  tv::Playlist back;
  CHECK(tv::playlist_entries_read(w.fetched, back) && back.entries.size() == 3 &&
        back.entries[2].sha256 == big.list.entries[2].sha256);
  CHECK(!tv::playlist_entries_read(std::span<const uint8_t>(w.fetched).first(5), back));
  ge::test::clear_dir(dir);
}

TEST(a_file_the_node_fetches_on_demand_is_sent_once_it_comes) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge-tv-remote";
  std::filesystem::create_directories(dir);
  tv::Node n;
  n.remote = {"far", "gone"};
  tv::tv_join(n, 1);
  tv::tv_join(n, 2);
  CHECK(tv::tv_receive(n, 1, tv::tv_hello("ann", false)));
  CHECK(tv::tv_receive(n, 2, tv::tv_hello("bo", false)));
  CHECK(tv::tv_receive(n, 1, tv::tv_get("far")));
  CHECK(tv::tv_receive(n, 2, tv::tv_get("far")));
  tv::Watch a, b;
  const auto run = [&](int64_t at) {
    tv::tv_update(n, at, [&](int to, std::span<const uint8_t> m) {
      return tv::watch_receive(to == 1 ? a : b, m);
    });
  };
  run(5);
  CHECK(n.wanted == std::vector<std::string>{"far"});  // asked once, for both
  CHECK(!a.fetch_done && !b.fetch_done);               // they wait
  // The caller fetched it.
  std::ofstream((dir / "far.dem").string(), std::ios::binary) << "the recording";
  tv::LibraryFile f;
  f.sha256 = "far";
  f.name = "far.dem";
  f.path = (dir / "far.dem").string();
  f.listed = false;
  n.library.push_back(f);
  n.wanted.clear();
  run(6);
  CHECK(a.fetch_done && b.fetch_done && !a.fetch_missing);
  CHECK(std::string(a.fetched.begin(), a.fetched.end()) == "the recording");
  // One that cannot be fetched: the viewer is told so.
  a.fetch_done = false;
  CHECK(tv::tv_receive(n, 1, tv::tv_get("gone")));
  run(7);
  CHECK(!a.fetch_done && n.wanted == std::vector<std::string>{"gone"});
  n.unfetched.insert("gone");
  run(8);
  CHECK(a.fetch_done && a.fetch_missing);
  // A key the node neither holds nor fetches is missing at once.
  a.fetch_done = false;
  CHECK(tv::tv_receive(n, 1, tv::tv_get("nowhere")));
  run(9);
  CHECK(a.fetch_done && a.fetch_missing);
  ge::test::clear_dir(dir);
}
