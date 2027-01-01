// A QUAKE III ARENA SERVER THAT PLAYS ANOTHER VERSION OF A MAP than the player's: its level's pack
// has another id than his. The window joins with the server's pack, sent by the server or from the
// player's map sites (`cl_map_sources`, a file server on loopback here), kept beside his own under
// a version's name and read only on a server that plays it; and when nobody has it he is told what
// he can do. A machine with no loopback socket (a sandbox) skips.
//
// ge:summary Test: a Quake III Arena window joins with the server's version of a map's pack
// ge:keywords test q3 map-version version-pack pack-id cl_map_sources map-sites shut_packs
// ge:skill net shooter testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "net/address.hpp"
#include "net/file_server.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/map_version_name.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/window_words.hpp"
#include "temp_dir.hpp"
#include "vfs/zip.hpp"

namespace {

using namespace shooters_edge::net;
namespace br = ge::bsp;
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace gc = ge::classic::content;
using Bytes = std::vector<uint8_t>;

Bytes words(std::string_view s) { return {s.begin(), s.end()}; }

// A floor to stand on, `deep` units thick: another depth is another version.
Bytes floor_of(float deep) {
  br::BrushWorld world;
  const float lo[3] = {-1024, -1024, -deep}, hi[3] = {1024, 1024, 0};
  world.models.push_back({br::box_brush(lo, hi)});
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 32"}};
  world.entities.push_back(spot);
  Bytes bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bytes, &error, br::Family::v46), error);
  return bytes;
}

Bytes yard(float deep) {
  return ge::vfs::write_stored_zip({{"maps/yard.bsp", floor_of(deep)}, {"yard.txt", words("y")}});
}

uint32_t id_of(const Bytes& zip) {
  ge::gen3::Pack pack;
  CHECK(ge::gen3::pack_of_zip(kQ3PackGame, "", zip, pack));
  return pack.id;
}

