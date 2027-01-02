// The games `sesv --scale` serves, put together (scale_games.hpp).
//
// ge:summary The games `sesv --scale` serves, defined: the rows gathered, the hub's words
// ge:keywords scale on-demand scale_games scale_hub sehub
// ge:skill net shooter
// ge:test tests/shooters_edge_scale_games_test.cpp
#include "shooters_edge/net/scale_games.hpp"

#include <vector>

#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::net {

const ge::server::ServerGame& scaled_server_game(const ge::server::ServerGame& game) {
  static const std::vector<ge::server::ScaleEntry> rows = [] {
    std::vector<ge::server::ScaleEntry> out;
    for (const NetModule* m : net_modules())
      if (m->scale != nullptr) out.push_back(m->scale());
    return out;
  }();
  static ge::server::ServerGame out;
  out = game;
  out.scale_games = rows.data();
  out.scale_count = static_cast<int>(rows.size());
  out.scale_hub = "sehub --http={port} --cfg={cfg} --server={servers} --download={careful}";
  out.scale_demo_tv = "setv --port={port} --web={web} --source=hub:{hub} --source-refresh=600";
  return out;
}

std::string native_ask_words() { return SE_OOB + native_challenge_ask(); }

std::string native_ask_words(const char* ask) {
  return std::string(SE_OOB) + ask + " " + offer_ask(kNativeVersion);
}

std::string gen3_ask_words() { return native_ask_words("getchallenge"); }

}  // namespace shooters_edge::net
