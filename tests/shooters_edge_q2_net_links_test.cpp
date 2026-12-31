// games/shooters_edge/games/q2/net: Quake II's live protocol over real links. A lossy link still
// plays; a client plays through two forwarders; the window joins a server of Quake II, walks and
// leaves; a recording of a server joined late plays; a client fetches what it lacks and ours keeps
// it in a partial of its pak, and a download cut short resumes; each client is sent only what it
// may see.
//
// ge:summary Test: Quake II's live protocol over links: loss, forwarders, the window, recordings,
// ge:summary downloads
// ge:keywords test q2 protocol-34 loss forwarder window join recording download resume partial
// ge:keywords visibility pvs
// ge:skill net shooter testing

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/cvar.hpp"
#include "hops/forward/forward.hpp"
#include "net/conditions.hpp"
#include "net/rendezvous.hpp"
#include "net/sim_network.hpp"
#include "net/tunnel.hpp"
#include "shooters_edge/classic/content/downloads.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q1/net/qw_wire.hpp"
#include "shooters_edge/games/q2/client/q2_record.hpp"
#include "shooters_edge/games/q2/net/q2_admin.hpp"
#include "shooters_edge/games/q2/net/q2_browse.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge_q2_rig.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/partial.hpp"
#include "vfs/search.hpp"
#include "vfs/unpack.hpp"

