// Secure joins on the account service: the host key ask and the join token (join_service.hpp).
//
// ge:summary The host key and join token asks answered, and their answers read
// ge:keywords secure-join join-token host-key join_run token_make
// ge:skill net
// ge:test tests/account_join_test.cpp
#include "account/join_service.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string_view>

#include "account/matches.hpp"
#include "account/service.hpp"
#include "account/ticket.hpp"

namespace ge::account {

namespace {

Answer refuse(Refusal r, std::string words) {
  Answer a;
  a.refusal = r;
  a.words = std::move(words);
  return a;
}

void put_u64(std::vector<uint8_t>& out, uint64_t v) {
  for (int i = 0; i < 8; i++) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

uint64_t get_u64(const uint8_t* p) {
  uint64_t v = 0;
  for (int i = 0; i < 8; i++) v |= static_cast<uint64_t>(p[i]) << (8 * i);
  return v;
}

Answer host_key_run(Service& svc, const std::vector<std::string>& f, int64_t now_s,
                    std::vector<uint8_t>& out) {
  if (f.size() != 3 || f[0].size() != 32 || f[1].size() != 64)
    return refuse(Refusal::unknown, refusal_words(Refusal::unknown, 0));
  net::Key server{};
  std::memcpy(server.data(), f[0].data(), 32);
  net::Signature sig{};
  std::memcpy(sig.data(), f[1].data(), 64);
  const long long time_s = std::strtoll(f[2].c_str(), nullptr, 10);
  const std::string text = host_key_text(time_s);
  if (!net::sign_check(server, sig, reinterpret_cast<const uint8_t*>(text.data()), text.size()))
    return refuse(Refusal::wrong, "That ask is not signed by its server.");
  if (std::llabs(time_s - now_s) > kHostKeySkew_s)
    return refuse(Refusal::wrong, "That ask's time is not the master's. Check the server's clock.");
  uint64_t id = 0;
  net::Key key{};
  service_host_key(svc, server, id, key);
  put_u64(out, id);
  out.insert(out.end(), key.begin(), key.end());
  net::wipe(key.data(), key.size());
  return Answer{};
}

Answer join_token_run(Service& svc, const std::vector<std::string>& f, int64_t now_us,
                      std::vector<uint8_t>& out) {
  if (f.size() != 3 || f[1].size() != 8 || f[2].size() != 4)
    return refuse(Refusal::unknown, refusal_words(Refusal::unknown, 0));
  const int64_t now_s = now_us / 1000000;
  Ticket t;
  const auto* tb = reinterpret_cast<const uint8_t*>(f[0].data());
  const Account* me = nullptr;
  if (ticket_read(tb, f[0].size(), svc.keys.pub, now_s, t) == TicketCheck::ok)
    me = find(svc.store, t.account);
  if (me == nullptr || me->removed_s != 0)
    return refuse(Refusal::wrong, "That sign-in has run out. Sign in again.");
  if (me->blocked) return refuse(Refusal::blocked, refusal_words(Refusal::blocked, 0));
  if (const Ban* b = matches_ban(svc.matches, me->id, now_s)) {
    Answer a = refuse(Refusal::banned, "");
    a.id = me->id;
    a.wait_us = (b->until_s - now_s) * 1000000;
    a.words = refusal_words(a.refusal, a.wait_us);
    return a;
  }
  const auto* hb = reinterpret_cast<const uint8_t*>(f[1].data());
  const auto* pb = reinterpret_cast<const uint8_t*>(f[2].data());
  net::TokenGrant grant;
  grant.client_id = me->id;
  grant.host_id = get_u64(hb);
  grant.expire_us = now_us + kJoinTokenLife_us;
  std::memcpy(grant.user.data(), me->name.data(), std::min(me->name.size(), grant.user.size()));
  const uint32_t protocol = static_cast<uint32_t>(pb[0]) | static_cast<uint32_t>(pb[1]) << 8 |
                            static_cast<uint32_t>(pb[2]) << 16 | static_cast<uint32_t>(pb[3]) << 24;
  uint8_t random[net::kTokenRandomBytes];
  svc.fresh(svc.fresh_ctx, random, sizeof random);
  const net::ConnectToken token = net::token_make(svc.join_master, protocol, grant, random);
  net::wipe(random, sizeof random);
  out.resize(net::kTokenBytes);
  net::token_write(token, out.data());
  Answer a;
  a.id = me->id;
  return a;
}

}  // namespace

net::Key join_master_key(const net::Key& seed) { return net::derive_key(seed, "joinkeys", 0); }

uint64_t join_host_id(const net::Key& server) {
  const net::Key d =
      net::digest(std::string_view(reinterpret_cast<const char*>(server.data()), server.size()));
  const uint64_t id = get_u64(d.data());
  return id != 0 ? id : 1;
}

std::string host_key_text(int64_t time_s) { return "host_key\n" + std::to_string(time_s); }

std::vector<std::string> join_token_fields(const std::vector<uint8_t>& ticket, uint64_t host_id,
                                           uint32_t protocol) {
  std::string host(8, '\0'), proto(4, '\0');
  for (int i = 0; i < 8; i++) host[size_t(i)] = static_cast<char>(host_id >> (8 * i));
  for (int i = 0; i < 4; i++) proto[size_t(i)] = static_cast<char>(protocol >> (8 * i));
  return {std::string(ticket.begin(), ticket.end()), host, proto};
}

Answer join_run(Service& svc, Op op, const std::vector<std::string>& fields, int64_t now_us,
                std::vector<uint8_t>& out) {
  out.clear();
  return op == Op::host_key ? host_key_run(svc, fields, now_us / 1000000, out)
                            : join_token_run(svc, fields, now_us, out);
}

void service_host_key(const Service& svc, const net::Key& server, uint64_t& id, net::Key& key) {
  id = join_host_id(server);
  key = net::host_key(svc.join_master, id);
}

bool join_host_read(const std::vector<uint8_t>& bytes, uint64_t& id, net::Key& key) {
  if (bytes.size() != 8 + key.size()) return false;
  id = get_u64(bytes.data());
  std::memcpy(key.data(), bytes.data() + 8, key.size());
  return id != 0;
}

bool join_token_read(const std::vector<uint8_t>& bytes, net::ConnectToken& token) {
  if (bytes.size() != net::kTokenBytes) return false;
  net::token_read(bytes.data(), token);
  return true;
}

}  // namespace ge::account
