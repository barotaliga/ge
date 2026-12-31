// THE se-q3-proxy LAB: Quake III Arena over our proxy (engine/hops/proxy). The same match is played
// several times, one player's datagrams crossing a slow link each time: straight over it, and
// through a near and a far proxy that pass them as they are, pack each against the last one the
// other end holds, or code them with learned models; once more for a client on the engine's own
// link under the session, and with loss on the link, where the proxies repeat. What did the slow
// link carry each time, did the player get the same match, and what does a lossy link cost with
// and without the proxies?
//
//   --basedir=<install> --map=<name>   one of the game's own maps out of the player's packs
//                                      instead of the fixture's hall
//
// ge:summary The se-q3-proxy lab: a Quake III Arena match over the near and far proxy, in bytes
// ge:keywords lab q3 proxy near far pack code repeat slow-link loss bytes trial seproxy
// ge:skill net labs
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "hops/proxy/proxy.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"

namespace {

namespace gl = ge::lab;
namespace cn = shooters_edge::net;
namespace gn = ge::net;
namespace gs = ge::server;
namespace px = ge::proxy;
namespace fs = std::filesystem;
using ge::core::num::to_fixed;

// The fixture's hall as a map of the game's family in a scratch install, a place to start for each.
bool write_install(const fs::path& root, std::string& error) {
  namespace br = ge::bsp;
  br::Fixture hall = br::sample_fixture();
  for (const char* at : {"256 192 64", "700 256 64", "256 400 64", "600 120 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    hall.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  if (!br::write_bsp(hall, br::Family::v46, &bytes, &error)) return false;
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "baseq3" / "maps", ec);
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

struct Way {
  const char* name;
  bool proxied, pack, code;
  int repeat;
  bool native;  // the engine's link under the session, not the game's own protocol alone
  double loss;
};

struct Played {
  bool opened = false;
  std::string error;
  uint64_t snapshots = 0, thrown = 0;
  uint64_t game_up = 0, game_down = 0;  // the game's datagrams' bytes, the player's end
  uint64_t link_up = 0, link_down = 0;  // what the slow link carried
  // The snapshots as plain state (the player, every entity in its number's place), each as the
  // bytes that differ from the one before: what a hop that undid the game's coding could reach.
  uint64_t plain_down = 0;
  double in_after_s = -1;
  uint64_t match = 1469598103934665603ull;  // every snapshot's time and place, folded
  bool active = false, left = false;
  double ping = 0;
  std::vector<double> t_s, link_kb;
};

// The bytes of `now` that differ from `was`, two more for each run of them.
uint64_t differing(const std::vector<uint8_t>& now, const std::vector<uint8_t>& was) {
  uint64_t cost = 4;
  bool in_run = false;
  for (size_t i = 0; i < now.size(); i++) {
    const bool differs = now[i] != was[i];
    cost += differs ? 1 : 0;
    cost += differs && !in_run ? 2 : 0;
    in_run = differs;
  }
  return cost;
}

void fold(uint64_t& h, uint32_t v) {
  for (int i = 0; i < 4; i++) h = (h ^ ((v >> (8 * i)) & 0xff)) * 1099511628211ull;
}

// One match: two players straight on a clean network, the third over the slow link `way`.
Played play(const std::string& root, const std::string& map, uint32_t seed, double seconds,
            double from_s, double link_ms, const Way& way) {
  Played out;
  gs::ServerConfig c;
  c.root = root;
  c.map = map;
  c.hostname = "The lab's";
  c.maxclients = 8;
  c.seed = seed;
  gn::SimNetwork net = gn::make_sim_network(seed, {});
  const gn::Address at = gn::sim_address(0, cn::kPortQ3);
  gn::Transport port;
  gn::open_sim_transport(port, net, at);
  gs::Server server;
  const gs::ServerGame& game = cn::q3_dedicated_game();
  if (!gs::server_open(server, game, c, &port, nullptr, out.error) || server.state == nullptr)
    return out;
  out.opened = true;
  game.console(server.state, "fraglimit 0");
  game.console(server.state, "timelimit 0");

  // The slow link: straight, the far player's node 3 to the server; proxied, node 3 (the player
  // and the near proxy) to node 4 (the far proxy, beside the server).
  gn::LinkConditions slow;
  slow.latency_ms = link_ms;
  slow.loss = way.loss;
  gn::sim_set_path(net, 3, way.proxied ? 4u : 0u, slow);
  const gn::Address near_at = gn::sim_address(3, 30000), far_at = gn::sim_address(4, 30000);
  gn::Transport near_client, near_link, far_link;
  px::ProxyNear near;
  px::ProxyFar far;
  uint16_t next_up = 31000;
  if (way.proxied) {
    gn::open_sim_transport(near_client, net, near_at);
    gn::open_sim_transport(near_link, net, gn::sim_address(3, 30001));
    gn::open_sim_transport(far_link, net, far_at);
    px::ProxyConfig pc;
    pc.link.repeat = way.repeat;
    pc.link.pack = way.pack;
    pc.link.code = way.code;
    pc.allow = {at};
    pc.seed = 11;
    pc.name = "near";
    px::proxy_near_init(near, pc, near_client, near_link, far_at, at);
    pc.name = "far";
    pc.seed = 12;
    px::proxy_far_init(far, pc, far_link, [&net, &next_up](gn::Transport& t) {
      return gn::open_sim_transport(t, net, gn::sim_address(4, next_up++));
    });
  }

  struct Player {
    std::unique_ptr<cn::Q3Join> join = std::make_unique<cn::Q3Join>();
    gn::Transport port;
    int32_t snapshot_ms = 0;
  };
  std::vector<Player> players(3);
  for (size_t i = 0; i < players.size(); i++) {
    Player& p = players[i];
    gn::open_sim_transport(p.port, net, gn::sim_address(uint32_t(i + 1), cn::kPortQ3));
    cn::Q3ClientConfig cc;
    cc.info = std::string("\\name\\Player") + char('A' + i) + "\\rate\\25000\\snaps\\20";
    cc.packs = cn::q3_dedicated_serve(server.state).host.end.packs;
    const bool far_one = i == 2;
    cn::q3_join_start(*p.join, p.port, cc, far_one && way.proxied ? near_at : at,
                      far_one ? way.native : true, uint64_t{7} + uint64_t(i), server.now_us);
  }

  const auto link_bytes = [&](uint64_t& up, uint64_t& down) {
    const cn::Q3ClientEnd& end = players[2].join->end;
    up = end.bytes_out, down = end.bytes_in;
    if (!way.proxied) return;
    up = down = 0;
    for (const auto& k : near.clients) up += k->link.stats.bytes_out;
    for (const auto& s : far.sessions) down += s->link.stats.bytes_out;
  };
  const int64_t until = int64_t(seconds * 1e6), from = int64_t(from_s * 1e6);
  int64_t sampled_us = 0;
  bool counting = false;
  uint64_t up0 = 0, down0 = 0;
  Played before;
  const size_t one = sizeof(ge::classic::Q3EntityState);
  std::vector<uint8_t> plain(sizeof(ge::classic::Q3PlayerState) + 1024 * one), plain_was = plain;
  double ping_sum = 0;
  int ping_n = 0;
  while (server.now_us < until) {
    gn::sim_advance(net, server.now_us);
    if (way.proxied) {
      // What the link brought goes on to the player in this pass, not the next.
      px::proxy_near_update(near, server.now_us);
      px::proxy_far_update(far, server.now_us);
    }
    const int32_t now = int32_t(server.now_us / 1000);
    if (!counting && server.now_us >= from) {
      // Everyone is in by now: what came before is the joining, not the match.
      counting = true;
      const cn::Q3ClientEnd& end = players[2].join->end;
      before.snapshots = end.snapshots, before.thrown = end.snapshots_thrown;
      before.game_up = end.bytes_out, before.game_down = end.bytes_in;
      link_bytes(up0, down0);
      out.match = 1469598103934665603ull;
      out.plain_down = 0;
    }
    for (size_t i = 0; i < players.size(); i++) {
      Player& p = players[i];
      cn::Q3Join& j = *p.join;
      cn::q3_join_frame(j, server.now_us);
      for (const cn::Q3ClientEvent& e : j.end.events) {
        if (e.kind != cn::Q3ClientEvent::Kind::snapshot) continue;
        p.snapshot_ms = now;
        if (i != 2) continue;
        const cn::Q3Snapshot& s = j.end.stream.newest;
        fold(out.match, uint32_t(s.server_time));
        for (int k = 0; k < 3; k++) fold(out.match, uint32_t(int32_t(s.player.origin[k] * 8)));
        if (counting) ping_sum += j.end.ping_ms, ping_n++;
        if (out.in_after_s < 0 && !(s.flags & ge::gen3::kSnapNotActive))
          out.in_after_s = double(server.now_us) / 1e6;
        std::fill(plain.begin(), plain.end(), uint8_t{0});
        std::memcpy(plain.data(), &s.player, sizeof s.player);
        for (int k = 0; k < s.entity_count; k++) {
          const ge::classic::Q3EntityState& ent = j.end.stream.entity(s, k);
          if (ent.number >= 0 && ent.number < 1024)
            std::memcpy(plain.data() + sizeof s.player + size_t(ent.number) * one, &ent, one);
        }
        out.plain_down += differing(plain, plain_was);
        plain.swap(plain_was);
      }
      j.end.events.clear();
      if (j.end.stage >= cn::Q3ClientStage::primed)
        cn::q3_client_move(j.end, cn::q3_scripted_move(j.end, int(i), now, p.snapshot_ms, false),
                           now);
      cn::q3_join_flush(j, server.now_us);
    }
    if (way.proxied) {
      px::proxy_near_update(near, server.now_us);
      px::proxy_far_update(far, server.now_us);
    }
    gs::server_frame(server);
    if (way.proxied) {
      px::proxy_far_update(far, server.now_us);
      px::proxy_near_update(near, server.now_us);
    }
    if (counting && server.now_us - sampled_us >= 250000) {
      sampled_us = server.now_us;
      uint64_t up = 0, down = 0;
      link_bytes(up, down);
      out.t_s.push_back(double(server.now_us) / 1e6);
      out.link_kb.push_back(double(up + down - std::min(up + down, up0 + down0)) / 1000.0);
    }
  }
  const cn::Q3ClientEnd& end = players[2].join->end;
  out.snapshots = end.snapshots - before.snapshots;
  out.thrown = end.snapshots_thrown - before.thrown;
  out.game_up = end.bytes_out - before.game_up, out.game_down = end.bytes_in - before.game_down;
  link_bytes(out.link_up, out.link_down);
  out.link_up -= std::min(out.link_up, up0), out.link_down -= std::min(out.link_down, down0);
  out.active = end.stage == cn::Q3ClientStage::active;
  out.ping = ping_n > 0 ? ping_sum / ping_n : 0;
  out.left = true;
  for (const cn::Q3ServerSlot& slot : cn::q3_dedicated_serve(server.state).host.end.slots)
    if (slot.state == cn::Q3SlotState::active && slot.name == "PlayerC") out.left = false;
  if (way.proxied) px::proxy_far_close(far);
  gs::server_close(server);
  return out;
}

void run(gl::Lab& lab) {
  std::string error;
  std::string root = lab.arg("basedir");
  std::string map = lab.arg("map");
  const double seconds = lab.arg_num("seconds");
  const double link_ms = lab.arg_num("link-ms");
  const double from_s = lab.arg_num("from");
  const double loss = lab.arg_num("loss");
  fs::path scratch;
  if (root.empty()) {
    scratch = fs::temp_directory_path() / "ge_lab_se_q3_proxy";
    if (!write_install(scratch, error)) {
      lab.fail("se-q3-proxy: the fixture's map was not written: " + error,
               "next: read kits/bsp/write.hpp's `write_bsp`; skill: bsp");
      return;
    }
    root = scratch.string();
    map = "hall";
  }
  const auto seed = uint32_t(lab.arg_num("seed"));

  const std::vector<Way> ways = {
      {"straight over the slow link", false, false, false, 1, false, 0},
      {"the proxies, datagrams as they are", true, false, false, 1, false, 0},
      {"the proxies packing", true, true, false, 1, false, 0},
      {"the proxies coding", true, false, true, 1, false, 0},
      {"our link under the session, straight", false, false, false, 1, true, 0},
      {"our link under the session, the proxies coding", true, false, true, 1, true, 0},
      {"straight, the link losing", false, false, false, 1, false, loss},
      {"the proxies coding and sending twice, the link losing", true, false, true, 2, false, loss},
  };
  gl::LabTable table{
      "one player's match over the slow link, eight ways",
      {"way", "in the game after (s)", "snapshots", "ping (ms)", "game bytes up", "game bytes down",
       "link bytes up", "link bytes down", "link against straight",
       "snapshots as plain state, differing bytes", "the match"},
      {}};
  std::vector<Played> runs;
  gl::LineChart chart;
  chart.frame = {"WHAT THE SLOW LINK CARRIED", map + ", " + to_fixed(link_ms, 0) + " ms one way",
                 "seconds on the clock", "kilobytes so far, both ways"};
  chart.spikes = false;
  for (const Way& way : ways) {
    runs.push_back(play(root, map, seed, seconds, from_s, link_ms, way));
    const Played& r = runs.back();
    if (!r.opened) {
      lab.fail("se-q3-proxy: the server did not open: " + r.error,
               "next: point --basedir at the folder that holds the game's base folder and name "
               "one of its maps in --map; skill: classic");
      return;
    }
    // Each against the straight run of its own protocol and loss.
    const Played& base = way.native     ? runs[std::min<size_t>(4, runs.size() - 1)]
                         : way.loss > 0 ? runs[std::min<size_t>(6, runs.size() - 1)]
                                        : runs[0];
    const double share = double(r.link_up + r.link_down) /
                         double(std::max<uint64_t>(1, base.link_up + base.link_down));
    char folded[20];
    std::snprintf(folded, sizeof folded, "%016llx", static_cast<unsigned long long>(r.match));
    table.rows.push_back({way.name, to_fixed(r.in_after_s, 2), std::to_string(r.snapshots),
                          to_fixed(r.ping, 0), std::to_string(r.game_up),
                          std::to_string(r.game_down), std::to_string(r.link_up),
                          std::to_string(r.link_down), to_fixed(share * 100, 1) + "%",
                          std::to_string(r.plain_down), folded});
    const std::string key = std::string(1, char('a' + (runs.size() - 1)));
    lab.metric(key + ".link-bytes", double(r.link_up + r.link_down), "bytes");
    lab.metric(key + ".snapshots", double(r.snapshots), "count");
    lab.metric(key + ".thrown", double(r.thrown), "count");
    if (way.loss == 0) chart.traces.push_back({way.name, r.t_s, r.link_kb});
  }
  lab.table(table);

  bool all_in = true;
  for (const Played& r : runs) all_in = all_in && r.active && !r.left && r.snapshots > 20;
  const auto link = [&](size_t i) { return runs[i].link_up + runs[i].link_down; };
  lab.metric("same-match", runs[1].match == runs[0].match && runs[3].match == runs[0].match,
             "flag");
  if (!all_in)
    lab.fail("se-q3-proxy: a player over the slow link did not get in and stay",
             "next: read the table's snapshots, then engine/hops/proxy/proxy.hpp's sessions; "
             "skill: net");
  else if (runs[7].snapshots < runs[6].snapshots)
    lab.fail(
        "se-q3-proxy: over the losing link the proxies' repeats brought fewer snapshots "
        "than the straight link did",
        "next: read engine/hops/proxy/proxy.hpp's `LinkConfig::repeat` and the link's window; "
        "skill: net");
  // What the row asks first: do the proxies' packing and coding gain on this game's datagrams?
  lab.metric("packing-share", double(link(2)) / double(std::max<uint64_t>(1, link(1))), "ratio");
  lab.metric("coding-share", double(link(3)) / double(std::max<uint64_t>(1, link(1))), "ratio");
  lab.metric("plain-state-share",
             double(runs[0].plain_down) / double(std::max<uint64_t>(1, runs[0].game_down)),
             "ratio");

  if (!runs[0].t_s.empty())
    lab.shot({"link",
              chart.frame.title,
              "The bytes on the slow link, both ways, as the match goes: straight, and through "
              "the proxies as they are, packing and coding, for a client of the game's own "
              "protocol and for one on the engine's link.",
              "straight lines whose slopes are the byte rates: the proxied ones no lower than the "
              "straight ones, since this game's datagrams give packing nothing to find",
              {{"map", map}}},
             gl::to_picture(gl::line_chart(chart).plot));
  if (!scratch.empty()) {
    std::error_code ec;
    fs::remove_all(scratch, ec);
  }
}

const gl::LabSpec kSpec{
    "se-q3-proxy",
    gl::LabKind::sim,
    "game:shooters_edge",
    "engine/hops/proxy under a Quake III Arena match (games/shooters_edge/games/q3/net): the "
    "game's "
    "datagrams as they are, packed and coded over a slow link, and repeated over a lossy one",
    "net",
    "What does a Quake III Arena match cost a slow link straight and through the near and far "
    "proxy, do packing and coding gain on this game's datagrams, and what do repeats save on a "
    "link that loses?",
    {
        {"seed", "1", "the server's and the network's seed"},
        {"seconds", "10", "each match's length"},
        {"from", "5", "the second the counting starts at, everyone in"},
        {"link-ms", "40", "the slow link's latency, one way"},
        {"loss", "0.05", "the share the link loses in the two losing runs"},
        {"basedir", "", "an install whose packs hold --map (empty: the fixture's hall)"},
        {"map", "", "with --basedir: the map served"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
