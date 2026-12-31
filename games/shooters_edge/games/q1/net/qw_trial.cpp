// One measured QuakeWorld session (qw_trial.hpp).
//
// voice: agent (a lab's harness: its errors land in the lab's report; docs/architecture.md § Player
// text).
//
// ge:summary The QuakeWorld trial: the mod, the server, the scripted clients and the report
// ge:keywords run_qw_trial trial_files digest server-kbps
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#include "shooters_edge/games/q1/net/qw_trial.hpp"

#include <cstring>

#include "net/sim_network.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"

namespace shooters_edge::net {

const char* const kTrialSkins[3] = {"base", "blue", "red"};

namespace {

constexpr int64_t kFrameUs = 13000;
constexpr uint16_t kClientPort = kPortClient;

uint64_t fold(uint64_t h, uint64_t v) {
  for (int i = 0; i < 8; i++) {
    h ^= (v >> (8 * i)) & 0xffu;
    h *= 1099511628211ull;
  }
  return h;
}

uint64_t fold_bytes(uint64_t h, const std::vector<uint8_t>& b) {
  for (uint8_t x : b) {
    h ^= x;
    h *= 1099511628211ull;
  }
  return h;
}

const char* mode_name(ClientExtMode m) {
  return m == ClientExtMode::lines ? "lines" : m == ClientExtMode::pext ? "pext" : "none";
}

}  // namespace

std::vector<ServedFile> trial_files() {
  std::vector<ServedFile> files;
  const char* names[2] = {"skins/blue.pcx", "skins/red.pcx"};
  const size_t sizes[2] = {5000, 2900};
  for (int f = 0; f < 2; f++) {
    ServedFile s;
    s.path = names[f];
    s.bytes.resize(sizes[f]);
    for (size_t i = 0; i < sizes[f]; i++)
      s.bytes[i] = static_cast<uint8_t>((i * 131 + static_cast<size_t>(f) * 17 + 7) & 0xff);
    files.push_back(std::move(s));
  }
  return files;
}

std::vector<ServedFile> trial_figure_files() {
  std::vector<ServedFile> files(4);
  files[0].path = "players/cyborg/tris.md2";
  files[1].path = "players/cyborg/oni911.pcx";
  files[2].path = "maps/arena.lit";  // asked for as lits/arena.lit
  files[3].path = "locs/arena.loc";
  for (size_t f = 0; f < files.size(); f++) {
    files[f].bytes.resize(3000 + f * 1700);
    for (size_t i = 0; i < files[f].bytes.size(); i++)
      files[f].bytes[i] = static_cast<uint8_t>((i * 37 + f * 91 + 3) & 0xff);
  }
  return files;
}

TrialReport run_qw_trial(const TrialOptions& opt) {
  TrialReport rep;
  rep.preset = opt.preset;
  gn::LinkConditions cond;
  if (!gn::conditions_preset(opt.preset, cond)) {
    rep.error = "run_qw_trial: no preset named " + opt.preset +
                "; next: one of lan, broadband, wifi, mobile, bad, awful";
    return rep;
  }
  if (opt.clients < 1 || opt.clients > 16) {
    rep.error = "run_qw_trial: clients must be 1..16; next: pass --clients=4";
    return rep;
  }
  ge::quakec::Progs progs;
  std::string error;
  if (!sv::build_test_mod(progs, error)) {
    rep.error = "run_qw_trial: " + error;
    return rep;
  }
  sv::QcServerOptions so;
  so.seed = opt.seed;
  so.loop.max_edicts = 1024;
  std::unique_ptr<sv::QcServer> qc = sv::make_qc_server(progs, so, error);
  if (!qc) {
    rep.error = "run_qw_trial: " + error;
    return rep;
  }
  const sv::RulesRunner rules = sv::qc_runner(std::move(qc));
  sv::MapSpec map;
  map.name = "arena";
  map.models = sv::arena_models();
  map.entities = sv::kArenaEntities;
  if (!rules.start(map, error)) {
    rep.error = "run_qw_trial: " + error;
    return rep;
  }

  gn::SimNetwork net = gn::make_sim_network(opt.seed, cond);
  const gn::Address server_at = gn::sim_address(0, kPortServer);
  auto st = std::make_unique<gn::Transport>();
  gn::open_sim_transport(*st, net, server_at);
  gn::Capture capture = gn::make_capture();
  if (opt.capture) st->capture = &capture;
  auto server = std::make_unique<QwServer>();
  ServerConfig cfg;
  cfg.files = trial_files();
  cfg.antilag = opt.antilag ? 2 : 0;  // every shot's line, as a mod that marks none needs
  cfg.seed = opt.seed;
  cfg.maxrate = opt.maxrate;
  cfg.native = opt.native;
  std::vector<ServedFile> figure_files = trial_figure_files();
  if (!opt.lit.empty()) figure_files[2].bytes = opt.lit;
  if (opt.figures) {
    // Read on demand, as a dedicated server reads its game folder, never preloaded.
    cfg.read_file = [&figure_files](const std::string& path, std::vector<uint8_t>* out) {
      for (const ServedFile& f : figure_files)
        if (f.path == path) {
          *out = f.bytes;
          return true;
        }
      return false;
    };
    cfg.list_files = [&figure_files] {
      std::vector<std::string> names;
      names.reserve(figure_files.size());
      for (const ServedFile& f : figure_files) names.push_back(f.path);
      return names;
    };
  }
  if (!qw_start(*server, rules, *st, cfg, error)) {
    rep.error = error;
    return rep;
  }

  const auto n = static_cast<size_t>(opt.clients);
  std::vector<std::unique_ptr<gn::Transport>> ct(n);
  std::vector<std::unique_ptr<QwClientEnd>> clients(n);
  for (size_t i = 0; i < n; i++) {
    ct[i] = std::make_unique<gn::Transport>();
    gn::open_sim_transport(*ct[i], net, gn::sim_address(static_cast<uint32_t>(i + 1), kClientPort));
    ClientConfig cc;
    cc.name = "client" + std::to_string(i + 1);
    cc.mode = static_cast<ClientExtMode>(i % 3);
    cc.skin = kTrialSkins[i % 3];
    cc.files = {"skins/base.pcx"};
    cc.seed = static_cast<int>(i) + 1;
    cc.qport = static_cast<uint16_t>(1000 + i);
    cc.topcolor = static_cast<int>(i % 14);
    cc.bottomcolor = static_cast<int>((i * 5) % 14);
    cc.fetch_lit = cc.fetch_locs = opt.figures;
    cc.native = opt.native;
    if (opt.figures && i == 0) {
      cc.model = "cyborg";
      cc.skin = "oni911";
    }
    clients[i] = std::make_unique<QwClientEnd>();
    client_start(*clients[i], *ct[i], server_at, cc, 0);
  }

  const auto frames = static_cast<int>(opt.seconds * 1e6 / kFrameUs);
  uint64_t h = 1469598103934665603ull;
  int64_t last_bytes = 0;
  for (int f = 0; f < frames; f++) {
    // Clients join a fifth of a second apart, so their signons overlap but do not coincide.
    const int64_t now = static_cast<int64_t>(f) * kFrameUs;
    gn::sim_advance(net, now);
    for (size_t i = 0; i < n; i++)
      if (now >= static_cast<int64_t>(i) * 200000) client_tick(*clients[i], now);
    qw_frame(*server, now);
    h = fold(h, sh::server_hash(rules->sv));
    if ((f + 1) % 77 == 0) {
      // The socket's bytes, so the native protocol's framing is counted as the wire carries it.
      const auto wire = static_cast<int64_t>(st->sent_bytes);
      rep.server_kbps.push_back(static_cast<double>(wire - last_bytes) * 8 / 1000.0 /
                                (77 * kFrameUs / 1e6));
      last_bytes = wire;
    }
  }
  rep.frames = frames;
  rep.seconds = frames * kFrameUs / 1e6;

  std::vector<ServedFile> files = trial_files();
  if (opt.figures) {
    files.insert(files.end(), figure_files.begin(), figure_files.end());
    files.push_back({"lits/arena.lit", figure_files[2].bytes});  // the light as the client keeps it
  }
  for (size_t i = 0; i < n; i++) {
    const QwClientEnd& c = *clients[i];
    TrialClient t;
    t.name = c.cfg.name;
    t.mode = mode_name(c.cfg.mode);
    t.stage = client_stage_name(c.stage);
    t.refused = c.refused;
    t.connect_s = c.connected_at;
    t.active_s = c.active_at;
    t.bytes_in = c.bytes_in;
    t.bytes_out = c.bytes_out;
    t.full_frames = c.full_frames;
    t.delta_frames = c.delta_frames;
    t.delta_misses = c.delta_misses;
    t.entities = c.entities_last;
    for (bool s : c.player_seen) t.players_seen += s ? 1 : 0;
    t.prints = static_cast<int64_t>(c.prints.size());
    t.chunks_oob = c.chunks_oob;
    for (const auto& [path, bytes] : c.downloaded)
      for (const ServedFile& sf : files)
        if (sf.path == path && sf.bytes == bytes) t.downloads++;
    t.files = static_cast<int>(c.downloaded.size());
    t.stats_health = c.stats[0];
    t.ext = describe_ext(c.ext);
    t.net = c.net;
    rep.clients.push_back(t);
    h = fold(h, static_cast<uint64_t>(c.stage));
    h = fold(h, static_cast<uint64_t>(c.bytes_in));
    h = fold(h, static_cast<uint64_t>(c.bytes_out));
    h = fold(h, static_cast<uint64_t>(c.full_frames));
    h = fold(h, static_cast<uint64_t>(c.delta_frames));
    h = fold(h, static_cast<uint64_t>(c.entities_last));
    for (int32_t s : c.stats) h = fold(h, static_cast<uint32_t>(s));
    for (const auto& [path, bytes] : c.downloaded) h = fold_bytes(h, bytes);
    for (const PlayerState& p : c.players) {
      uint32_t u[3];
      std::memcpy(u, &p.origin, sizeof u);
      for (uint32_t x : u) h = fold(h, x);
    }
  }
  rep.server = server->counts;
  for (const QwClient& c : server->clients) {
    rep.moves += static_cast<int64_t>(c.moves);
    rep.moves_unchecked += static_cast<int64_t>(c.moves_unchecked);
    rep.moves_bad_checksum += static_cast<int64_t>(c.moves_bad_checksum);
  }
  rep.lag_rewinds = server->lag_rewinds;
  rep.net_sent = static_cast<int64_t>(net.stats.sent);
  rep.net_lost = static_cast<int64_t>(net.stats.lost + net.stats.queue_dropped);
  rep.log = server->log;
  rep.native = opt.native;
  rep.wire_out = static_cast<int64_t>(st->sent_bytes);
  rep.wire_in = static_cast<int64_t>(st->received_bytes);
  for (size_t i = 0; i < n; i++)
    if (server->tunnel &&
        gn::tunnel_carried(*server->tunnel,
                           gn::sim_address(static_cast<uint32_t>(i + 1), kClientPort)))
      rep.native_joined++;
  h = fold(h, static_cast<uint64_t>(rep.server.bytes_out));
  h = fold(h, static_cast<uint64_t>(rep.server.bytes_in));
  rep.digest = h;
  if (opt.capture) rep.pcap = capture.bytes;
  rep.ok = true;
  return rep;
}

}  // namespace shooters_edge::net
