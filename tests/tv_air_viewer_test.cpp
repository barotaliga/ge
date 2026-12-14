// engine/tv/air_viewer.hpp held up against a stand-in node and a player that only takes notes:
// share text parsed, what goes out first, catching the broadcast, stepping through entries and
// running off the end, entries fetched for a big list, shuffle, and the text handed back.
//
// ge:summary Tests: tuning in to a node's lists: share text, catch-up, stepping, the end, big lists
// ge:keywords test tv air tuning schedule shelf entries share
// ge:skill replay testing
// ge:test tests/tv_air_viewer_test.cpp
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "tv/air_viewer.hpp"

namespace gt = ge::tv;

namespace {

gt::PlaylistEntry entry(char tag, int64_t length_ms) {
  gt::PlaylistEntry e;
  e.sha256 = std::string(64, tag);
  e.title = std::string("match ") + tag;
  e.length_ms = length_ms;
  return e;
}

// A player that only notes what it was asked.
struct FakePlayer {
  bool on{false};
  double at{0};
  std::vector<double> seeks;
  std::vector<std::string> opened;
  bool refuse{false};

  gt::AirPlayer hands() {
    gt::AirPlayer p;
    p.open = [this](const std::vector<uint8_t>& /*bytes*/, std::string_view title,
                    std::string& why) {
      if (refuse) {
        why = "no";
        return false;
      }
      opened.emplace_back(title);
      on = true;
      return true;
    };
    p.active = [this] { return on; };
    p.timeline_s = [this] { return at; };
    p.seek_pending = [] { return false; };
    p.seek = [this](double t) {
      seeks.push_back(t);
      at = t;
    };
    p.pause = [](bool) {};
    p.speed = [](double) {};
    return p;
  }
};

// A node that sent three ten-second entries, the broadcast 2 s into the second, and `shelf`.
struct Scene {
  gt::AirViewer v;
  gt::Watch w;
  FakePlayer player;
  gt::AirPlayer hands = player.hands();
  gt::AirWords words;
  std::vector<std::vector<uint8_t>> sent;

  explicit Scene(std::vector<gt::NamedPlaylist> shelf = {}) {
    w.playlist.entries = {entry('a', 10000), entry('b', 10000), entry('c', 10000)};
    w.on_air = {1, 2000};
    w.playlists = 1;
    w.shelf = std::move(shelf);
    w.shelves = 1;
  }

  gt::AirResult step(double now_s) {
    return gt::air_step(v, w, hands, words, now_s,
                        [this](std::vector<uint8_t> m) { sent.push_back(std::move(m)); });
  }

  void arrive(std::vector<uint8_t> bytes = {1, 2, 3}) {
    w.fetched = std::move(bytes);
    w.fetch_done = true;
  }
};

gt::NamedPlaylist named(const std::string& id, std::vector<gt::PlaylistEntry> entries,
                        const std::string& key = {}) {
  gt::NamedPlaylist p;
  p.id = id;
  p.title = "The " + id;
  p.list.entries = std::move(entries);
  p.entries_key = key;
  p.count = 2;
  return p;
}

}  // namespace

TEST(a_shared_moment_names_a_list_a_recording_or_the_page) {
  gt::AirViewer v;
  CHECK(gt::air_read_moment(v, "list=finals&demo=abcdefabcdef&t=30"));
  CHECK(v.opening.list_id == "finals" && v.opening.hash == "abcdefabcdef" && v.opening.t_s == 30);
  gt::AirViewer page;
  CHECK(gt::air_read_moment(page, "#playlists") && page.opening.page_asked);
  gt::AirViewer none;
  CHECK(!gt::air_read_moment(none, "hello"));
  const auto asks = gt::air_first_asks();
  CHECK(asks.size() == 2 && asks[0] == gt::tv_playlist_ask() && asks[1] == gt::tv_shelf_ask());
}

TEST(the_broadcast_is_joined_live_at_its_moment) {
  Scene sc;
  const gt::AirResult asked = sc.step(100);
  CHECK(asked.outcome == gt::AirOutcome::loading && asked.line == "Loading match b...");
  CHECK(sc.sent.size() == 1 && sc.sent[0] == gt::tv_get(std::string(64, 'b')));
  CHECK(sc.v.node.air.epoch_ms == 100000 - 12000);
  sc.arrive();
  const gt::AirResult opened = sc.step(101);
  CHECK(opened.outcome == gt::AirOutcome::opened && sc.v.play.playing == 1);
  CHECK(sc.player.opened == std::vector<std::string>({"match b"}));
  CHECK(sc.player.seeks.size() == 1 && sc.player.seeks[0] == 3.0);  // 2 s reported, 1 s since
  CHECK(gt::air_live(sc.v, 101, 3.0) && !gt::air_live(sc.v, 101, 7.5));
  CHECK(gt::air_moment(sc.v, sc.hands).starts_with("demo=bbbbbbbbbbbb"));
}

