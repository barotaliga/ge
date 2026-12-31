// LAB `se-tv-sources`: DEMO SOURCES (docs/tv.md § Demo sources, M57m). A TV node offers the
// recordings of a demo source (an Internet Archive item or a GitHub repository) as playlists to
// browse, and a viewer uses the viewer's own code (client/tv/tv_program.hpp), the messages moved by
// hand: it opens on the Playlists page, picks the longest playlist (its entries are fetched from
// the node by key), and its first recording is fetched from the source on demand, written to the
// cache and played.
//
// By default the source is an item written in code and served from a web server on the loopback:
// a Dzip of eighty short recordings in two folders, a zip of three and two loose ones, so the
// run needs no network. `--source=<address>` lists a real one instead (`archive:<item>`,
// `github:<owner>/<repo>`).
//
// The numbers: the recordings and playlists the source made, the requests and bytes the listing
// took (archives are read by their directories alone), the time it took, the bytes of the
// recording fetched. The pictures: the Playlists page and the open playlist as the page draws
// them, on the CPU raster (over `--under`, a frame of a recording, when given).
//
// ge:summary Lab: a demo source listed by ranges, offered as playlists, one recording fetched
// ge:keywords lab se-tv-sources tv demo-source archive-org github dzip zip range playlist cache
// ge:skill replay net labs
// ge:test tests/shooters_edge_tv_demo_source_test.cpp
// Its fixtures are Quake's (its rules, maps or recordings): a build without Quake has no such lab
// (SE_GAMES).
#if SE_BUILT_Q1
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "net/address.hpp"
#include "net/file_server.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/tv/tv_demo_source.hpp"
#include "shooters_edge/client/tv/tv_program.hpp"
#include "shooters_edge/games/q1/client/q1_demo_dzip.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "tv/node.hpp"
#include "tv/playlist.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"
#include "ui/raster.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace cl = shooters_edge::client;
namespace tv = ge::tv;
using ge::core::num::to_fixed;

constexpr double kDt = 1.0 / 60;
constexpr int kKeyDown = 81, kKeyEnter = 40, kKeyTab = 43;

// The item written in code: speedruns of a few maps in folders, packed as an archive would be.
struct Item {
  std::vector<uint8_t> dz, zip, loose1, loose2, metadata;
  void make() {
    const char* maps[] = {"e1m1", "e1m2", "e1m3", "e1m4", "e1m5", "e1m6", "e1m7", "e1m8"};
    std::vector<cl::DzipFile> files;
    for (int i = 0; i < 80; i++) {  // a folder longer than the shelf message carries
      const std::string map = maps[i % 8];
      const std::vector<uint8_t> d = cl::write_client_demo(
          cl::loop_script(map, {0, 0, 24}, 40.0f + static_cast<float>(i), 72 * (2 + i % 3)));
      files.push_back({"easy/" + map + "_" + std::to_string(100 + i) + ".qwd", 0, d, d});
    }
    for (int i = 0; i < 6; i++) {
      const std::vector<uint8_t> d =
          cl::write_client_demo(cl::loop_script(maps[i], {0, 0, 24}, 90, 72 * 3));
      files.push_back({std::string("hard/") + maps[i] + "_nightmare.qwd", 0, d, d});
    }
    dz = cl::dzip_write(files);
    std::vector<std::pair<std::string, std::vector<uint8_t>>> z;
    for (const char* m : {"dm2", "dm4", "dm6"})
      z.push_back({std::string("final/") + m + ".qwd",
                   cl::write_client_demo(cl::loop_script(m, {0, 0, 24}, 70, 72 * 4))});
    zip = ge::vfs::write_stored_zip(z);
    loose1 = cl::write_client_demo(cl::loop_script("start", {0, 0, 24}, 50, 72 * 2));
    loose2 = cl::write_client_demo(cl::loop_script("start", {0, 0, 24}, 60, 72 * 2));
    const std::string j = R"({"metadata":{"title":"Speedruns, a test item"},"files":[)"
                          R"({"name":"runs.dz","size":")" +
                          std::to_string(dz.size()) + R"("},{"name":"finals.zip","size":")" +
                          std::to_string(zip.size()) + R"("},{"name":"warmup/one.qwd","size":")" +
                          std::to_string(loose1.size()) +
                          R"("},{"name":"warmup/two.qwd","size":")" +
                          std::to_string(loose2.size()) + R"("}]})";
    metadata.assign(j.begin(), j.end());
  }
  bool look(const std::string& path, std::vector<uint8_t>& out) const {
    if (path == "metadata/item")
      out = metadata;
    else if (path == "download/item/runs.dz")
      out = dz;
    else if (path == "download/item/finals.zip")
      out = zip;
    else if (path == "download/item/warmup/one.qwd")
      out = loose1;
    else if (path == "download/item/warmup/two.qwd")
      out = loose2;
    else
      return false;
    return true;
  }
};

