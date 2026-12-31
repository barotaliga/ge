// Tests: a playlist on the air, both ends (games/shooters_edge/client/tv/tv_playlist_host.hpp,
// tv_program.hpp). A list of recordings is measured into a node's playlist (a file that does not
// play is left out and said); two viewers who join at different times, on clocks of their own,
// see the same recording at the same moment and stay live across its end into the next; a viewer
// who skips leaves the broadcast alone and comes back to it; a shuffled order visits every
// recording once; the playlist's keys pick an entry; a shared moment's words open that recording
// at that time in place of the broadcast.
//
// ge:summary Tests: a TV playlist's node and viewers: one clock for all, skip, shuffle, pick, share
// ge:keywords test tv playlist program live shared-clock skip shuffle share playlist_tv_load
// ge:skill net replay testing
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/tv/tv_playlist_host.hpp"
#include "shooters_edge/client/tv/tv_program.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "temp_dir.hpp"
#include "tv/node.hpp"
#include "tv/playlist.hpp"

namespace cl = shooters_edge::client;
namespace tv = ge::tv;

namespace {

constexpr double kDt = 1.0 / 60;

void write(const std::filesystem::path& path, std::span<const uint8_t> bytes) {
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
}

// A folder with three recordings of three lengths, a file that is no recording, and their list.
std::string make_list() {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_tv_program_test";
  ge::test::clear_dir(dir);
  std::filesystem::create_directories(dir);
  write(dir / "one.qwd", cl::write_client_demo(cl::loop_script("halls", {0, 0, 24}, 64, 72 * 6)));
  write(dir / "two.qwd", cl::write_client_demo(cl::loop_script("yard", {0, 0, 24}, 96, 72 * 4)));
  write(dir / "three.qwd", cl::write_client_demo(cl::loop_script("pit", {0, 0, 24}, 48, 72 * 5)));
  const std::string junk = "this is no recording";
  write(dir / "junk.qwd", {reinterpret_cast<const uint8_t*>(junk.data()), junk.size()});
  std::ofstream list(dir / "list.txt");
  list << "# three and one that does not play\n"
          "one.qwd   The first one\n"
          "junk.qwd\n"
          "two.qwd\n"
          "gone.qwd\n"
          "three.qwd The third\n";
  return (dir / "list.txt").string();
}

// A node and its viewers, the messages moved by hand: every viewer on a clock of its own.
struct Viewer {
  int link = 0;
  double clock_off = 0;  // its clock reads the node's plus this
  tv::Watch watch;
  cl::TvProgram program;
  cl::Timedemo t;
  cl::DemoPlayback playback;
  std::vector<std::vector<uint8_t>> up;
  int opened = 0;
};

struct Rig {
  tv::Node node;
  double now = 0;  // the node's clock, s
  std::vector<Viewer*> viewers;

  void join(Viewer& v, int link, double clock_off) {
    v.link = link;
    v.clock_off = clock_off;
    tv::tv_join(node, link);
    CHECK(tv::tv_receive(node, link, tv::tv_hello("viewer", false)));
    cl::program_ask([&](std::span<const uint8_t> m) { v.up.emplace_back(m.begin(), m.end()); });
    viewers.push_back(&v);
  }

