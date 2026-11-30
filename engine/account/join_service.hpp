// SECURE JOINS on the account service (service.hpp; docs/accounts.md § Secure joins): the master
// hands out the connect tokens (net/token.hpp) a game's node checks, so a player joins a server's
// native protocol only with the master's word, and every packet after is sealed with keys the two
// ends alone hold.
//
// THE MASTER'S TOKEN KEY is derived from the service's seed (`derive_key`, "joinkeys"), so it
// survives a restart and is never stored. Each game server's HOST KEY is derived from it by the
// server's HOST ID, which is the server's own signing key folded to 64 bits (`join_host_id`), so a
// server can open the tokens made for it and no other server's, and it learns its key only by
// proving it holds that signing key.
//
//   host_key    server's key (32), its signature (64) over host_key_text(time_s), time_s
//               -> bytes: host id u64, host key (32)        (sealed: only the asker opens it)
//   join_token  ticket, host id u64 (8 bytes, little endian), protocol u32 (4 bytes)
//               -> bytes: the token as the client holds it (kTokenBytes), good for
//               kJoinTokenLife_us
// The token's client id is the account's, and its user bytes are the account's name (up to 32
// bytes, zero padded), so the server knows who joined without asking the master again. Its expiry
// is on the master's clock (Unix microseconds): the server's node sets `clock_offset_us` to the
// difference between its own clock and the Unix one.
//
//   join_run(svc, op, fields, now_us, out)            on the service
//   service_host_key(svc, server, id, key)            in process (a server that is its own master)
//   host_key_text(time_s), join_token_fields(...)     the asker's sides
//   join_host_read(bytes, id, key), join_token_read(bytes, token)
//
// ge:summary Secure joins: the master's connect tokens for a server's node, and each host's key
// ge:keywords secure-join connect-token host-key host-id join-token master native-protocol
// ge:keywords join_run service_host_key join_token_read
// ge:skill net
// ge:test tests/account_join_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "account/store.hpp"
#include "net/crypto.hpp"
#include "net/token.hpp"

namespace ge::account {

struct Service;
enum class Op : uint8_t;

// A server's key for secure native joins, as its accounts hold it (server/accounts.hpp): its host
// id and key under its master's token key, and the master's tag (its key's first 16 hex digits)
// a client checks its own master against. `ready` false: the master has not answered yet.
struct JoinKey {
  bool ready = false;
  uint64_t host_id = 0;
  net::Key key{};
  std::string tag;
};

constexpr int64_t kJoinTokenLife_us = 30000000;  // a token starts a handshake within 30 s
constexpr int64_t kHostKeySkew_s = 60;           // a host key ask's time against the master's

// The master's token key from the service's seed.
net::Key join_master_key(const net::Key& seed);
// A server's host id: its signing key folded to 64 bits (never 0).
uint64_t join_host_id(const net::Key& server);
// What a host key ask's signature covers.
std::string host_key_text(int64_t time_s);
// A join token ask's fields.
std::vector<std::string> join_token_fields(const std::vector<uint8_t>& ticket, uint64_t host_id,
                                           uint32_t protocol);

Answer join_run(Service& svc, Op op, const std::vector<std::string>& fields, int64_t now_us,
                std::vector<uint8_t>& out);

// A server's host id and key in process, for a server that is its own master.
void service_host_key(const Service& svc, const net::Key& server, uint64_t& id, net::Key& key);

// The answers' bytes; false when they are not one.
bool join_host_read(const std::vector<uint8_t>& bytes, uint64_t& id, net::Key& key);
bool join_token_read(const std::vector<uint8_t>& bytes, net::ConnectToken& token);

}  // namespace ge::account
