// Tests: a server's accounts (engine/server/accounts.hpp) giving it the native protocol's host key
// for secure joins: a server that is its own master has it at once, one with a master elsewhere
// asks it on loopback and has the key the master would derive; with no master key set there is
// none, and the game's link takes anyone.
//
// ge:summary Tests: a server's host key for secure joins, in process and from a master elsewhere
// ge:keywords test server-accounts host-key secure-join join-key own-master
// ge:skill net testing
#include "server/accounts.hpp"

#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

#include "account/join_service.hpp"
#include "check.hpp"
#include "net/crypto.hpp"
#include "temp_dir.hpp"

namespace ga = ge::account;
namespace gn = ge::net;
namespace gs = ge::server;
namespace fs = std::filesystem;

namespace {

constexpr int64_t kT0 = 1794500000ll * 1000000;
int64_t g_now = kT0;
int64_t now_us() { return g_now; }

std::string fresh_dir(const char* name) {
  const fs::path p = fs::temp_directory_path() / name;
  ge::test::clear_dir(p);
  fs::create_directories(p);
  return p.string();
}

}  // namespace

TEST(a_server_that_is_its_own_master_has_its_host_key_at_once) {
  gs::ServerAccounts a;
  gs::ServerConfig c;
  c.login.login = 1;
  c.login.port = 47911;
  c.ip = "127.0.0.1";
  std::string said, error;
  CHECK_MSG(
      gs::server_accounts_open(a, c, fresh_dir("ge_server_accounts_own"), now_us, said, error),
      error);
  CHECK(c.join_key != nullptr && c.join_key->ready);
  if (c.join_key == nullptr) return;
  uint64_t id = 0;
  gn::Key key{};
  ga::service_host_key(a.host.svc, ga::service_key(a.host.svc), id, key);
  CHECK(c.join_key->host_id == id && c.join_key->key == key);
  CHECK(c.join_key->tag == gn::key_to_hex(ga::service_key(a.host.svc)).substr(0, 16));
  gs::server_accounts_close(a);
}

TEST(a_server_asks_its_master_elsewhere_for_its_host_key) {
  ga::Host master;
  gn::Address bind;
  CHECK(gn::parse_address("127.0.0.1:0", bind));
  std::string error;
  CHECK_MSG(ga::host_open(master, fresh_dir("ge_server_accounts_master"), bind, ga::HashCost{8, 1},
                          g_now, error),
            error);
  gs::ServerAccounts a;
  gs::ServerConfig c;
  c.login.master = gn::to_string(master.port.local);
  c.login.key = gn::key_to_hex(ga::service_key(master.svc));
  c.login.stats = 0;
  std::string said;
  CHECK_MSG(
      gs::server_accounts_open(a, c, fresh_dir("ge_server_accounts_linked"), now_us, said, error),
      error);
  CHECK(c.join_key != nullptr && !c.join_key->ready);
  if (c.join_key == nullptr) return;
  // The ask goes over real loopback sockets: each turn waits the 5 ms of real time it says passed,
  // so a loaded runner's datagrams arrive before the 2 s run out (tight turns did not wait).
  for (int i = 0; i < 400 && !c.join_key->ready; i++) {
    g_now += 5000;
    gs::server_accounts_update(a, g_now);
    ga::host_update(master, g_now);
    if (!c.join_key->ready) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  CHECK_MSG(c.join_key->ready, a.join_said);
  uint64_t id = 0;
  gn::Key key{};
  ga::service_host_key(master.svc, a.server.pub, id, key);
  CHECK(c.join_key->host_id == id && c.join_key->key == key);
  CHECK(c.join_key->tag == c.login.key.substr(0, 16));
  gs::server_accounts_close(a);
  ga::host_close(master);
}

TEST(a_server_with_no_master_key_has_no_host_key) {
  gs::ServerAccounts a;
  gs::ServerConfig c;
  c.login.master = "127.0.0.1:47912";
  c.login.stats = 0;
  std::string said, error;
  CHECK_MSG(
      gs::server_accounts_open(a, c, fresh_dir("ge_server_accounts_keyless"), now_us, said, error),
      error);
  CHECK(c.join_key == nullptr);
  gs::server_accounts_close(a);
}