  // One frame for everyone; `keys` (by scancode) go to `keyed`.
  void frame(Viewer* keyed = nullptr, std::span<const bool> keys = {}) {
    now += kDt;
    for (Viewer* v : viewers) {
      for (const auto& m : v->up) CHECK(tv::tv_receive(node, v->link, m));
      v->up.clear();
    }
    tv::tv_update(node, static_cast<int64_t>(now * 1000),
                  [&](int link, std::span<const uint8_t> m) {
                    for (Viewer* v : viewers)
                      if (v->link == link) return tv::watch_receive(v->watch, m);
                    return false;
                  });
    for (Viewer* v : viewers) {
      const double at = now + v->clock_off;
      std::string line, error;
      const cl::ProgramNews news = cl::program_step(
          v->program, v->watch, v->t, v->playback, at,
          [&](std::span<const uint8_t> m) { v->up.emplace_back(m.begin(), m.end()); }, line, error);
      line += " ";
      line += error;
      CHECK_MSG(news != cl::ProgramNews::failed, line);
      if (news == cl::ProgramNews::opened) v->opened++;
      if (v->program.entry < 0) continue;
      cl::PlaybackInput in;
      if (v == keyed) in.pressed = keys;
      const bool list_keys = cl::program_input(v->program, v->t, in, 1280, 720, at);
      if (list_keys) in.pressed = {};
      std::vector<std::string> say;
      const cl::TimedemoStep st =
          cl::playback_step(v->playback, v->t, in, 1280, 720, kDt, at, say, error);
      CHECK_MSG(st != cl::TimedemoStep::error, error);
      if (st == cl::TimedemoStep::end) cl::program_ended(v->program, at);
    }
  }
  void run(double seconds) {
    for (int i = 0; i < static_cast<int>(seconds / kDt); i++) frame();
  }
  void tap(Viewer& v, int scancode) {
    std::array<bool, 128> keys{};
    keys[static_cast<size_t>(scancode)] = true;
    frame(&v, keys);
  }
  tv::PlaylistAt on_air() const {
    return tv::playlist_at(node.playlist, static_cast<int64_t>(now * 1000));
  }
  bool live(const Viewer& v) const { return cl::program_live(v.program, v.t, now + v.clock_off); }
  // How far `v` is from the broadcast's moment, s (a large number on another entry).
  double off_air(const Viewer& v) const {
    const tv::PlaylistAt on = on_air();
    return on.entry != v.program.entry
               ? 1e9
               : std::fabs(v.t.timeline.t - static_cast<double>(on.offset_ms) / 1000.0);
  }
};

bool load(Rig& r, std::vector<std::string>* log = nullptr) {
  std::vector<std::string> said;
  std::string error;
  const bool ok = cl::playlist_tv_load(make_list(), r.node, said, error);
  CHECK_MSG(ok, error);
  if (log != nullptr) *log = said;
  return ok;
}

}  // namespace

TEST(a_list_is_measured_and_what_does_not_play_is_left_out_and_said) {
  Rig r;
  std::vector<std::string> log;
  if (!load(r, &log)) return;
  const tv::Playlist& p = r.node.playlist;
  CHECK(p.entries.size() == 3 && r.node.library.size() == 3);
  CHECK(p.entries[0].title == "The first one" && p.entries[0].name == "one.qwd");
  CHECK(p.entries[1].title.empty() && p.entries[2].title == "The third");
  CHECK(p.entries[0].map == "halls" && p.entries[1].map == "yard");
  CHECK(p.entries[0].game == "QuakeWorld" && p.entries[0].sha256.size() == 64);
  // Seconds of 72 frames: about 6, 4 and 5.
  CHECK_MSG(std::abs(p.entries[0].length_ms - 6000) < 300, std::to_string(p.entries[0].length_ms));
  CHECK(std::abs(p.entries[1].length_ms - 4000) < 300);
  CHECK(std::abs(p.entries[2].length_ms - 5000) < 300);
  bool junk = false, gone = false;
  for (const std::string& l : log) {
    junk =
        junk || (l.find("junk.qwd") != std::string::npos && l.find("line 3") != std::string::npos);
    gone = gone ||
           (l.find("gone.qwd") != std::string::npos && l.find("did not open") != std::string::npos);
  }
  CHECK(junk && gone);
  std::string error;
  tv::Node none;
  CHECK(!cl::playlist_tv_load("/no/such/list.txt", none, log, error));
  CHECK_MSG(error.find("did not open") != std::string::npos, error);
}

