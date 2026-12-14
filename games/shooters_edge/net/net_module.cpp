// The game modules' network table's lookup (net_module.hpp); the rows are net_modules.cpp's.
//
// ge:summary The game modules' network table's lookup by id, and a module's state on a remote
// ge:keywords net-module module-table net_module
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/net/net_module.hpp"

#include <memory>
#include <utility>

#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

const NetModule* net_module(std::string_view id) {
  for (const NetModule* m : net_modules())
    if (id == m->id) return m;
  return nullptr;
}

void* remote_state(Remote& r, const NetModule& m) {
  for (const auto& [module, state] : r.module_states)
    if (module == &m) return state.get();
  r.module_states.emplace_back(&m, std::shared_ptr<void>(m.remote_new(), m.remote_free));
  return r.module_states.back().second.get();
}

JoinedEnd* joined_end(Remote& r) { return r.joined != nullptr ? r.joined->remote_end(r) : nullptr; }

const JoinedEnd* joined_end(const Remote& r) {
  return r.joined != nullptr ? r.joined->remote_end(const_cast<Remote&>(r)) : nullptr;
}

const NetModule* window_module(const Remote& r) { return r.game ? r.game() : nullptr; }

const NetModule* home_net_module() {
  const std::span<const NetModule* const> all = net_modules();
  return all.empty() ? nullptr : all.front();
}

void home_listen(client::ListenOptions& out) {
  if (const NetModule* home = home_net_module(); home != nullptr && home->listen.options != nullptr)
    home->listen.options(out);
}

void played_listen(const Remote& r, client::ListenOptions& out) {
  const NetModule* played = window_module(r);
  if (played == nullptr || played->listen.options == nullptr) played = home_net_module();
  client::ListenOptions own;
  if (played != nullptr && played->listen.options != nullptr) played->listen.options(own);
  out.game = own.game;
  out.door = own.door;
  out.save_text = own.save_text;
  out.load_text = own.load_text;
}

client::ListenOptions game_listen_options(std::string_view id) {
  client::ListenOptions out;
  if (const NetModule* m = net_module(id); m != nullptr && m->listen.options != nullptr)
    m->listen.options(out);
  return out;
}

void home_listen_commands(ge::console::Console& con, client::Listen& l, Remote& r) {
  if (const NetModule* home = home_net_module();
      home != nullptr && home->listen.commands != nullptr)
    home->listen.commands(con, l, r);
}

}  // namespace shooters_edge::net
