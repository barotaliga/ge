// Return to Castle Wolfenstein's packs (games/rtcw/net/rtcw_packs.hpp): which are the game's own,
// and what a match's server does about its players' packs: one with the server's own comes in, one
// with other client modules is put out, one that lacks an added pack is sent it, and the game's own
// are sent to nobody. The player is the window's own join. The shared ids, proofs and blocks are
// tests/gen3_packs_test.cpp's.
//
// ge:summary Tests of a Return to Castle Wolfenstein match's packs: checked, sent, never the game's
// ge:keywords rtcw packs sv_pure sv_allowdownload mp_bin unpure download stock-pack fs_game test
// ge:skill net gen3
#include <algorithm>
#include <deque>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_packs.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "temp_dir.hpp"
#include "vfs/zip.hpp"

namespace {

namespace br = ge::bsp;
namespace cn = shooters_edge::net;
namespace content = ge::classic::content;
namespace fs = std::filesystem;
namespace g3 = ge::gen3;
namespace gn = ge::net;
namespace gs = ge::server;

using Bytes = std::vector<uint8_t>;

Bytes text(std::string_view s) { return {s.begin(), s.end()}; }

// A zip of members kept as they are.
Bytes zip_of(const std::vector<std::pair<std::string, Bytes>>& members) {
  Bytes out, directory;
  const auto put = [](Bytes& to, std::initializer_list<std::pair<size_t, int>> fields) {
    for (const auto& [value, size] : fields)
      for (int i = 0; i < size; ++i) to.push_back(uint8_t(value >> (8 * i)));
  };
  for (const auto& [name, bytes] : members) {
    const size_t at = out.size(), sum = ge::vfs::crc32_of(bytes);
    put(out, {{0x04034b50, 4}, {20, 2}, {0, 4}, {0, 4}});
    put(out, {{sum, 4}, {bytes.size(), 4}, {bytes.size(), 4}, {name.size(), 2}, {0, 2}});
    out.insert(out.end(), name.begin(), name.end());
    out.insert(out.end(), bytes.begin(), bytes.end());
    put(directory, {{0x02014b50, 4}, {20, 2}, {20, 2}, {0, 4}, {0, 4}});
    put(directory, {{sum, 4}, {bytes.size(), 4}, {bytes.size(), 4}, {name.size(), 2}});
    put(directory, {{0, 4}, {0, 4}, {0, 4}, {at, 4}});
    directory.insert(directory.end(), name.begin(), name.end());
  }
  const size_t at = out.size();
  out.insert(out.end(), directory.begin(), directory.end());
  put(out, {{0x06054b50, 4}, {0, 4}, {members.size(), 2}, {members.size(), 2}});
  put(out, {{directory.size(), 4}, {at, 4}, {0, 2}});
  return out;
}

void keep(const fs::path& at, const Bytes& bytes) {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

Bytes hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi));
  for (const char* side : {"team_CTF_redplayer", "team_CTF_blueplayer"})
    world.entities.push_back({{{"classname", side}, {"origin", "0 0 24"}}});
  Bytes bytes;
  std::string why;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  return bytes;
}

const Bytes& modules() {
  static const Bytes pack = zip_of(
      {{"cgame_mp_x86.dll", text("the player's half")}, {"ui_mp_x86.dll", text("the menus")}});
  return pack;
}

// The added pack with the map: a few of the blocks a pack goes down in.
Bytes added(uint8_t salt = 7) {
  Bytes notes(g3::kSendBlock * 5 + 77);
  for (size_t i = 0; i < notes.size(); ++i) notes[i] = uint8_t(i * salt + (i >> 9));
  return zip_of({{"docs/notes.dat", notes}, {"maps/mp_hall.bsp", hall()}});
}

// One end of the wire.
struct End {
  std::deque<Bytes> mail;
  End* other = nullptr;
  gn::Address other_at;