TEST(viewers_who_join_at_different_times_see_the_same_moment_and_follow_it_on) {
  Rig r;
  if (!load(r)) return;
  r.now = 2.0;  // the broadcast is two seconds into the first recording
  Viewer a, b;
  r.join(a, 1, 0);
  r.run(1.0);
  CHECK(a.program.have && a.program.entry == 0 && a.opened == 1);
  CHECK_MSG(r.off_air(a) < 0.3, std::to_string(r.off_air(a)));
  CHECK(r.live(a));
  // The second joins later, its clock reading something else altogether.
  r.join(b, 2, 1000.0);
  r.run(1.0);
  CHECK(b.program.entry == 0 && r.live(b));
  CHECK_MSG(std::fabs(a.t.timeline.t - b.t.timeline.t) < 0.3,
            std::to_string(a.t.timeline.t) + " " + std::to_string(b.t.timeline.t));
  CHECK(tv::tv_viewer_count(r.node) == 2);
  // Across the first recording's end both are in the second, at the broadcast's moment.
  r.run(3.5);  // 7.5 s: the second began at about 6
  CHECK(r.on_air().entry == 1);
  CHECK(a.program.entry == 1 && b.program.entry == 1);
  CHECK_MSG(r.off_air(a) < 0.5 && r.off_air(b) < 0.5,
            std::to_string(r.off_air(a)) + " " + std::to_string(r.off_air(b)));
  CHECK(r.live(a) && r.live(b));
  CHECK(a.t.demo.state.map == "yard");
  // And round the whole list back into the first.
  r.run(8.5);  // 16 s: one round is about 15
  CHECK(r.on_air().entry == 0 && a.program.entry == 0 && b.program.entry == 0);
  CHECK(r.live(a) && r.live(b));
}

TEST(a_viewer_who_steps_off_the_broadcast_moves_no_one_else_and_comes_back) {
  Rig r;
  if (!load(r)) return;
  r.now = 0.2;
  Viewer a, b;
  r.join(a, 1, 0);
  r.join(b, 2, 0);
  r.run(0.5);
  CHECK(r.live(a) && r.live(b));
  b.playback.paused = true;        // a pause: off the broadcast once it is past the slack
  cl::program_skip(a.program, 1);  // the next recording, from its start
  r.run(0.5);
  CHECK(a.program.entry == 1 && !r.live(a));
  CHECK_MSG(a.t.timeline.t < 1.0, std::to_string(a.t.timeline.t));
  CHECK(b.program.entry == 0 && r.live(b));
  cl::program_skip(a.program, -1);
  cl::program_skip(a.program, -1);  // two back from the second: round to the third
  r.run(0.5);
  CHECK(a.program.entry == 2 && !r.live(a));
  // A pause in the recording on the air is off the broadcast too.
  r.run(2.0);
  CHECK(!r.live(b) && b.program.entry == r.on_air().entry);
  // Back to live: the entry on the air at its moment, playing again.
  cl::program_go_live(a.program);
  cl::program_go_live(b.program);
  r.run(0.5);
  CHECK(r.live(a) && r.live(b) && !b.playback.paused);
  CHECK_MSG(r.off_air(a) < 0.5 && r.off_air(b) < 0.5,
            std::to_string(r.off_air(a)) + " " + std::to_string(r.off_air(b)));
}

TEST(a_shuffled_order_visits_every_recording_and_the_playlists_keys_pick_one) {
  Rig r;
  if (!load(r)) return;
  r.now = 0.5;
  Viewer a;
  r.join(a, 1, 0);
  r.run(0.5);
  cl::program_shuffle(a.program, true);
  CHECK(a.program.order.size() == 3 && a.program.order.front() == a.program.entry);
  std::set<int> seen{a.program.entry};
  for (int i = 0; i < 2; i++) {
    cl::program_skip(a.program, 1);
    r.run(0.3);
    seen.insert(a.program.entry);
  }
  CHECK(seen.size() == 3);
  cl::program_shuffle(a.program, false);
  CHECK(a.program.order == (std::vector<int>{0, 1, 2}));
  // Tab opens the playlist at what plays; Down and Enter play the next row; the keys are its own.
  cl::program_play(a.program, 0, 0);
  r.run(0.3);
  r.tap(a, 43);
  CHECK(a.program.open && a.program.cursor == 0);
  const double speed = a.playback.speed;
  r.tap(a, 81);  // Down: the row, not the demo's speed
  CHECK(a.program.cursor == 1 && a.playback.speed == speed);
  r.tap(a, 40);
  r.run(0.3);
  CHECK(!a.program.open && a.program.entry == 1);
  r.tap(a, 54);  // `,`: the previous
  r.run(0.3);
  CHECK(a.program.entry == 0);
  r.tap(a, 5);  // B: back to live
  r.run(0.3);
  CHECK(r.live(a));
}

