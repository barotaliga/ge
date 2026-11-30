// The accounts a server's logins ask (server/accounts.hpp).
//
// ge:summary The accounts a server's logins ask: its own service or a socket to its master
// ge:keywords server-accounts own-master account-link
// ge:skill net
// ge:test tests/server_login_test.cpp
#include "server/accounts.hpp"

#include "account/join_service.hpp"
#include "net/crypto.hpp"
#include "net/udp_socket.hpp"

namespace ge::server {

namespace gn = ge::net;

namespace {

// The master elsewhere's address and key and the server's own key, for the reports and the host
// key ask; `have` false when no key is set (`said` says what that leaves off).
bool open_master(ServerAccounts& a, ServerConfig& c, const std::string& dir, bool& have,
                 std::string& said, std::string& error) {
  have = false;
  if (c.login.key.empty()) {
    if (c.login.stats != 0)
      said = "match reports are off: set sv_accountkey to the master's key to send them";
    return true;
  }
  if (!gn::key_from_hex(c.login.key, a.master_key, error)) {
    error = "sv_accountkey: " + error + "; set it to the 64 hex digits the master prints";
    return false;
  }
  if (!gn::parse_address(c.login.master, a.master) &&
      !gn::resolve_ipv4(c.login.master, account::kAccountPort, a.master, &error)) {
    error = "sv_accountmaster " + c.login.master + " is not an address (" + error +
            "); set it to the master's host[:port]";
    return false;
  }
  if (a.master.port == 0) a.master.port = account::kAccountPort;
  gn::Key seed{};
  bool made = false;
  if (!account::load_or_make_key(dir + "/server.key", seed, made, error)) return false;
  a.server = gn::sign_keys(seed);
  gn::wipe(seed.data(), seed.size());
  have = true;
  return true;
}

// The host key ask's socket, and the key's tag; the ask itself starts in the update.
bool open_joins(ServerAccounts& a, ServerConfig& c, std::string& error) {
  gn::Address any;
  gn::parse_address("0.0.0.0:0", any);
  if (!gn::open_udp_transport(a.joins, any, &error)) {
    error = "cannot open a socket to ask the account master for the server's key on: " + error;
    return false;
  }
  a.joining = true;
  a.join.tag = gn::key_to_hex(a.master_key).substr(0, 16);
  c.join_key = &a.join;
  return true;
}

// The reports' half with a master elsewhere: a socket of their own.
bool open_reports(ServerAccounts& a, ServerConfig& c, std::string& said, std::string& error) {
  if (c.login.stats == 0) return true;
  gn::Address any;
  gn::parse_address("0.0.0.0:0", any);
  if (!gn::open_udp_transport(a.reports, any, &error)) {
    error = "cannot open a socket to send match reports on: " + error;
    return false;
  }
  a.reporting = true;
  c.account_signer = &a.server;
  said = "match reports go to " + gn::to_string(a.master) + ", signed with this server's key " +
         gn::key_to_hex(a.server.pub) + " (the master counts them once its owner trusts it)";
  return true;
}

}  // namespace

bool server_accounts_open(ServerAccounts& a, ServerConfig& c, const std::string& dir,
                          int64_t (*unix_us)(), std::string& said, std::string& error) {
  c.unix_us = unix_us;
  if (!c.login.master.empty()) {
    gn::Address any;
    gn::parse_address("0.0.0.0:0", any);
    if (!gn::open_udp_transport(a.link, any, &error)) {
      error = "cannot open a socket to ask the account master on: " + error;
      return false;
    }
    a.linked = true;
    c.account_link = &a.link;
    bool have = false;
    if (!open_master(a, c, dir, have, said, error) ||
        (have && (!open_joins(a, c, error) || !open_reports(a, c, said, error)))) {
      server_accounts_close(a);
      return false;
    }
    return true;
  }
  if (c.login.login == 0) return true;  // no accounts here, so no reports either
  const int port = c.login.port > 0 ? c.login.port : account::kAccountPort;
  gn::Address at;
  if (!gn::parse_address((c.ip.empty() ? "0.0.0.0" : c.ip) + ":" + std::to_string(port), at) ||
      !account::host_open(a.host, dir, at, account::HashCost{}, unix_us(), error)) {
    error = "sv_login is on and this server is its own account master, but " + error +
            ". Set sv_accountport to a free port, or sv_accountmaster to a master's address";
    return false;
  }
  a.hosted = true;
  said = "its own account master: " + std::to_string(a.host.svc.store.accounts.size()) +
         " accounts in " + dir + ", service on " + gn::to_string(at) + ", key " +
         gn::key_to_hex(account::service_key(a.host.svc));
  if (!a.host.warning.empty()) said += " (" + a.host.warning + ")";
  c.accounts = &a.host.svc;
  account::service_host_key(a.host.svc, account::service_key(a.host.svc), a.join.host_id,
                            a.join.key);
  a.join.tag = gn::key_to_hex(account::service_key(a.host.svc)).substr(0, 16);
  a.join.ready = true;
  c.join_key = &a.join;
  return true;
}

void server_accounts_update(ServerAccounts& a, int64_t unix_us) {
  if (a.hosted) account::host_update(a.host, unix_us);
  if (!a.joining || a.join.ready) return;
  if (!a.join_asking) {
    if (unix_us < a.join_next_us) return;
    const std::string text = account::host_key_text(unix_us / 1000000);
    const gn::Signature sig =
        gn::sign(a.server, reinterpret_cast<const uint8_t*>(text.data()), text.size());
    gn::Key fresh{};
    gn::os_random_bytes(fresh.data(), fresh.size());
    account::ask_start(a.join_ask, account::Op::host_key, a.master, a.master_key,
                       {std::string(a.server.pub.begin(), a.server.pub.end()),
                        std::string(sig.begin(), sig.end()), std::to_string(unix_us / 1000000)},
                       fresh, unix_us);
    gn::wipe(fresh.data(), fresh.size());
    a.join_asking = true;
  }
  account::ask_update(a.join_ask, a.joins, unix_us);
  gn::Address from;
  int got = 0;
  while ((got = gn::transport_receive(a.joins, a.buffer, sizeof a.buffer, from, unix_us)) >= 0)
    account::ask_read(a.join_ask, a.buffer, static_cast<size_t>(got), from);
  if (!a.join_ask.done) return;
  a.join_asking = false;
  const account::Reply& r = a.join_ask.reply;
  if (a.join_ask.answered && r.refusal == account::Refusal::none &&
      account::join_host_read(r.ticket, a.join.host_id, a.join.key)) {
    a.join.ready = true;
    a.join_said.clear();
    return;
  }
  a.join_said = a.join_ask.answered ? r.words : "the account master did not answer";
  a.join_next_us = unix_us + 60000000;  // asked again in a minute
}

void server_accounts_reports(ServerAccounts& a, const Server& s, int64_t unix_us) {
  if (s.matches_reported < a.reported) a.reported = 0;  // a new server: its count starts again
  const uint64_t fresh = s.matches_reported - a.reported;
  a.reported = s.matches_reported;
  const size_t n = fresh < s.reports.size() ? static_cast<size_t>(fresh) : s.reports.size();
  for (size_t i = s.reports.size() - n; i < s.reports.size(); i++) {
    const gn::MatchReport& r = s.reports[i];
    if (a.hosted && s.config.login.stats != 0) {
      const account::Taken t = account::service_report(a.host.svc, a.host.svc.keys.pub, r);
      a.taken++;
      a.counted += t == account::Taken::counted ? 1 : 0;
    } else if (a.reporting) {
      account::ReportAsk ask;
      if (account::report_ask_start(ask, a.master, a.master_key, a.server, r, unix_us))
        a.sending.push_back(std::move(ask));
      else
        a.lost++;
    }
  }
  if (!a.reporting) return;
  for (account::ReportAsk& ask : a.sending) account::report_ask_update(ask, a.reports, unix_us);
  gn::Address from;
  int got = 0;
  while ((got = gn::transport_receive(a.reports, a.buffer, sizeof a.buffer, from, unix_us)) >= 0)
    for (account::ReportAsk& ask : a.sending)
      if (account::report_ask_read(ask, a.buffer, static_cast<size_t>(got), from)) break;
  for (size_t i = 0; i < a.sending.size();) {
    const account::ReportAsk& ask = a.sending[i];
    if (!ask.done) {
      i++;
      continue;
    }
    if (ask.answered) {
      a.taken++;
      a.counted += ask.taken == account::Taken::counted ? 1 : 0;
    } else {
      a.lost++;
    }
    a.sending.erase(a.sending.begin() + static_cast<std::ptrdiff_t>(i));
  }
}

void server_accounts_close(ServerAccounts& a) {
  if (a.hosted) account::host_close(a.host);
  if (a.linked) gn::close_transport(a.link);
  if (a.reporting) gn::close_transport(a.reports);
  if (a.joining) gn::close_transport(a.joins);
  gn::wipe(a.join.key.data(), a.join.key.size());
  a.join = {};
  a.sending.clear();
  a.hosted = a.linked = a.reporting = a.joining = a.join_asking = false;
}

}  // namespace ge::server