namespace {

namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace gn = ge::net;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
namespace fw = ge::forward;
using q2_rig::box;
using q2_rig::entity;
using q2_rig::hall;
using q2_rig::join;
using q2_rig::Rig;
using q2_rig::rig;
using q2_rig::run;

// The hall split in two by a wall at x 0, with visibility put in by hand: every open leaf west of
// the wall cluster 0, east of it cluster 1, and neither sees the other. A spawn and an item in
// each half.
std::shared_ptr<const br::Map> halls() {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-1024, -1024, -16, 1024, 1024, 0));
  m.push_back(box(-1040, -1024, -16, -1024, 1024, 256));
  m.push_back(box(1024, -1024, -16, 1040, 1024, 256));
  m.push_back(box(-1040, 1024, -16, 1040, 1040, 256));
  m.push_back(box(-1040, -1040, -16, 1040, -1024, 256));
  m.push_back(box(-8, -1024, 0, 8, 1024, 256));
  m.push_back(box(-1040, -1040, 256, 1040, 1040, 272));
  w.entities.push_back(entity(
      {{"classname", "info_player_deathmatch"}, {"origin", "-400 -400 24"}, {"angle", "0"}}));
  w.entities.push_back(entity(
      {{"classname", "info_player_deathmatch"}, {"origin", "400 400 24"}, {"angle", "180"}}));
  w.entities.push_back(entity({{"classname", "item_armor_body"}, {"origin", "-300 300 16"}}));
  w.entities.push_back(entity({{"classname", "item_armor_body"}, {"origin", "300 -300 16"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  for (br::Leaf& l : map->leaves) {
    const float mid = (l.mins[0] + l.maxs[0]) / 2;
    l.cluster = l.solid || (l.mins[0] < 0 && l.maxs[0] > 0) ? -1 : mid < 0 ? 0 : 1;
  }
  map->clusters = 2;
  map->row_bytes = 1;
  map->pvs = {1, 2};  // each half sees itself alone
  map->phs.clear();
  br::build_phs(map.get());
  return map;
}

// Whether a client's last frame held an entity within 16 units of (x, y) on the plan.
bool holds_near(const cn::Q2ClientEnd& c, float x, float y) {
  for (const auto& e : c.demo.state.entities)
    if (e.present && e.model != 0 &&
        (e.origin.x - x) * (e.origin.x - x) + (e.origin.y - y) * (e.origin.y - y) < 16.0f * 16.0f)
      return true;
  return false;
}

sh::MoveCmd forward(int /*tick*/) {
  sh::MoveCmd m;
  m.forward = 300;
  return m;
}
}  // namespace

TEST(a_lossy_link_still_plays) {
  auto r = rig({}, "bad");
  cn::Q2ClientConfig cfg;
  cfg.brain = forward;
  cn::Q2ClientEnd& c = join(*r, cfg);
  run(*r, 800);
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  CHECK(c.frames > 30);
  CHECK(r->server.clients[0].moves > 300);
}

TEST(a_client_plays_through_two_forwarders) {
  auto r = rig({});
  // Forwarders on nodes 20 and 21 (their upstream sockets from port 40000), the server on node 0.
  const gn::Address a = gn::sim_address(20, 30000), b = gn::sim_address(21, 30000);
  gn::Transport a_port, b_port;
  gn::open_sim_transport(a_port, r->net, a);
  gn::open_sim_transport(b_port, r->net, b);
  uint16_t next_up = 40000;
  auto opener = [&r, &next_up](uint32_t node) {
    return [&r, &next_up, node](gn::Transport& t) {
      return gn::open_sim_transport(t, r->net, gn::sim_address(node, next_up++));
    };
  };
  fw::Forward fa, fb;
  fw::ForwardConfig fc;
  fc.name = "first";
  fc.allow = {b};
  fc.seed = 1;
  fw::forward_init(fa, fc, a_port, opener(20));
  fc.name = "second";
  fc.allow = {gn::sim_address(0, cn::kPortQ2)};
  fc.seed = 2;
  fw::forward_init(fb, fc, b_port, opener(21));
  cn::Q2ClientConfig cfg;
  cfg.brain = forward;
  cfg.via = {a, b};
  cn::Q2ClientEnd& c = join(*r, cfg);
  for (int i = 0; i < 300; i++) {
    r->now += 13000;
    gn::sim_advance(r->net, r->now);
    fw::forward_update(fa, r->now);
    fw::forward_update(fb, r->now);
    cn::q2_client_tick(c, r->now);
    cn::q2_net_frame(r->server, r->now);
  }
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  CHECK(c.dial.state == fw::DialState::routed);
  CHECK(c.frames > 20);
  CHECK(r->server.clients[0].moves > 200);
  CHECK(r->server.clients[0].bad_checksums == 0);
  // The server sees the second forwarder, not the client.
  CHECK(gn::sim_node(r->server.clients[0].address) == 21);
  fw::forward_close(fa);
  fw::forward_close(fb);
}

TEST(the_window_joins_a_server_of_q2_and_plays) {
  auto r = rig({});
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) {  // it has every file
    return std::vector<uint8_t>{1};
  };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  CHECK(cn::q2_remote(remote).end != nullptr);
  std::vector<std::string> said;
  std::vector<std::string> heard;
  int frames = 0, levels = 0;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      const cn::RemoteStep got = cn::remote_step(remote, 0.0131, said);
      frames += got == cn::RemoteStep::frame ? 1 : 0;
      levels += got == cn::RemoteStep::new_level ? 1 : 0;
      for (const cl::DemoPrint& p : remote.demo.state.prints) heard.push_back(p.text);
      cn::q2_net_frame(r->server, r->now);
    }
  };
  steps(150);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  CHECK(levels == 1);
  CHECK(frames > 5);
  CHECK(remote.demo.state.map == "hall");
  CHECK(cn::remote_status(remote) == "playing on " + remote.server_name);
  CHECK(!said.empty() && said.back() == "playing on " + remote.server_name);
  // The drawn view is the hands' plus the server's turn: the spawn faced 0 or 180, the hands 0.
  const float yaw = remote.demo.state.angles.y;
  CHECK_MSG(yaw == 0 || std::abs(std::abs(yaw) - 180) < 0.1f, std::to_string(yaw));
  // The hands walk the player; frames come in between, drawn between the last two.
  const sh::Vec3f eye0 = remote.demo.state.eye;
  remote.hands.forward = 300;
  steps(150);
  const sh::Vec3f moved = remote.demo.state.eye - eye0;
  CHECK_MSG(sh::length(moved) > 100, "walked " + std::to_string(sh::length(moved)));
  CHECK_MSG(remote.lerped > 0, "nothing drawn between frames");
  // A weapon key goes as the game's own `use`, and an unknown word goes to the server.
  remote.hands.forward = 0;
  remote.hands.impulse = 2;
  steps(40);
  CHECK(remote.hands.impulse == 0);
  CHECK(cn::remote_rules_word(remote, "use Railgun"));
  steps(40);
  const auto heard_line = [&](const std::string& line) {
    return std::find(heard.begin(), heard.end(), line) != heard.end();
  };
  CHECK(heard_line("Out of item: Shotgun\n"));
  CHECK(heard_line("Out of item: Railgun\n"));
  // Leaving tells the server.
  cn::remote_disconnect(remote);
  CHECK(!remote.active && cn::q2_remote(remote).end == nullptr);
  steps(10);
  CHECK(cn::q2_net_clients(r->server) == 0);
}