TEST(a_shared_moment_opens_that_recording_at_that_time_in_place_of_the_broadcast) {
  Rig r;
  if (!load(r)) return;
  r.now = 1.0;
  Viewer a;
  r.join(a, 1, 0);
  r.run(0.5);
  cl::program_play(a.program, 2, 3.0);  // the third, three seconds in
  r.run(0.5);
  const std::string words = cl::program_share(a.program, a.t);
  CHECK_MSG(words == "demo=" + r.node.playlist.entries[2].sha256.substr(0, 12) + "&t=3", words);
  // Someone opens the link: the same recording from there, while the broadcast is elsewhere.
  Viewer b;
  CHECK(cl::program_open_share(b.program, "#" + words));
  r.join(b, 2, 50.0);
  r.run(0.5);
  CHECK(b.program.entry == 2 && r.on_air().entry == 0 && !r.live(b));
  CHECK_MSG(b.t.timeline.t > 3.0 && b.t.timeline.t < 4.0, std::to_string(b.t.timeline.t));
  // A link to a recording the list no longer has opens the broadcast.
  Viewer c;
  CHECK(cl::program_open_share(c.program, "demo=0123456789ab&t=9"));
  r.join(c, 3, 0);
  r.run(0.5);
  CHECK(c.program.entry == r.on_air().entry && r.live(c));
  // The words of nothing playing are none.
  CHECK(cl::program_share(cl::TvProgram{}, cl::Timedemo{}).empty());
}

namespace {

// The folder of `make_list` with two playlist files to browse beside it; the folder's path.
std::string make_shelf() {
  const std::filesystem::path dir = std::filesystem::path(make_list()).parent_path() / "shelf";
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "Grand Final.txt") << "title: 9 vs DR\n"
                                            "description: The whole final, map by map\n"
                                            "../two.qwd  Map one\n"
                                            "../three.qwd Map two\n";
  std::ofstream(dir / "warmup.txt") << "../one.qwd\n";
  std::ofstream(dir / "broken.txt") << "title: Nothing that plays\n../junk.qwd\n";
  return dir.string();
}

}  // namespace

TEST(a_folder_of_playlist_files_is_read_with_titles_and_descriptions) {
  tv::Node node;
  std::vector<std::string> log;
  std::string error;
  CHECK_MSG(cl::playlist_tv_shelf(make_shelf(), node, log, error), error);
  CHECK(node.shelf.size() == 2);  // the broken one is left out and said
  CHECK(node.shelf[0].id == "grand-final" && node.shelf[0].title == "9 vs DR" &&
        node.shelf[0].description == "The whole final, map by map");
  CHECK(node.shelf[0].list.entries.size() == 2 && node.shelf[0].list.entries[0].title == "Map one");
  CHECK(node.shelf[1].id == "warmup" && node.shelf[1].title == "warmup" &&
        node.shelf[1].description.empty());
  CHECK(node.library.size() == 3);  // every recording once, for a viewer to fetch
  bool said = false;
  for (const std::string& l : log) said = said || l.find("broken.txt") != std::string::npos;
  CHECK(said);
  CHECK(!cl::playlist_tv_shelf("/no/such/folder", node, log, error));
}

TEST(a_viewer_browses_the_playlists_picks_one_and_watches_it_to_its_end) {
  Rig r;
  if (!load(r)) return;
  std::vector<std::string> log;
  std::string error;
  CHECK_MSG(cl::playlist_tv_shelf(make_shelf(), r.node, log, error), error);
  r.now = 1.0;
  Viewer a, b;
  r.join(a, 1, 0);
  r.join(b, 2, 0);
  r.run(0.5);
  CHECK(r.live(a) && a.program.shelf.size() == 2 && !a.program.browse);
  r.tap(a, 4);  // A: the Playlists page, the broadcast its first row
  CHECK(a.program.browse && a.program.browse_cursor == 0);
  CHECK(cl::program_strip_shown(a.program, r.now + 60));  // up, however still the pointer is
  r.tap(a, 81);                                           // Down: 9 vs DR
  r.tap(a, 40);                                           // Enter
  r.run(0.5);
  CHECK(!a.program.browse && a.program.in == 0 && a.program.entry == 0 && !r.live(a));
  CHECK(cl::program_strip_shown(a.program, r.now));
  CHECK(!cl::program_strip_shown(a.program, r.now + 60));  // the badge alone again
  CHECK(a.t.name == "Map one" && r.live(b));               // nobody else moved
  const std::string words = cl::program_share(a.program, a.t);
  CHECK_MSG(words.starts_with("list=grand-final&demo=" +
                              r.node.shelf[0].list.entries[0].sha256.substr(0, 12)),
            words);
  // It plays on into its second recording, and at the end the page comes back.
  r.run(4.2);
  CHECK(a.program.in == 0 && a.program.entry == 1 && a.t.name == "Map two");
  r.run(5.5);
  CHECK(a.program.browse && a.program.browse_cursor == 1);
  // The page's first row is the broadcast again.
  r.tap(a, 82);  // Up
  r.tap(a, 40);
  r.run(0.5);
  CHECK(a.program.in < 0 && r.live(a));
  // A link with the playlist opens it at its moment.
  Viewer c;
  CHECK(cl::program_open_share(
      c.program,
      "#list=grand-final&demo=" + r.node.shelf[0].list.entries[1].sha256.substr(0, 12) + "&t=2"));
  r.join(c, 3, 9.0);
  r.run(0.5);
  CHECK(c.program.in == 0 && c.program.entry == 1);
  CHECK_MSG(c.t.timeline.t > 2.0 && c.t.timeline.t < 3.0, std::to_string(c.t.timeline.t));
  // A link to the page alone opens it over the broadcast.
  Viewer d;
  CHECK(cl::program_open_share(d.program, "#playlists"));
  r.join(d, 4, 0);
  r.run(0.5);
  CHECK(d.program.browse && r.live(d));
}

