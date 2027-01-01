// The watcher (qw_watcher.hpp): a spectator's recording broadcast as it grows.
//
// ge:summary The watcher: the spectator's client recording fed to its broadcast every frame
// ge:keywords watcher spectator broadcast recording feed
// ge:skill net replay
// ge:test tests/shooters_edge_qw_watcher_test.cpp
#include "shooters_edge/games/q1/net/qw_watcher.hpp"

#include <span>
#include <string>

#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_metadata.hpp"

namespace shooters_edge::net {

namespace {

void feed(QwWatcher& w) {
  if (w.recording.bytes.size() <= w.fed) return;
  w.cast.append(std::span<const uint8_t>(w.recording.bytes).subspan(w.fed));
  w.fed = w.recording.bytes.size();
}

}  // namespace

void watcher_start(QwWatcher& w, gn::Transport& t, const gn::Address& server, ClientConfig cfg,
                   const ge::replay::Meta& meta, int64_t now_us) {
  cfg.spectator = true;
  w.camera = QwFollow{};
  // A server compares every joiner's player and eyes models with its own and tells everyone when
  // they differ. A watcher with no game files draws no players, so it names the ones
  // QuakeWorld ships, which its servers hold.
  if (!cfg.read_file || cfg.fetch_map_only) {
    cfg.extra_info.emplace_back("pmodel", "13845");
    cfg.extra_info.emplace_back("emodel", "6967");
  }
  if (w.follow) cfg.brain = [&w](int) { return follow_command(w.camera, w.client); };
  record_start(w.recording, false);
  w.fed = 0;
  w.ended = false;
  w.in_match = false;
  ge::replay::Meta m = {{"recorder", "watcher"}, {"server", gn::to_string(server)}};
  m.insert(m.end(), meta.begin(), meta.end());
  w.cast.start(client::kQwRecordedGame, m);
  client_start(w.client, t, server, cfg, static_cast<double>(now_us) / 1e6);
  w.client.record = &w.recording;
}

void watcher_tick(QwWatcher& w, int64_t now_us) {
  if (w.ended) return;
  if (w.follow) follow_tick(w.camera, w.client);
  client_tick(w.client, now_us);
  feed(w);
  // The signon (a map may be fetched in it) is no part of the match's time: it goes out with the
  // match's first second.
  w.in_match = w.in_match || w.client.stage == ClientStage::active;
  if (w.in_match) w.cast.clock(now_us / 1000);
  if (w.client.stage == ClientStage::dropped) watcher_stop(w);
}

void watcher_stop(QwWatcher& w) {
  if (w.ended) return;
  w.client.record = nullptr;
  record_stop(w.recording);
  feed(w);
  w.cast.finish({{"stage", client_stage_name(w.client.stage)},
                 {"frames", std::to_string(w.client.full_frames + w.client.delta_frames)}});
  w.ended = true;
}

}  // namespace shooters_edge::net
