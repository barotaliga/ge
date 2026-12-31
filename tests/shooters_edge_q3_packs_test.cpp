// Quake III Arena's packs (games/q3/net/q3_packs.hpp): its own packs, the reads that make a pack
// used, a map pack kept beside its map, and the dedicated server on packs: a client proved and let
// in, one with other files dropped, one that lacks a pack sent it down the connection. The shared
// ids, proofs, claims and blocks are tests/gen3_packs_test.cpp's.
//
// ge:summary Tests of Quake III Arena's own packs, reads, map packs, the dedicated server's packs
// ge:keywords q3 packs pure proof claim judge download blocks window dedicated test
// ge:skill net shooter
#include <filesystem>
#include <fstream>

#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"
#include "shooters_edge/net/gen3_tv_packs.hpp"
#include "temp_dir.hpp"
#include "vfs/zip.hpp"

using namespace shooters_edge::net;

namespace {
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace gc = ge::classic;

struct Member {
  std::string name;
  std::vector<uint8_t> bytes;
};

// A zip of stored members: enough of the format for the reader.
std::vector<uint8_t> stored_zip(const std::vector<Member>& members) {
  std::vector<uint8_t> out, directory;
  const auto put = [](std::vector<uint8_t>& to, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; i++) to.push_back(uint8_t(v >> (8 * i)));
  };
  for (const Member& m : members) {
    const uint32_t at = uint32_t(out.size()), crc = ge::vfs::crc32_of(m.bytes);
    const uint32_t size = uint32_t(m.bytes.size()), name = uint32_t(m.name.size());
    put(out, 0x04034b50, 4);
    put(out, 20, 2), put(out, 0, 2), put(out, 0, 2), put(out, 0, 2), put(out, 0, 2);
    put(out, crc, 4), put(out, size, 4), put(out, size, 4), put(out, name, 2), put(out, 0, 2);
    out.insert(out.end(), m.name.begin(), m.name.end());
    out.insert(out.end(), m.bytes.begin(), m.bytes.end());
    put(directory, 0x02014b50, 4);
    put(directory, 20, 2), put(directory, 20, 2), put(directory, 0, 2), put(directory, 0, 2);
    put(directory, 0, 2), put(directory, 0, 2);
    put(directory, crc, 4), put(directory, size, 4), put(directory, size, 4);
    put(directory, name, 2), put(directory, 0, 2), put(directory, 0, 2), put(directory, 0, 2);
    put(directory, 0, 2), put(directory, 0, 4), put(directory, at, 4);
    directory.insert(directory.end(), m.name.begin(), m.name.end());
  }
  const uint32_t at = uint32_t(out.size()), count = uint32_t(members.size());
  out.insert(out.end(), directory.begin(), directory.end());
  put(out, 0x06054b50, 4);
  put(out, 0, 2), put(out, 0, 2), put(out, count, 2), put(out, count, 2);
  put(out, uint32_t(directory.size()), 4), put(out, at, 4), put(out, 0, 2);
  return out;
}

std::vector<uint8_t> text(std::string_view s) { return {s.begin(), s.end()}; }

void write_file(const fs::path& at, const std::vector<uint8_t>& bytes) {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

ge::gen3::PackList three_packs() {
  ge::gen3::PackList list;
  list.packs = {{"baseq3/arena", {0x11, 0x22}, 0, false, false, true, false},
                {"baseq3/pak1", {0x33}, 0, false, false, false, true},
                {"baseq3/pak0", {0x44, 0x55, 0x66}, 0, true, true, true, true}};
  for (ge::gen3::Pack& p : list.packs) p.id = ge::gen3::pack_id(p.sums);
  list.pure = true;
  return list;
}

}  // namespace

TEST(the_games_own_packs_are_its_base_paks_and_team_arenas) {
  CHECK(q3_stock_pack("baseq3/pak0") && q3_stock_pack("BaseQ3/PAK8"));
  CHECK(q3_stock_pack("missionpack/pak3") && !q3_stock_pack("missionpack/pak4"));
  CHECK(!q3_stock_pack("baseq3/pak9") && !q3_stock_pack("baseq3/arena") &&
        !q3_stock_pack("mod/pak0") && !q3_stock_pack("pak0"));
}

TEST(a_read_makes_its_pack_used_unless_every_pack_is_read_alike) {
  CHECK(q3_pack_read_counts("models/players/sarge/head.md3"));
  CHECK(q3_pack_read_counts("botfiles/bots/sarge_c.c"));
  for (const char* alike :
       {"scripts/base.shader", "scripts/arenas.txt", "my.CFG", "x.config", "scripts/bots.bot",
        "scripts/q3dm1.arena", "ui/main.menu", "levelshots/q3dm1.tga"})
    CHECK_MSG(!q3_pack_read_counts(alike), alike);
}