// The viewer's overlay as the page draws it, over `under` when a picture was given.
gl::Picture overlay_picture(const cl::TvProgram& p, const cl::Timedemo& t, double now_s,
                            const gl::Picture* under) {
  const int w = 1280, h = 720;
  ge::ui::Image img = ge::ui::make_image(w, h, ge::ui::hex(0x1b2430));
  if (under && under->width > 0 && under->height > 0)
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        const size_t from =
            (static_cast<size_t>(y * under->height / h) * static_cast<size_t>(under->width) +
             static_cast<size_t>(x * under->width / w)) *
            4;
        const size_t to = (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4;
        for (size_t c = 0; c < 3; c++) img.rgba[to + c] = under->rgba[from + c];
      }
  cl::TvProgram shown = p;
  shown.shown_until = now_s + 1;
  ge::ui::DrawList list;
  list.begin(w, h);
  cl::program_draw(list, shown, t, w, h, now_s);
  ge::ui::render(list, img);
  gl::Picture pic;
  pic.width = img.width;
  pic.height = img.height;
  pic.rgba = img.rgba;
  return pic;
}

// A hub's demo list as its JSON answers it: `counts[i]` demos from server i.
std::string hub_list(const std::vector<std::pair<std::string, int>>& counts) {
  std::string demos;
  for (size_t s = 0; s < counts.size(); s++) {
    for (int i = 0; i < counts[s].second; i++) {
      char sha[65];
      uint64_t name = 1469598103934665603u;  // FNV-1a of the server's name: its own hashes
      for (const char c : counts[s].first) name = (name ^ static_cast<uint8_t>(c)) * 1099511628211u;
      std::snprintf(sha, sizeof sha, "%016llx%048d", static_cast<unsigned long long>(name), i);
      if (!demos.empty()) demos += ",";
      demos += R"({"sha256":")" + std::string(sha) + R"(","map":"dm2","mode":"4on4","server":")" +
               counts[s].first + R"(","start":)" + std::to_string(1796500000 + i * 900) +
               R"(,"size":100,"file":"/d/)" + std::string(sha) + R"(.ged","kind":"demo"})";
    }
  }
  return R"({"page":1,"pages":1,"demos":[)" + demos + "]}";
}