  static bool send(void* ctx, const gn::Address& /*to*/, const uint8_t* data, size_t size) {
    static_cast<End*>(ctx)->other->mail.emplace_back(data, data + size);
    return true;
  }
  static int receive(void* ctx, uint8_t* buffer, size_t capacity, gn::Address& from) {
    End& end = *static_cast<End*>(ctx);
    if (end.mail.empty()) return -1;
    const Bytes first = std::move(end.mail.front());
    end.mail.pop_front();
    from = end.other_at;
    const size_t n = std::min(capacity, first.size());
    std::copy_n(first.begin(), n, buffer);
    return int(n);
  }
};

// A match's server in one folder and the window joined to it out of another.
struct Pair {
  fs::path root;
  End served, window;
  gn::Transport port, mine;
  gs::Server server;
  cn::Remote remote;
  content::SearchPath files;
  br::Map level;
  std::string heard;
  int levels = 0;

  explicit Pair(const char* name) : root(fs::temp_directory_path() / name) {
    ge::test::clear_dir(root);
    served.other = &window, window.other = &served;
    window.other_at = gn::loopback_v4(cn::kPortRtcw);
    served.other_at = gn::loopback_v4(cn::kPortRtcw + 1);
    // Both have the game itself, with the update's modules.
    for (const char* side : {"server", "player"}) {
      keep(root / side / "main" / "pak0.pk3", zip_of({{"docs/base.dat", text("the game")}}));
      keep(root / side / "main" / "mp_bin.pk3", modules());
    }
  }
  Pair(const Pair&) = delete;
  Pair& operator=(const Pair&) = delete;
  ~Pair() {
    if (server.state != nullptr) gs::server_close(server);
    ge::test::clear_dir(root);
  }
  void mounts() {
    std::string why;
    files = {};
    CHECK_MSG(content::open_game_dir((root / "player").string(), "", files, why,
                                     *content::find_profile("rtcw"), true),
              why);
  }
  bool serves(const std::string& mod = {}) {
    std::string why;
    CHECK(gn::open_pipe_transport(port, gn::DatagramPipe{End::send, End::receive, &served}));
    gs::ServerConfig c;
    c.root = (root / "server").string();
    c.mod = mod;
    c.map = "mp_hall";
    c.maxclients = 4;
    c.rules["sv_protocol"] = "classic";
    CHECK_MSG(gs::server_open(server, cn::rtcw_match_game(), c, &port, nullptr, why), why);
    return server.state != nullptr;
  }
  void joins() {
    mounts();
    std::string why;
    CHECK_MSG(br::read_bsp(hall(), &level, &why), why);
    CHECK(gn::open_pipe_transport(mine, gn::DatagramPipe{End::send, End::receive, &window}));
    remote.game = [] { return cn::net_module("rtcw"); };
    remote.packs_from = &files.vfs;
    remote.keep_pack = [this](const std::string& name, std::span<const uint8_t> bytes,
                              std::string&) {
      keep(root / "player" / name, {bytes.begin(), bytes.end()});
      mounts();
      return true;
    };
    cn::JoinConfig cfg;
    cfg.name = "Blazko";
    cn::remote_start(remote, mine, window.other_at, cfg);
  }
  void run(double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      const int64_t before = server.now_us;
      gs::server_frame(server);
      if (!remote.active) continue;
      std::vector<std::string> said;
      const cn::RemoteStep step =
          cn::remote_step(remote, double(server.now_us - before) * 1e-6, said);
      for (const std::string& line : said) heard += line + "\n";
      if (step == cn::RemoteStep::dropped) heard += remote.why + "\n";
      if (step != cn::RemoteStep::new_level) continue;
      ++levels;
      cn::net_module("rtcw")->remote_world(remote, &level);
    }
  }
  bool type(const std::string& line) { return cn::rtcw_match_game().console(server.state, line); }
  std::string said() {
    std::vector<std::string> lines;
    cn::rtcw_match_game().console_lines(server.state, lines);
    std::string all;
    for (const std::string& line : lines) all += line + "\n";
    return all;
  }
  cn::RtcwMpServerEnd& end() { return cn::rtcw_match_serve(server.state).host.end; }
  bool plays() {
    return remote.active && levels > 0 &&
           cn::rtcw_remote(remote).multi.join->end.stage == g3::ClientStage::active;
  }
  std::string told(std::string_view key) {
    return g3::packet_info_value(end().game.strings[size_t(g3::kCsSystemInfo)], key);
  }
};