TEST(the_dedicated_server_proves_clients_drops_other_files_and_sends_a_missing_pack) {
  namespace br = ge::bsp;
  const fs::path base = fs::temp_directory_path() / "ge_q3_packs";
  ge::test::clear_dir(base);
  br::Fixture halls = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(spot);
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &map, &error), error);
  std::vector<uint8_t> rules(ge::gen3::kSendBlock * 5 + 77);
  for (size_t i = 0; i < rules.size(); i++) rules[i] = uint8_t(i * 7 + (i >> 9));
  const std::vector<uint8_t> pak0 =
      stored_zip({{"vm/cgame.qvm", text("the client's game")}, {"vm/ui.qvm", text("the menus")}});
  // The added pack holds the map, so the level uses it: a pack of the base folder the level
  // does not use is not asked of clients.
  const std::vector<uint8_t> arena =
      stored_zip({{"docs/house-rules.txt", rules}, {"maps/hall.bsp", map}});
  // The server's folder, a client's with the same packs, one that lacks the added pack, and
  // one whose game program is its own.
  write_file(base / "server" / "baseq3" / "pak0.pk3", pak0);
  write_file(base / "server" / "baseq3" / "arena.pk3", arena);
  write_file(base / "lacking" / "baseq3" / "pak0.pk3", pak0);
  write_file(base / "own" / "baseq3" / "pak0.pk3",
             stored_zip({{"vm/cgame.qvm", text("a game of its own")},
                         {"vm/ui.qvm", text("the menus")},
                         {"maps/hall.bsp", map}}));
  write_file(base / "own" / "baseq3" / "arena.pk3", arena);
  write_file(base / "server" / "baseq3" / "unused.pk3", stored_zip({{"docs/unused.txt", rules}}));

  const auto packs_under = [&](const char* folder) {
    gc::content::SearchPath files;
    std::string why;
    ge::gen3::PackList list;
    CHECK_MSG(gc::content::open_game_dir((base / folder).string(), "", files, why,
                                         *gc::content::find_profile("q3")),
              why);
    list.packs = q3_packs_mounted(files.vfs);
    ge::gen3::packs_want(list.packs, files.vfs, "hall");
    return list;
  };

  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, ports[3];
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  for (int i = 0; i < 3; i++)
    gn::open_sim_transport(ports[i], net, gn::sim_address(uint32_t(i + 1), kPortQ3));
  gs::ServerConfig c;
  c.root = (base / "server").string();
  c.map = "hall";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  c.created["sv_allowdownload"] = "1";  // the game's default sends nothing
  gs::Server server;
  CHECK_MSG(gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error), error);
  if (server.state == nullptr) return;
  Q3Serve& serve = q3_dedicated_serve(server.state);
  CHECK(serve.host.end.packs.pure && serve.host.end.packs.packs.size() == 3);
  for (const ge::gen3::Pack& p : serve.host.end.packs.packs)  // unused.pk3 is not the level's
    CHECK(p.wanted == (p.name != "baseq3/unused"));
  CHECK(serve.host.end.game.checksum_feed != 0);

  std::unique_ptr<Q3Join> joins[3];
  std::vector<Q3ClientEvent> events[3];
  int32_t next_move = 0;
  const auto run = [&](double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      const int32_t now = int32_t(server.now_us / 1000);
      gn::sim_advance(net, server.now_us);
      for (int i = 0; i < 3; i++) {
        if (!joins[i]) continue;
        Q3ClientEnd& end = joins[i]->end;
        q3_join_frame(*joins[i], server.now_us);
        events[i].insert(events[i].end(), end.events.begin(), end.events.end());
        end.events.clear();
        if (end.stage >= Q3ClientStage::primed && now >= next_move)
          q3_client_move(end, q3_scripted_move(end, 0, now, now, true), now);
        q3_join_flush(*joins[i], server.now_us);
      }
      if (now >= next_move) next_move = now + 10;
      gs::server_frame(server);
    }
  };
  const auto join = [&](int i, const char* name, const ge::gen3::PackList& packs,
                        decltype(Q3ClientConfig::packs_for) packs_for = {}) {
    joins[i] = std::make_unique<Q3Join>();
    Q3ClientConfig cc;
    cc.info = std::string("\\name\\") + name + "\\rate\\25000\\snaps\\20";
    cc.packs = packs;
    cc.packs_for = std::move(packs_for);
    q3_join_start(*joins[i], ports[i], cc, gn::sim_address(0, kPortQ3), false, uint16_t(7 + i),
                  server.now_us);
  };
  const auto last_of = [&](int i, Q3ClientEvent::Kind kind) -> std::string {
    for (size_t n = events[i].size(); n-- > 0;)
      if (events[i][n].kind == kind) return events[i][n].text.empty() ? "." : events[i][n].text;
    return {};
  };

  // The same packs: in the game.
  join(0, "Same", packs_under("server"));
  run(3);
  CHECK(joins[0]->end.stage == Q3ClientStage::active);
  // Its own game program: told why, and gone.
  join(1, "Own", packs_under("own"));
  run(3);
  CHECK(joins[1]->end.stage == Q3ClientStage::idle);
  CHECK_MSG(last_of(1, Q3ClientEvent::Kind::dropped).find("checks game files") != std::string::npos,
            last_of(1, Q3ClientEvent::Kind::dropped));
  CHECK(serve.host.end.unpure == 1);
  // A TV node's seat, told only where the game is installed: in, as anybody with the files is.
  join(1, "Seat", {}, [&](std::string_view system, ge::gen3::PackList& packs) {
    CHECK(gen3_told_mod(system).empty());
    gen3_seat_packs(kQ3PackGame, *gc::content::find_profile("q3"), (base / "server").string(),
                    system, packs);
  });
  run(3);
  CHECK(joins[1]->end.stage == Q3ClientStage::active && serve.host.end.unpure == 1);
  CHECK(gen3_told_mod("\\fs_game\\house") == "house");
  CHECK(gen3_told_mod("\\fs_game\\../secrets").empty());  // a server's word, never a way out

  // Lacking the added pack: it reads which, is refused the game's own, fetches the other, and
  // with it proves itself.
  ge::gen3::PackList lacking = packs_under("lacking");
  join(2, "Lacking", lacking);
  run(2);
  Q3ClientEnd& end = joins[2]->end;
  const std::vector<std::string> missing =
      q3_packs_missing(end.stream.game.strings[kQ3CsSystemInfo], lacking.packs);
  CHECK(missing.size() == 1 && missing[0] == "baseq3/arena.pk3");
  q3_client_fetch(end, "baseq3/pak0.pk3");
  run(2.5);
  CHECK_MSG(
      last_of(2, Q3ClientEvent::Kind::unfetched).find("part of the game") != std::string::npos,
      last_of(2, Q3ClientEvent::Kind::unfetched));
  q3_client_fetch(end, "baseq3/nothing.pk3");
  run(2.5);
  CHECK(last_of(2, Q3ClientEvent::Kind::unfetched).find("does not hold") != std::string::npos);
  q3_client_fetch(end, missing[0]);
  run(4);
  CHECK(last_of(2, Q3ClientEvent::Kind::fetched) == "baseq3/arena.pk3");
  CHECK(end.fetch.bytes == arena && serve.host.end.packs_sent == 1);
  write_file(base / "lacking" / "baseq3" / "arena.pk3", end.fetch.bytes);
  end.config.packs = packs_under("lacking");
  q3_client_command(end, "donedl");
  run(3);
  CHECK(end.stage == Q3ClientStage::active && joins[0]->end.stage == Q3ClientStage::active);

  // Told not to send, the server says so in words.
  CHECK(q3_dedicated_game().console(server.state, "sv_allowdownload 0"));
  CHECK(q3_dedicated_game().console(server.state, "map hall"));
  run(3);
  q3_client_fetch(end, "baseq3/arena.pk3");
  run(2.5);
  CHECK(last_of(2, Q3ClientEvent::Kind::unfetched).find("does not send files") !=
        std::string::npos);
  gs::server_close(server);
  ge::test::clear_dir(base);
}