TEST(a_q2_recording_s_size_is_said_in_decimal_units) {
  CHECK(cl::q2_demo_size(1) == "1 byte");
  CHECK(cl::q2_demo_size(999) == "999 bytes");
  CHECK(cl::q2_demo_size(12345) == "12 kB");
  CHECK(cl::q2_demo_size(1250000) == "1.2 MB");
  CHECK(cl::q2_demo_size(45600000) == "45 MB");
  CHECK(cl::q2_demo_size(2500000000) == "2.5 GB");
}

TEST(a_recording_of_a_q2_server_joined_late_plays_from_its_server_data) {
  // Recording begun well into the level still opens with the level's server data (the client
  // keeps the level from its start), and the file ends with Quake II's end block (length -1).
  auto r = rig({});
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27902));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      cn::remote_step(remote, 0.0131, said);
      cn::q2_net_frame(r->server, r->now);
    }
  };
  steps(150);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  const std::filesystem::path file =
      std::filesystem::temp_directory_path() / "ge_q2_joined_record.dm2";
  std::string error;
  CHECK_MSG(cn::remote_record_open(remote, file, error), error);
  ge::console::Console con{false};
  for (int i = 0; i < 6; i++) {  // the window's frames between the steps keep the file open
    steps(10);
    cn::remote_match_frame(remote, con, i);
  }
  const std::string line = cn::remote_record_close(remote, con, 0);
  CHECK_MSG(
      line.starts_with("Stopped demo (") && line.ends_with(").") && !line.ends_with("(0 bytes)."),
      line);
  // The same through gzip (`record -z`): the file a gzip stream of the same kind of recording.
  const std::filesystem::path packed = file.string() + ".gz";
  CHECK_MSG(cn::remote_record_open(remote, packed, error), error);
  steps(30);
  CHECK(cn::remote_record_close(remote, con, 0).starts_with("Stopped demo ("));
  {
    std::ifstream zin(packed, std::ios::binary);
    std::vector<uint8_t> zbytes((std::istreambuf_iterator<char>(zin)), {});
    zin.close();
    std::filesystem::remove(packed);
    CHECK(ge::vfs::wrapping_of(zbytes) == ge::vfs::Wrapping::gzip);
    ge::vfs::Unpacked plain;
    CHECK_MSG(ge::vfs::unpack_one(zbytes, plain, error), error);
    CHECK(plain.bytes.size() > 8 && plain.bytes.back() == 0xff);
  }
  std::ifstream in(file, std::ios::binary);
  std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
  in.close();
  std::filesystem::remove(file);
  CHECK(bytes.size() > 8);
  CHECK(bytes.size() > 4 && bytes[bytes.size() - 1] == 0xff && bytes[bytes.size() - 4] == 0xff);
  cl::Demo d;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  int frames = 0;
  for (cl::DemoRead got = cl::DemoRead::frame; got == cl::DemoRead::frame && frames < 1000;) {
    got = cl::next_frame(d, error);
    frames += got == cl::DemoRead::frame ? 1 : 0;
    CHECK_MSG(got != cl::DemoRead::error, error);
  }
  CHECK(d.state.map == "hall");
  CHECK_MSG(frames > 20, std::to_string(frames));
  cn::remote_disconnect(remote);
}