bool has(const std::string& all, std::string_view part) {
  return all.find(part) != std::string::npos;
}

}  // namespace

// No server sends a pack that goes by a name of the game's own; anything else may be sent.
TEST(the_games_own_packs_are_known) {
  for (const char* name : {"main/pak0", "main/pak8", "main/sp_pak1", "main/SP_PAK4", "main/mp_pak0",
                           "main/mp_pak5", "main/mp_pak8", "Main/mp_bin"})
    CHECK_MSG(cn::rtcw_stock_pack(name), name);
  for (const char* name : {"main/pak9", "main/mp_pak9", "main/pak10", "main/mp_pakmaps0",
                           "main/mp_bin2", "mymod/pak0", "main/zz_custom", "pak0", "main", ""})
    CHECK_MSG(!cn::rtcw_stock_pack(name), name);
}

TEST(a_read_counts_unless_every_pack_is_read_alike) {
  for (const char* name : {"maps/mp_hall.bsp", "maps/mp_hall.script", "models/mapobjects/x.md3"})
    CHECK_MSG(cn::rtcw_pack_read_counts(name), name);
  for (const char* name : {"scripts/mp.shader", "scripts/mp.ARENA", "ui_mp/main.menu",
                           "levelshots/mp_hall.tga", "text/notes.txt", "autoexec.cfg"})
    CHECK_MSG(!cn::rtcw_pack_read_counts(name), name);
}

// What lies in `pak0` alone is the campaign's; the same map in another pack is a match's.
TEST(a_match_plays_none_of_the_campaign_s_maps) {
  Pair p("ge_rtcw_packs_campaign");
  const fs::path main = p.root / "server" / "main";
  keep(main / "pak0.pk3", zip_of({{"maps/cellar.bsp", hall()}, {"maps/yard.bsp", hall()}}));
  keep(main / "zz_yard.pk3", zip_of({{"maps/yard.bsp", hall()}}));
  keep(main / "zz_hall.pk3", added());
  if (!p.serves()) return;
  std::vector<std::string> maps;
  cn::rtcw_match_game().maps(p.server.state, maps);
  CHECK((maps == std::vector<std::string>{"mp_hall", "yard"}));
  p.said();
  CHECK(p.type("map cellar"));
  CHECK(has(p.said(), "\"cellar\" is one of the campaign's"));
  CHECK(has(cn::rtcw_match_game().status(p.server.state), "map=mp_hall "));
  CHECK(p.type("map yard"));
  CHECK(has(cn::rtcw_match_game().status(p.server.state), "map=yard "));
}

TEST(a_player_with_the_server_s_packs_comes_in) {
  Pair p("ge_rtcw_packs_same");
  keep(p.root / "server" / "main" / "hall.pk3", added());
  keep(p.root / "server" / "main" / "idle.pk3", zip_of({{"docs/idle.dat", text("not read")}}));
  keep(p.root / "player" / "main" / "hall.pk3", added());
  if (!p.serves()) return;
  CHECK(p.end().packs.pure && p.end().packs.sends);
  const std::string wanted = p.told("sv_referencedPakNames");
  CHECK_MSG(has(wanted, "main/hall") && has(wanted, "main/mp_bin"), wanted);
  CHECK_MSG(!has(wanted, "idle") && !has(wanted, "pak0"), wanted);
  p.joins();
  p.run(3);
  CHECK_MSG(p.plays(), p.heard);
  CHECK(p.end().unpure == 0 && p.end().packs_sent == 0);
}