TEST(a_map_pack_is_kept_beside_its_map) {
  // Told: the path beside the map, for our client alone to read.
  ge::gen3::PackList list = three_packs();
  list.map_pack = "maps/q3ctfx.pk3";
  std::string info;
  ge::gen3::packs_tell(list, info);
  CHECK(ge::gen3::packet_info_value(info, "sv_mapPack") == "maps/q3ctfx.pk3");
  // Fetched under its alias, ours keeps it beside the map; any other pack as it was asked for.
  CHECK(gen3_kept_pack_name(info, "Q3CTFx", "baseq3/maps-q3ctfx.pk3") == "baseq3/maps/q3ctfx.pk3");
  CHECK(gen3_kept_pack_name(info, "q3dm1", "baseq3/maps-q3ctfx.pk3") == "baseq3/maps-q3ctfx.pk3");
  CHECK(gen3_kept_pack_name(info, "q3ctfx", "baseq3/arena.pk3") == "baseq3/arena.pk3");
  CHECK(gen3_kept_pack_name("\\sv_pure\\0", "q3ctfx", "baseq3/maps-q3ctfx.pk3") ==
        "baseq3/maps-q3ctfx.pk3");
}

TEST(the_dedicated_server_plays_a_map_out_of_its_pack_and_sends_it_whole) {
  namespace br = ge::bsp;
  const fs::path base = fs::temp_directory_path() / "ge_q3_map_pack";
  ge::test::clear_dir(base);
  br::Fixture halls = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(spot);
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &map, &error), error);
  const std::vector<uint8_t> pak0 =
      stored_zip({{"vm/cgame.qvm", text("the client's game")}, {"vm/ui.qvm", text("the menus")}});
  // The map and its own picture in its pack beside it; nothing mounted holds the map.
  const std::vector<uint8_t> pack =
      stored_zip({{"maps/hall.bsp", map}, {"textures/hall/floor.tga", text("floor")}});
  write_file(base / "server" / "baseq3" / "pak0.pk3", pak0);
  write_file(base / "server" / "baseq3" / "maps" / "hall.pk3", pack);
  write_file(base / "lacking" / "baseq3" / "pak0.pk3", pak0);

  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, client_port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gn::open_sim_transport(client_port, net, gn::sim_address(1, kPortQ3));
  gs::ServerConfig c;
  c.root = (base / "server").string();
  c.map = "hall";
  c.maxclients = 2;
  c.rules["sv_protocol"] = "classic";
  c.created["sv_allowdownload"] = "1";
  gs::Server server;
  CHECK_MSG(gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error), error);
  if (server.state == nullptr) return;
  Q3Serve& serve = q3_dedicated_serve(server.state);
  const ge::gen3::PackList& told = serve.host.end.packs;
  CHECK(told.map_pack == "maps/hall.pk3" && !told.packs.empty());
  CHECK(!told.packs.empty() && told.packs.back().name == "baseq3/maps-hall" &&
        told.packs.back().wanted);

  gc::content::SearchPath files;
  CHECK_MSG(gc::content::open_game_dir((base / "lacking").string(), "", files, error,
                                       *gc::content::find_profile("q3")),
            error);
  ge::gen3::PackList lacking;
  lacking.packs = q3_packs_mounted(files.vfs);
  ge::gen3::packs_want(lacking.packs, files.vfs, "hall");
  Q3Join join;
  Q3ClientConfig cc;
  cc.info = "\\name\\Lacking\\rate\\25000\\snaps\\20";
  cc.packs = lacking;
  q3_join_start(join, client_port, cc, gn::sim_address(0, kPortQ3), false, 9, server.now_us);
  std::vector<Q3ClientEvent> events;
  int32_t next_move = 0;
  const auto run = [&](double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      const int32_t now = int32_t(server.now_us / 1000);
      gn::sim_advance(net, server.now_us);
      q3_join_frame(join, server.now_us);
      events.insert(events.end(), join.end.events.begin(), join.end.events.end());
      join.end.events.clear();
      if (join.end.stage >= Q3ClientStage::primed && now >= next_move) {
        q3_client_move(join.end, q3_scripted_move(join.end, 0, now, now, true), now);
        next_move = now + 10;
      }
      q3_join_flush(join, server.now_us);
      gs::server_frame(server);
    }
  };
  run(2);
  const std::string& system = join.end.stream.game.strings[kQ3CsSystemInfo];
  CHECK(ge::gen3::packet_info_value(system, "sv_mapPack") == "maps/hall.pk3");
  const std::vector<std::string> missing = q3_packs_missing(system, lacking.packs);
  CHECK(missing.size() == 1 && !missing.empty() && missing[0] == "baseq3/maps-hall.pk3");
  if (missing.empty()) return;
  q3_client_fetch(join.end, missing[0]);
  run(4);
  std::string said;
  for (const Q3ClientEvent& e : events) said += e.text + "; ";
  CHECK_MSG(join.end.fetch.bytes == pack && serve.host.end.packs_sent == 1, said);
  CHECK(gen3_kept_pack_name(system, "hall", missing[0]) == "baseq3/maps/hall.pk3");
  gs::server_close(server);
  ge::test::clear_dir(base);
}