TEST(a_client_fetches_what_it_lacks_and_ours_keeps_it_in_its_archive) {
  // The server's pak1.pak holds the map and a skin; another skin is loose in its folder. Our
  // client lacks all three: it is told the packed files' archive, fetches each (the skin in
  // several pieces), keeps them in pak1.partial.pak and ends with the server's pak1.pak byte for
  // byte, the loose skin told no archive. A client that does not ask for archives (as a stock
  // client) is refused the packed map and gets the skins loose; both play on.
  std::string error;
  std::vector<uint8_t> pak;
  const std::vector<uint8_t> red(2500, 7), blue(300, 9);
  CHECK_MSG(ge::vfs::write_pak(
                {{"maps/hall.bsp", std::vector<uint8_t>(5000, 1)}, {"players/male/red.pcx", red}},
                &pak, &error),
            error);
  ge::vfs::SearchPath files;
  CHECK_MSG(ge::vfs::add_archive(&files, "pak1.pak", pak, "baseq2", &error), error);
  cn::Q2NetConfig cfg;
  cfg.read_file = [&files, &blue](const std::string& path, std::vector<uint8_t>* out) {
    if (path == "players/male/blue.pcx") {
      *out = blue;
      return true;
    }
    const ge::vfs::FileRef* f = ge::vfs::find(files, path);
    return f != nullptr && ge::vfs::read(files, *f, out, nullptr);
  };
  cfg.file_origin = [&files](const std::string& path, ge::vfs::ArchiveOrigin* out) {
    const ge::vfs::FileRef* f = ge::vfs::find(files, path);
    return f != nullptr && ge::vfs::archive_origin(files, *f, out);
  };
  auto r = rig(cfg);
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_q2_fetch";
  ge::test::clear_dir(dir);
  int told = 0, untold = 0;
  cn::Q2ClientConfig ours;
  ours.name = "ours";
  ours.fetch = true;
  ours.want = {"players/male/red.pcx", "players/male/blue.pcx"};
  ours.keep_file = [&](const std::string& path, const std::vector<uint8_t>& bytes,
                       const ge::vfs::ArchiveOrigin* origin) {
    if (origin == nullptr) {
      untold++;
      return;
    }
    told++;
    ge::vfs::Kept kept;
    std::string why;
    CHECK_MSG(ge::vfs::keep_in_partial(dir.string(), *origin, path, bytes, &kept, &why), why);
  };
  cn::Q2ClientConfig stock = ours;
  stock.name = "stock";
  stock.ask_origins = false;
  int stock_told = 0;
  stock.keep_file = [&stock_told](const std::string&, const std::vector<uint8_t>&,
                                  const ge::vfs::ArchiveOrigin* origin) {
    stock_told += origin != nullptr ? 1 : 0;
  };
  // allow_download_players 0: the map alone is fetched, the skins left lacking.
  cn::Q2ClientConfig picky = ours;
  picky.name = "picky";
  picky.allow.players = false;
  picky.keep_file = nullptr;
  cn::Q2ClientEnd& a = join(*r, ours);
  cn::Q2ClientEnd& b = join(*r, stock);
  cn::Q2ClientEnd& p = join(*r, picky);
  run(*r, 300);
  CHECK_MSG(p.stage == cn::ClientStage::active, p.refused);
  CHECK(p.downloaded.size() == 1 && p.downloaded.count("maps/hall.bsp") == 1);
  CHECK_MSG(a.stage == cn::ClientStage::active, a.refused);
  CHECK_MSG(b.stage == cn::ClientStage::active, b.refused);
  CHECK(a.downloaded.size() == 3 && a.downloads_refused == 0);
  CHECK(a.downloaded["players/male/red.pcx"] == red);
  CHECK_MSG(told == 2 && untold == 1, std::to_string(told) + " told, " + std::to_string(untold));
  std::ifstream in(dir / "pak1.pak", std::ios::binary);
  CHECK(std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {}) == pak);
  CHECK(!std::filesystem::exists(dir / "pak1.partial.pak"));
  CHECK(b.downloaded.size() == 2 && b.downloads_refused == 1 && stock_told == 0);
  CHECK(b.downloaded.count("maps/hall.bsp") == 0);
  ge::test::clear_dir(dir);
}