TEST(a_long_playlist_is_fetched_when_picked_and_then_plays_as_any_other) {
  Rig r;
  if (!load(r)) return;
  std::vector<std::string> log;
  std::string error;
  CHECK_MSG(cl::playlist_tv_shelf(make_shelf(), r.node, log, error), error);
  // The final's entries kept as a file the node holds by key, as a demo source's long folder is.
  tv::NamedPlaylist& final = r.node.shelf[0];
  const std::vector<uint8_t> entries = tv::playlist_entries_bytes(final.list);
  const std::filesystem::path at = std::filesystem::path(make_list()).parent_path() / "final.list";
  write(at, entries);
  final.entries_key = std::string(64, 'e');
  tv::LibraryFile f;
  f.sha256 = final.entries_key;
  f.name = "final.list";
  f.path = at.string();
  f.bytes = entries.size();
  f.listed = false;
  r.node.library.push_back(f);
  const std::string second = final.list.entries[1].sha256;
  r.now = 1.0;
  Viewer a;
  r.join(a, 1, 0);
  r.run(0.5);
  CHECK(a.program.shelf.size() == 2 && a.program.shelf[0].list.entries.empty());
  CHECK(tv::named_count(a.program.shelf[0]) == 2);  // the page counts it before it comes
  r.tap(a, 4);                                      // A
  r.tap(a, 81);                                     // Down: 9 vs DR
  r.tap(a, 40);  // Enter: its entries are asked for, then its first recording
  CHECK(a.program.in == 0 && a.program.listing == 0);
  r.run(0.5);
  CHECK(a.program.listing < 0 && a.program.shelf[0].list.entries.size() == 2);
  CHECK(a.program.entry == 0 && a.t.name == "Map one");
  // A link into it waits for its entries, then opens the linked recording at its moment.
  Viewer c;
  CHECK(
      cl::program_open_share(c.program, "#list=grand-final&demo=" + second.substr(0, 12) + "&t=2"));
  r.join(c, 2, 3.0);
  r.run(0.5);
  CHECK(c.program.in == 0 && c.program.entry == 1 && c.t.name == "Map two");
  CHECK_MSG(c.t.timeline.t > 2.0 && c.t.timeline.t < 3.0, std::to_string(c.t.timeline.t));
}

TEST(a_node_with_playlists_and_nothing_on_the_air_opens_on_the_page) {
  Rig r;
  std::vector<std::string> log;
  std::string error;
  CHECK_MSG(cl::playlist_tv_shelf(make_shelf(), r.node, log, error), error);
  Viewer a;
  r.join(a, 1, 0);
  r.run(0.5);
  CHECK(cl::program_listed(a.program) && a.program.browse);
  CHECK(a.program.in == 0 && a.program.entry == 0 && !r.live(a));  // the first one plays under it
  r.tap(a, 5);  // B: there is no broadcast to go back to
  CHECK(a.program.in == 0);
}