TEST(walking_on_fetches_the_next_and_the_end_keeps_live) {
  Scene sc;
  sc.step(100);
  sc.arrive();
  sc.step(101);
  gt::air_skip(sc.v, 1);
  CHECK(sc.v.play.wanted == 2 && !sc.v.play.wanted_live);
  sc.v.play.wanted = -1;
  // The broadcast is 9 s into the playing entry: it was live to the end, so the next is wanted.
  gt::air_ended(sc.v, 107);
  CHECK(sc.v.play.wanted == 2 && !sc.v.play.wanted_live);
  sc.v.play.wanted = -1;
  gt::air_ended(sc.v, 109);  // the broadcast already 0.1 s into the next: still live
  CHECK(sc.v.play.wanted == 2 && sc.v.play.wanted_live);
}

TEST(a_refused_or_missing_recording_fails_with_a_line) {
  Scene sc;
  sc.step(100);
  sc.player.refuse = true;
  sc.arrive();
  const gt::AirResult r = sc.step(101);
  CHECK(r.outcome == gt::AirOutcome::failed && r.line == "match b cannot be played here.");
  Scene gone;
  gone.step(100);
  gone.arrive({});
  gone.w.fetch_missing = true;
  CHECK(gone.step(101).line == "The TV no longer has match b.");
}

TEST(a_long_playlist_is_listed_first_then_opened_by_its_hash) {
  Scene sc({named("finals", {}, "finals.list")});
  gt::air_read_moment(sc.v, "list=finals&demo=eeeeeeeeeeee&t=12");
  const gt::AirResult r = sc.step(100);
  CHECK(r.outcome == gt::AirOutcome::loading && r.line == "Loading The finals...");
  CHECK(sc.sent.back() == gt::tv_get("finals.list"));
  gt::Playlist entries;
  entries.entries = {entry('d', 5000), entry('e', 5000)};
  sc.arrive(gt::playlist_entries_bytes(entries));
  const gt::AirResult next = sc.step(101);
  CHECK(sc.v.play.list == 0 && sc.v.listing.list == -1);
  CHECK(next.outcome == gt::AirOutcome::loading &&
        sc.sent.back() == gt::tv_get(std::string(64, 'e')));
  CHECK(sc.v.play.wanted == 1 && sc.v.play.wanted_from_s == 12);
}

TEST(a_long_playlist_the_node_lost_fails) {
  Scene sc({named("finals", {}, "finals.list")});
  gt::air_read_moment(sc.v, "list=finals");
  sc.step(100);
  sc.arrive({});
  sc.w.fetch_missing = true;
  const gt::AirResult r = sc.step(101);
  CHECK(r.outcome == gt::AirOutcome::failed && r.line == "The TV no longer has The finals.");
  CHECK(r.detail == "playlist finals key finals.list");
}

TEST(a_picked_playlist_plays_to_its_last_then_shows_the_page) {
  Scene sc({named("best", {entry('x', 5000), entry('y', 5000)})});
  sc.step(100);
  gt::air_open_list(sc.v, 0, 1, 0);
  sc.v.play.playing = 1;
  sc.v.play.wanted = -1;
  gt::air_ended(sc.v, 200);
  CHECK(sc.v.play.reached_end && sc.v.overlay.page && sc.v.overlay.page_row == 1);
  CHECK(gt::air_moment(sc.v, sc.hands).empty());  // nothing active yet in this fake
  sc.player.on = true;
  CHECK(gt::air_moment(sc.v, sc.hands).starts_with("list=best&demo=yyyyyyyyyyyy"));
  gt::air_live_again(sc.v);
  CHECK(sc.v.play.list == -1 && sc.v.play.wanted_live);
}

TEST(each_shuffle_is_a_new_order) {
  Scene sc;
  sc.step(100);
  const uint32_t first = sc.v.play.seed;
  gt::air_shuffle(sc.v, true);
  std::vector<int> sorted = sc.v.play.order;
  std::ranges::sort(sorted);
  CHECK(sc.v.play.seed != first && sorted == std::vector<int>({0, 1, 2}));
  gt::air_shuffle(sc.v, false);
  CHECK(sc.v.play.order == std::vector<int>({0, 1, 2}));
}