TEST(a_download_cut_short_is_resumed_from_what_is_held) {
  // A skin's first 1000 bytes held from before (as `<path>.tmp`): the client asks for the rest
  // from there, so it ends as the held bytes then the server's from 1000 on, and the held file
  // goes once it is whole. A client holding nothing gets every piece added as it comes (two of
  // them: pieces fill the packet), the first one begun afresh.
  const std::vector<uint8_t> red(2500, 7);
  cn::Q2NetConfig cfg;
  cfg.read_file = [&red](const std::string& path, std::vector<uint8_t>* out) {
    if (path != "players/male/red.pcx") return false;
    *out = red;
    return true;
  };
  auto r = rig(cfg);
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_q2_resume";
  ge::test::clear_dir(dir);
  std::filesystem::create_directories(dir / "players/male");
  {
    std::ofstream held(dir / "players/male/red.pcx.tmp", std::ios::binary);
    const std::vector<char> first(1000, 5);
    held.write(first.data(), std::streamsize(first.size()));
  }
  cn::Q2ClientConfig resumed;
  resumed.name = "resumed";
  resumed.fetch = true;
  resumed.want = {"players/male/red.pcx"};
  resumed.read_file = [](const std::string& path) {
    return path.starts_with("maps/") ? std::vector<uint8_t>(1, 1) : std::vector<uint8_t>{};
  };
  resumed.held = ge::classic::content::held_in_folder([&dir] { return dir.string(); });
  cn::Q2ClientConfig fresh = resumed;
  fresh.name = "fresh";
  int adds = 0, fresh_adds = 0;
  size_t added = 0;
  fresh.held.read = nullptr;
  fresh.held.add = [&](const std::string&, std::span<const uint8_t> bytes, bool first) {
    adds++;
    fresh_adds += first ? 1 : 0;
    added += bytes.size();
  };
  fresh.held.drop = nullptr;
  cn::Q2ClientEnd& a = join(*r, resumed);
  cn::Q2ClientEnd& b = join(*r, fresh);
  run(*r, 300);
  CHECK_MSG(a.stage == cn::ClientStage::active, a.refused);
  std::vector<uint8_t> want(1000, 5);
  want.insert(want.end(), red.begin() + 1000, red.end());
  CHECK(a.downloaded["players/male/red.pcx"] == want);
  CHECK(!std::filesystem::exists(dir / "players/male/red.pcx.tmp"));
  CHECK_MSG(b.stage == cn::ClientStage::active, b.refused);
  CHECK(b.downloaded["players/male/red.pcx"] == red);
  CHECK_MSG(adds == 2 && fresh_adds == 1 && added == red.size(),
            std::to_string(adds) + " adds, " + std::to_string(fresh_adds) + " fresh");
  ge::test::clear_dir(dir);
}

TEST(each_client_is_sent_only_what_it_may_see) {
  for (const bool cut : {true, false}) {
    cn::Q2NetConfig cfg;
    cfg.cut_to_view = cut;
    auto r = rig(cfg, "lan", halls());
    cn::Q2ClientConfig cc;
    cc.name = "eve";
    cn::Q2ClientEnd& a = join(*r, cc);
    cc.name = "bob";
    cn::Q2ClientEnd& b = join(*r, cc);
    run(*r, 200);
    for (const cn::Q2ClientEnd* c : {&a, &b}) {
      CHECK_MSG(c->stage == cn::ClientStage::active, c->refused);
      const bool in_west = c->demo.state.eye.x < 0;
      const bool in_east = c->demo.state.eye.x > 0;
      CHECK(in_west != in_east);
      const bool west_item = holds_near(*c, -300, 300), east_item = holds_near(*c, 300, -300);
      if (!cut) {
        CHECK(west_item && east_item);
      } else {
        CHECK_MSG(west_item == in_west,
                  "the west armour, seen from the " + std::string(in_west ? "west" : "east"));
        CHECK_MSG(east_item == in_east,
                  "the east armour, seen from the " + std::string(in_west ? "west" : "east"));
      }
    }
    int64_t kept_out = 0;
    for (const cn::Q2NetClient& sc : r->server.clients) kept_out += sc.wire.cut;
    CHECK_MSG((kept_out > 0) == cut, std::to_string(kept_out) + " entities kept out");
  }
}