TEST(a_player_with_other_client_modules_is_put_out_and_told_why) {
  Pair p("ge_rtcw_packs_other");
  keep(p.root / "server" / "main" / "hall.pk3", added());
  keep(p.root / "player" / "main" / "hall.pk3", added());
  keep(p.root / "player" / "main" / "mp_bin.pk3",
       zip_of({{"cgame_mp_x86.dll", text("one that sees through walls")},
               {"ui_mp_x86.dll", text("the menus")}}));
  if (!p.serves()) return;
  p.joins();
  p.run(3);
  CHECK(!p.plays() && p.end().unpure == 1);
  CHECK_MSG(has(p.heard, "checks game files"), p.heard);
  // The owner looks away from the next map on, and the same player comes in.
  CHECK(p.type("sv_pure 0"));
  CHECK(p.type("map mp_hall"));
  p.joins();
  p.run(3);
  CHECK_MSG(p.plays(), p.heard);
  CHECK(p.told("sv_pure") == "0");
}

TEST(a_player_who_lacks_the_added_pack_is_sent_it_and_comes_in) {
  Pair p("ge_rtcw_packs_sent");
  keep(p.root / "server" / "main" / "hall.pk3", added());
  if (!p.serves()) return;
  p.joins();
  p.run(6);
  CHECK_MSG(p.plays(), p.heard);
  CHECK_MSG(has(p.heard, "Fetched main/hall.pk3"), p.heard);
  CHECK(p.end().packs_sent == 1 && p.end().unpure == 0);
  std::ifstream in(p.root / "player" / "main" / "hall.pk3", std::ios::binary);
  CHECK(Bytes(std::istreambuf_iterator<char>(in), {}) == added());
}

TEST(the_game_s_own_packs_are_refused_whoever_asks) {
  Pair p("ge_rtcw_packs_own");
  keep(p.root / "server" / "main" / "hall.pk3", added());
  keep(p.root / "player" / "main" / "hall.pk3", added());
  if (!p.serves()) return;
  p.joins();
  p.run(3);
  CHECK_MSG(p.plays(), p.heard);
  for (const char* name : {"main/pak0.pk3", "MAIN/PAK0.PK3", "main/mp_bin.pk3"}) {
    p.said();
    cn::remote_command(p.remote, std::string("download ") + name);
    p.run(0.5);
    const std::string said = p.said();
    CHECK_MSG(has(said, "part of the game itself"), said);
  }
  CHECK(p.end().packs_sent == 0);
}

TEST(downloads_turned_off_hold_at_once_and_are_said) {
  Pair p("ge_rtcw_packs_off");
  keep(p.root / "server" / "main" / "hall.pk3", added());
  if (!p.serves()) return;
  CHECK(p.type("sv_allowdownload 0"));
  p.joins();
  p.run(3);
  CHECK(!p.plays() && p.end().packs_sent == 0);
  CHECK_MSG(has(p.heard, "does not send files"), p.heard);
}

TEST(without_the_modules_pack_nobody_is_checked_and_it_is_said_once) {
  Pair p("ge_rtcw_packs_unchecked");
  fs::remove(p.root / "server" / "main" / "mp_bin.pk3");
  keep(p.root / "server" / "main" / "hall.pk3", added());
  if (!p.serves()) return;
  CHECK(!p.end().packs.pure);
  CHECK(has(p.said(), "mp_bin.pk3"));
  CHECK(p.type("map mp_hall"));
  CHECK(!has(p.said(), "mp_bin.pk3"));
  p.joins();
  p.run(6);
  CHECK_MSG(p.plays(), p.heard);
}

TEST(a_mod_s_folder_and_all_its_packs_are_told) {
  Pair p("ge_rtcw_packs_mod");
  keep(p.root / "server" / "raid" / "looks.pk3", zip_of({{"docs/looks.dat", text("new")}}));
  keep(p.root / "server" / "main" / "hall.pk3", added());
  if (!p.serves("raid")) return;
  CHECK(p.told("fs_game") == "raid");
  CHECK(has(p.told("sv_referencedPakNames"), "raid/looks"));
}