// A night of a hub's source listed again each hour (setv --source-refresh): servers send matches,
// a new one joins, one goes quiet; what the shelf holds after each listing.
void refresh_night(gl::Lab& lab) {
  const std::filesystem::path cache =
      std::filesystem::temp_directory_path() / "ge-lab-se-tv-sources-refresh";
  std::filesystem::remove_all(cache);
  cl::SourceHold hold;
  hold.cache = cache.string();
  tv::Node node;
  std::vector<std::string> log;
  std::string error;
  const std::vector<std::vector<std::pair<std::string, int>>> hours = {
      {{"night-arena", 3}, {"tower-duels", 2}},
      {{"night-arena", 7}, {"tower-duels", 2}},
      {{"night-arena", 12}, {"tower-duels", 5}, {"fjord-ctf", 4}},
      {{"night-arena", 12}, {"fjord-ctf", 9}},
      {{"night-arena", 12}, {"fjord-ctf", 9}},
  };
  gl::LabTable t{"a hub listed again each hour",
                 {"hour", "listed", "new", "playlists", "renewed", "on the shelf"},
                 {}};
  int64_t new_total = 0;
  for (size_t h = 0; h < hours.size(); h++) {
    cl::SourceListing l;
    int pages = 0;
    cl::read_demo_source("hub:hub.example.org", &l.source);
    if (!cl::source_read_hub(l, hub_list(hours[h]), pages) ||
        !cl::source_hold_add(hold, node, l, log, error)) {
      lab.fail("the hub's list did not read or join the shelf: " + l.error + error,
               "next: read client/tv/tv_demo_source.cpp's source_hold_add");
      return;
    }
    int renewed = 0;
    for (const std::string& line : log) renewed += line.find("(renewed)") != std::string::npos;
    log.clear();
    std::string shelf;
    for (const tv::NamedPlaylist& p : node.shelf)
      shelf += (shelf.empty() ? "" : ", ") + p.id + " " + std::to_string(tv::named_count(p));
    t.rows.push_back({std::to_string(h + 1), std::to_string(l.recordings.size()),
                      std::to_string(hold.added), std::to_string(node.shelf.size()),
                      std::to_string(renewed), shelf});
    new_total += hold.added;
  }
  lab.table(t);
  lab.metric("refresh.recordings", static_cast<double>(hold.recordings.size()), "count");
  lab.metric("refresh.playlists", static_cast<double>(node.shelf.size()), "count");
  if (hold.recordings.size() != 26 || node.shelf.size() != 3 || new_total != 26)
    lab.fail("a night of listings kept " + std::to_string(hold.recordings.size()) +
                 " recordings in " + std::to_string(node.shelf.size()) + " playlists, not 26 in 3",
             "next: read client/tv/tv_demo_source.cpp's source_hold_add");
  std::filesystem::remove_all(cache);
}