void write_file(const fs::path& path, const Bytes& bytes) {
  fs::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

Bytes read_file(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// The player's window on a server that plays `yard` out of its own pack.
struct Join {
  const char* folder = "";
  std::map<std::string, Bytes> site;  // what his map site holds, by path
  Bytes own;                          // his own yard.pk3 (empty: none)
  bool server_sends = false, pure = false;
  bool opens_late = false;  // the window's files open once the join has begun (`+connect`)
  std::string allow = "1";  // his cl_allowdownload

  std::vector<std::string> said;
  std::string why;
  bool playing = false;
  Bytes level, level_after;  // what maps/yard.bsp reads as while he plays, and once he has left
  size_t asked = 0;          // the files his site served

  fs::path root() const { return fs::temp_directory_path() / folder; }
  fs::path here() const { return root() / "window" / "baseq3"; }
  bool heard(const std::string& part) const {
    for (const std::string& line : said)
      if (line.find(part) != std::string::npos) return true;
    return false;
  }
  std::string all() const {
    std::string out = why + "\n";
    for (const std::string& line : said) out += line + "\n";
    return out;
  }

  // False where no loopback socket opens (the test skipped). `first`: the folders are made.
  bool run(const Bytes& servers, bool first = true) {
    said.clear();
    std::string error;
    gn::FileServer web;
    if (!gn::file_server_open(
            web, gn::loopback_v4(0), {},
            [this](const std::string& path, Bytes& out) {
              const auto f = site.find(path);
              if (f != site.end()) out = f->second;
              return f != site.end();
            },
            error)) {
      ge::test::skip("no loopback TCP socket here: " + error);
      return false;
    }
    if (first) {
      ge::test::clear_dir(root());
      const Bytes pak = ge::vfs::write_stored_zip({{"vm/cgame.qvm", words("the client's game")},
                                                   {"vm/ui.qvm", words("the menus")},
                                                   {"maps/hall.bsp", floor_of(64)}});
      write_file(root() / "server" / "baseq3" / "pak0.pk3", pak);
      write_file(root() / "server" / "baseq3" / "yard.pk3", servers);
      write_file(here() / "pak0.pk3", pak);
      if (!own.empty()) write_file(here() / "yard.pk3", own);
    }
    gs::ServerConfig c;
    c.root = (root() / "server").string();
    c.map = "yard";
    c.created["sv_allowdownload"] = server_sends ? "1" : "0";
    c.created["sv_pure"] = pure ? "1" : "0";
    gn::SimNetwork net = gn::make_sim_network(1, {});
    gn::Transport port, mine;
    gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
    gn::open_sim_transport(mine, net, gn::sim_address(1, kPortQ3));
    gs::Server s;
    CHECK_MSG(gs::server_open(s, q3_dedicated_game(), c, &port, nullptr, error), error);
    if (s.state == nullptr) return false;

    gc::SearchPath files;
    const auto open_files = [&] {
      CHECK_MSG(gc::open_game_dir((root() / "window").string(), "", files, error,
                                  *gc::find_profile("q3")),
                error);
    };
    if (!opens_late) open_files();
    const auto level_now = [&files] {
      Bytes store;
      const auto got = gc::find_file(files, "maps/yard.bsp", store);
      return Bytes(got.begin(), got.end());
    };
    Remote remote;
    remote.game = [] { return net_module("q3"); };
    if (!opens_late) remote.packs_from = &files.vfs;
    remote.pure_files = &files.pure;
    remote.setting = [this](std::string_view name) {
      return name == "cl_allowdownload" ? allow : std::string();
    };
    remote.keep_pack = [&files](const std::string& name, std::span<const uint8_t> bytes,
                                std::string& no) {
      return keep_fetched_pack(files, name, bytes, no);
    };
    remote.shut_packs = [&files](const std::vector<bool>& shut) {
      ge::vfs::shut_sources(&files.vfs, shut);
    };
    JoinConfig cfg;
    cfg.name = "Windower";
    cfg.map_sources =
        "http://127.0.0.1:" + std::to_string(web.listener.local.port) + "/download/%m";
    remote_start(remote, mine, gn::sim_address(0, kPortQ3), cfg);
    if (opens_late) {
      open_files();
      remote.packs_from = &files.vfs;
    }
    playing = false;
    for (int f = 0; f < 8000 && remote.active && !playing; f++) {
      const int64_t before = s.now_us;
      gn::sim_advance(net, s.now_us);
      gn::file_server_step(web, double(s.now_us) / 1e6);
      // Real sockets under a simulated clock: a moment of real time a step.
      if (q3_remote(remote).sites.fetch.state == ge::shooter::MapRepoState::running)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      gs::server_frame(s);
      // The level is the window's to draw: what it lacked is in, or played without.
      playing =
          remote_step(remote, double(s.now_us - before) * 1e-6, said) == RemoteStep::new_level;
    }
    why = remote.why;
    level = level_now();
    remote_disconnect(remote);
    level_after = level_now();
    asked = web.stats.served;
    gs::server_close(s);
    return true;
  }
};

}  // namespace

TEST(a_q3_window_joins_with_the_servers_version_from_the_players_map_sites) {
  const Bytes mine = yard(64), theirs = yard(96);
  for (const bool pure : {false, true}) {
    for (const char* allow : {"1", "0"}) {  // his own sites are asked whatever the server may send
      Join j;
      j.folder = "ge_q3_map_version_sites";
      j.own = mine;
      j.site["download/yard"] = theirs;
      j.pure = pure;
      j.allow = allow;
      if (!j.run(theirs)) return;
      CHECK_MSG(j.playing && j.level == floor_of(96), j.all());
      CHECK_MSG(j.heard("Got the server's version of yard from http://127.0.0.1:"), j.all());
      // Kept beside his own, which is as it was and is read again once he has left.
      CHECK(read_file(j.here() / "yard.pk3") == mine && j.level_after == floor_of(64));
      CHECK(read_file(j.here() / (gc::map_version_name("yard", id_of(theirs)) + ".pk3")) == theirs);
      // The next time it is played at once.
      if (!j.run(theirs, false)) return;
      CHECK_MSG(j.playing && j.level == floor_of(96) && j.level_after == floor_of(64), j.all());
      CHECK(j.asked == 0);
      ge::test::clear_dir(j.root());
    }
  }
}

TEST(a_q3_servers_own_version_is_kept_beside_the_players) {
  const Bytes mine = yard(64), theirs = yard(96);
  Join j;
  j.folder = "ge_q3_map_version_sent";
  j.own = mine;
  j.server_sends = true;
  if (!j.run(theirs)) return;
  CHECK_MSG(j.playing && j.level == floor_of(96), j.all());
  CHECK(j.asked == 0 && read_file(j.here() / "yard.pk3") == mine && j.level_after == floor_of(64));
  ge::test::clear_dir(j.root());
}

TEST(a_q3_window_started_onto_a_checking_server_shows_it_the_packs_opened_since) {
  const Bytes same = yard(64);
  Join j;
  j.folder = "ge_q3_map_version_late";
  j.own = same;
  j.pure = true;
  j.opens_late = true;
  if (!j.run(same)) return;
  CHECK_MSG(j.playing && j.level == floor_of(64), j.all());
  ge::test::clear_dir(j.root());
}

TEST(a_q3_player_with_no_copy_gets_the_map_from_his_sites) {
  const Bytes theirs = yard(96);
  Join j;
  j.folder = "ge_q3_map_version_none";
  j.site["download/yard"] = theirs;
  if (!j.run(theirs)) return;
  CHECK_MSG(j.playing && j.level == floor_of(96), j.all());
  CHECK(read_file(j.here() / "yard.pk3") == theirs && j.level_after == floor_of(96));
  ge::test::clear_dir(j.root());
}

TEST(a_q3_player_is_told_what_to_do_when_nobody_has_the_servers_version) {
  const Bytes mine = yard(64);
  // His sites have a third version: passed over. His own copy is played, and he is told.
  Join j;
  j.folder = "ge_q3_map_version_nowhere";
  j.own = mine;
  j.site["download/yard"] = yard(128);
  if (!j.run(yard(96))) return;
  CHECK_MSG(j.playing && j.level == floor_of(64), j.all());
  CHECK_MSG(j.heard("None of your map sites (cl_map_sources) has the server's version of yard") &&
                j.heard("Ask the people who run the server"),
            j.all());
  // With no copy at all the join ends, and says where to put one.
  j.own.clear();
  if (!j.run(yard(96))) return;
  CHECK(!j.playing);
  CHECK_MSG(j.why.find("will not send baseq3/yard.pk3") != std::string::npos &&
                j.why.find("none of your map sites (cl_map_sources) has it") != std::string::npos &&
                j.why.find("put yard.pk3 in your baseq3 folder") != std::string::npos,
            j.why);
  ge::test::clear_dir(j.root());
}
