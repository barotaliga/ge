// The window's secure join (remote.hpp, `remote_token_step`): a sealed server's native offer
// answered with a connect token the account file's ticket buys from the server's own master, so
// the node connects; with no account at that master, the classic way.
//
// ge:summary The window buying a sealed server's connect token with its account before it joins
// ge:keywords secure-join join-token remote token_step sealed-node native-protocol
// ge:skill net
// ge:test tests/shooters_edge_qw_login_test.cpp
#include <filesystem>
#include <string>
#include <system_error>

#include "account/client_login.hpp"
#include "net/token.hpp"
#include "net/udp_socket.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/q1/net/q1_join.hpp"

namespace shooters_edge::net {

namespace {
int64_t unix_now(const RemoteLogin& l) { return l.unix_us != nullptr ? l.unix_us() : 0; }
}  // namespace

void remote_token_step(Remote& r) {
  JoinedEnd* joined = joined_end(r);
  if (joined == nullptr) return;
  NativeJoin* j = &joined->join;
  RemoteLogin* l = r.login ? r.login.get() : nullptr;
  if (!j->waiting || j->have || j->skip) {
    if (l != nullptr && l->join_asked && !j->waiting) {
      l->join_asked = false;  // the next offer asks again
      if (l->join_opened) gn::close_transport(l->join_own);
      l->join_opened = false;
    }
    return;
  }
  if (l == nullptr) {
    j->skip = true;
    return;
  }
  ge::account::ClientLogin& c = l->join;
  if (!l->join_asked) {
    l->join_asked = true;
    std::error_code ec;
    std::string why;
    if (!std::filesystem::exists(l->path, ec) ||
        !ge::account::client_login_load(c, l->path, unix_now(*l) / 1000000, why) ||
        !ge::account::client_login_fits(c, j->tag)) {
      j->skip = true;  // no account with this server's master: the classic way
      return;
    }
    if (l->link == nullptr && !l->join_opened) {
      std::string error;
      if (!gn::open_udp_transport(l->join_own, gn::ipv4(0, 0, 0, 0, 0), &error)) {
        j->skip = true;
        return;
      }
      l->join_opened = true;
    }
    gn::Key fresh{};
    if (l->fresh != nullptr)
      l->fresh(l->fresh_ctx, fresh.data(), fresh.size());
    else
      gn::os_random_bytes(fresh.data(), fresh.size());
    ge::account::client_join_ask(c, j->host_id, native_protocol(), fresh, unix_now(*l));
  }
  gn::Transport& link = l->link != nullptr ? *l->link : l->join_own;
  if (!ge::account::client_login_update(c, link, unix_now(*l))) return;
  if (c.step == ge::account::ClientLoginStep::code) {
    j->token = c.token;
    j->have = true;
  } else {
    j->skip = true;
  }
}

}  // namespace shooters_edge::net