void run(gl::Lab& lab) {
  const std::string named = lab.arg("source");
  const bool live = !named.empty();
  const auto t0 = std::chrono::steady_clock::now();
  const auto wall = [&] {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  };
  Item item;
  gn::FileServer server;
  cl::DemoSource source;
  if (live) {
    if (!cl::read_demo_source(named, &source)) {
      lab.fail("" + named + " is not a demo source",
               "next: name archive:<item> or github:<owner>/<repo>");
      return;
    }
  } else {
    item.make();
    std::string error;
    if (!gn::file_server_open(
            server, gn::loopback_v4(0), {},
            [&item](const std::string& path, std::vector<uint8_t>& out) {
              return item.look(path, out);
            },
            error)) {
      lab.fail("no web server on the loopback: " + error,
               "next: run where a loopback TCP socket opens, or pass --source=<address>");
      return;
    }
    cl::read_demo_source("archive:item", &source);
    const std::string at = "http://127.0.0.1:" + std::to_string(server.listener.local.port);
    source.files = at + "/download/item/";
    source.list = at + "/metadata/item";
  }
  const auto serve = [&] {
    if (!live) gn::file_server_step(server, wall());
  };

  // The listing.
  cl::SourceListing listing;
  cl::SourceOptions options;
  options.http.user_agent = "shooters-edge-tv";
  const double list_from = wall();
  cl::source_list_start(listing, source, options, list_from);
  for (;;) {
    serve();
    if (cl::source_list_step(listing, wall())) break;
    if (live) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    if (wall() - list_from > 120) {
      lab.fail("the listing took more than two minutes",
               "next: check the network, or run without --source");
      return;
    }
  }
  // What the listing asked of the web server written in code: the metadata whole, and each
  // archive's head (or tail) and directory as ranges.
  const gn::FileServeStats asked = server.stats;
  const double list_s = wall() - list_from;
  for (const std::string& line : listing.said) lab.note(line);
  if (listing.state != cl::SourceState::done || listing.recordings.empty()) {
    lab.fail("" + source.named + " was not listed: " + listing.error,
             "next: read client/tv/tv_demo_source.cpp's source_list_step");
    return;
  }

  // The node holds it; one viewer joins.
  const std::filesystem::path cache = std::filesystem::temp_directory_path() / "ge-se-tv-sources";
  std::filesystem::remove_all(cache);
  tv::Node node;
  cl::SourceHold hold;
  hold.cache = cache.string();
  hold.http = options.http;
  std::vector<std::string> log;
  std::string error;
  if (!cl::source_hold_add(hold, node, listing, log, error)) {
    lab.fail("" + error, "next: read client/tv/tv_demo_source.cpp's source_hold_add");
    return;
  }
  for (const std::string& l : log) lab.note(l);
  const size_t held_log = log.size();
  size_t longest = 0;
  for (size_t i = 0; i < node.shelf.size(); i++)
    if (tv::named_count(node.shelf[i]) > tv::named_count(node.shelf[longest])) longest = i;

  const std::optional<gl::Picture> under =
      lab.arg("under").empty() ? std::nullopt : gl::read_png(lab.arg("under"));
  tv::Watch watch;
  cl::TvProgram program;
  cl::Timedemo t;
  cl::DemoPlayback playback;
  std::vector<std::vector<uint8_t>> up;
  tv::tv_join(node, 1);
  tv::tv_receive(node, 1, tv::tv_hello("dee", false));
  cl::program_ask([&](std::span<const uint8_t> m) { up.emplace_back(m.begin(), m.end()); });
  const auto tap = [&](int scancode, double now) {
    std::array<bool, 128> down{};
    down[static_cast<size_t>(scancode)] = true;
    cl::PlaybackInput in;
    in.pressed = down;
    cl::program_input(program, t, in, 1280, 720, now);
  };
  bool page_shot = false, picked = false;
  double opened_at = -1, picked_at = -1;
  std::string played;
  const double seconds = lab.arg_num("seconds");
  const double wall_from = wall();
  for (int n = 0; n * kDt < seconds; n++) {
    const double now = n * kDt;
    serve();
    for (const auto& m : up) tv::tv_receive(node, 1, m);
    up.clear();
    tv::tv_update(node, static_cast<int64_t>(now * 1000),
                  [&](int, std::span<const uint8_t> m) { return tv::watch_receive(watch, m); });
    if (!node.remote.empty()) {
      cl::source_hold_step(hold, node, wall(), log);
      // On the loopback a fetch ends within the frame it starts in, so the run is the same on
      // every machine; a real source's take the time they take.
      for (int spin = 0; !live && !hold.fetches.empty() && spin < 200000; spin++) {
        serve();
        cl::source_hold_step(hold, node, wall(), log);
      }
    }
    std::string line;
    const cl::ProgramNews news = cl::program_step(
        program, watch, t, playback, now,
        [&](std::span<const uint8_t> m) { up.emplace_back(m.begin(), m.end()); }, line, error);
    if (news == cl::ProgramNews::failed) {
      line += " ";
      line += error;
      lab.fail(line, "next: read client/tv/tv_program.cpp's program_step and the node's log");
      return;
    }
    if (news == cl::ProgramNews::opened && opened_at < 0 && picked) {
      opened_at = now;
      played = t.name;
    }
    if (program.browse && !page_shot && lab.wants("page")) {
      cl::TvProgram shown = program;
      shown.browse_cursor = static_cast<int>(longest);
      lab.shot({"page",
                "A DEMO SOURCE'S PLAYLISTS",
                "The Playlists page of a node pointed at " +
                    (live ? named : std::string("an item written in code")) +
                    ": one playlist a folder, titled by the folder, described by the source's "
                    "title and the folder's path, with how many recordings it holds",
                "the marked row is the longest playlist; its recordings are not fetched yet",
                {{"recordings", std::to_string(listing.recordings.size())},
                 {"playlists", std::to_string(node.shelf.size())}}},
               overlay_picture(shown, t, now, under ? &*under : nullptr));
      page_shot = true;
    }
    if (!picked && program.browse && program.have_shelf) {
      program.browse_cursor = 0;
      for (size_t i = 0; i < longest; i++) tap(kKeyDown, now);
      tap(kKeyEnter, now);
      picked = true;
      picked_at = now;
    }
    if (program.entry >= 0) {
      std::vector<std::string> say;
      const cl::TimedemoStep st =
          cl::playback_step(playback, t, {}, 1280, 720, kDt, now, say, error);
      if (st == cl::TimedemoStep::end) cl::program_ended(program, now);
    }
    if (opened_at >= 0 && now > opened_at + 1) {
      if (!program.open) tap(kKeyTab, now);
      if (lab.wants("list"))
        lab.shot({"list",
                  "THE LONG PLAYLIST, OPEN",
                  "Its entries came from the node by key when it was picked; the first "
                  "recording was fetched from the source on demand and plays",
                  "the first row is marked and blue; no lengths: a source's recording is measured "
                  "when fetched",
                  {{"playlist", node.shelf[longest].title},
                   {"recordings", std::to_string(tv::named_count(node.shelf[longest]))}}},
                 overlay_picture(program, t, now, under ? &*under : nullptr));
      break;
    }
    if (live) {  // a real source answers in real time: the run keeps pace with the clock
      const double ahead = now - (wall() - wall_from);
      if (ahead > 0) std::this_thread::sleep_for(std::chrono::duration<double>(ahead));
    }
  }
  for (size_t i = held_log; i < log.size(); i++) lab.note(log[i]);

  gl::LabTable lists{"the playlists", {"id", "title", "description", "recordings"}, {}};
  for (const tv::NamedPlaylist& p : node.shelf)
    lists.rows.push_back({p.id, p.title, p.description, std::to_string(tv::named_count(p))});
  lab.table(lists);
  lab.metric("source.recordings", static_cast<double>(listing.recordings.size()), "count");
  lab.metric("source.playlists", static_cast<double>(node.shelf.size()), "count");
  if (!live) {
    lab.metric("listing.asks", static_cast<double>(asked.served + asked.partial), "count");
    lab.metric("listing.ranges", static_cast<double>(asked.partial), "count");
    lab.metric("listing.bytes", static_cast<double>(asked.bytes), "bytes");
    lab.metric("item.bytes",
               static_cast<double>(item.dz.size() + item.zip.size() + item.loose1.size() +
                                   item.loose2.size()),
               "bytes");
  } else {
    lab.metric("listing.time", list_s, "s");
  }
  lab.metric("longest.recordings", static_cast<double>(tv::named_count(node.shelf[longest])),
             "count");
  lab.metric("fetched", static_cast<double>(hold.fetched), "count");
  lab.metric("fetched.bytes", static_cast<double>(hold.bytes), "bytes");
  if (opened_at >= 0 && !live) lab.metric("pick-to-play", opened_at - picked_at, "s");
  if (!live && (listing.recordings.size() != 91 || node.shelf.size() != 4))
    lab.fail("the item made " + std::to_string(listing.recordings.size()) + " recordings in " +
                 std::to_string(node.shelf.size()) + " playlists, not 91 in 4",
             "next: read client/tv/tv_demo_source.cpp's listing and source_playlists");
  if (!picked || opened_at < 0)
    lab.fail("the viewer's pick of " + node.shelf[longest].title + " never played (" +
                 std::to_string(hold.failed) + " fetches failed)",
             "next: read client/tv/tv_program.cpp (a long playlist) and source_hold_step");
  else
    lab.note("played " + played);
  if (!live) gn::file_server_close(server);
  std::filesystem::remove_all(cache);
  refresh_night(lab);
}

const gl::LabSpec kSpec{
    "se-tv-sources",
    gl::LabKind::sim,
    "game:shooters_edge",
    "client/tv/tv_demo_source.hpp (setv --source: an archive item or a repository as playlists) "
    "and "
    "client/tv/tv_program.hpp (a long playlist fetched when picked)",
    "replay",
    "Does a TV node pointed at a demo source list it by ranges, offer its folders as playlists, "
    "fetch a recording a viewer picks so that it plays, and, listing a hub again, add what is "
    "new without taking anything away?",
    {
        {"source", "",
         "a demo source to list (archive:<item>, github:<owner>/<repo>); empty: an item written "
         "in code, served on the loopback"},
        {"seconds", "20", "the run's longest, s"},
        {"under", "",
         "a PNG drawn under the page in the shots (a frame of a recording); empty: a plain ground"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1
