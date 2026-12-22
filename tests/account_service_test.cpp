// Tests: the account service (engine/account/service.hpp) on the simulated network: the key
// asked for, a sign-up, a sign-in's ticket checked offline, a code made and a game server's login
// ask spending it once, an ask lost and sent again answered the same (the account made once), a
// replayed ask useless to anyone else, an ask sealed to another key refused, no answer bigger
// than its ask.
//
// ge:summary Tests: the account service's sealed asks and answers on the simulated network
// ge:keywords test account service ask answer ticket code login replay resend sealed key
// ge:skill net testing
#include "account/service.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include "account/friends_service.hpp"
#include "account/matchmaker_service.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"

namespace ga = ge::account;
namespace gn = ge::net;

namespace {

constexpr int64_t kT0 = 1794500000ll * 1000000;
const gn::Address kServiceAt = gn::sim_address(1, ga::kAccountPort);
const gn::Address kClientAt = gn::sim_address(2, 5000);
const gn::Address kServerAt = gn::sim_address(3, 27500);

void counter_fresh(void* ctx, uint8_t* out, size_t size) {
  auto* n = static_cast<uint64_t*>(ctx);
  for (size_t i = 0; i < size; i++) out[i] = static_cast<uint8_t>((*n * 131 + i * 17) >> 1);
  (*n)++;
}

gn::Key key_of(uint8_t b) {
  gn::Key k{};
  for (size_t i = 0; i < k.size(); i++) k[i] = static_cast<uint8_t>(size_t{b} * 7 + i);
  return k;
}

struct World {
  gn::SimNetwork net = gn::make_sim_network(5, gn::LinkConditions{});
  gn::Transport service_port, client, server;
  ga::Service svc;
  uint64_t fresh_n = 1;
  int64_t now = kT0;
  size_t biggest_answer = 0;

  World() {
    gn::open_sim_transport(service_port, net, kServiceAt);
    gn::open_sim_transport(client, net, kClientAt);
    gn::open_sim_transport(server, net, kServerAt);
    ga::Store store;
    ga::store_init(store, ga::HashCost{8, 1});
    ga::ServiceConfig c;
    c.seed = key_of(1);
    ga::service_init(svc, c, std::move(store), service_port, counter_fresh, &fresh_n);
  }

  // Run an ask from `port` until it is done.
  ga::Ask ask(gn::Transport& port, ga::Op op, const std::vector<std::string>& fields,
              uint8_t fresh) {
    ga::Ask a;
    ga::ask_start(a, op, kServiceAt, ga::service_key(svc), fields, key_of(fresh), now);
    for (int i = 0; i < 100 && !a.done; i++) {
      ga::ask_update(a, port, now);
      now += 20000;
      gn::sim_advance(net, now);
      ga::service_update(svc, now);
      gn::sim_advance(net, now);
      uint8_t buf[gn::kMaxDatagram];
      gn::Address from;
      int n = 0;
      while ((n = gn::transport_receive(port, buf, sizeof buf, from, now)) >= 0) {
        if (static_cast<size_t>(n) > biggest_answer) biggest_answer = static_cast<size_t>(n);
        ga::ask_read(a, buf, static_cast<size_t>(n), from);
      }
    }
    return a;
  }
};

}  // namespace

TEST(service_key_is_asked_and_matches) {
  World w;
  ga::KeyAsk k;
  ga::key_ask_start(k, kServiceAt, w.now);
  for (int i = 0; i < 20 && !k.done; i++) {
    ga::key_ask_update(k, w.client, w.now);
    w.now += 20000;
    gn::sim_advance(w.net, w.now);
    ga::service_update(w.svc, w.now);
    gn::sim_advance(w.net, w.now);
    uint8_t buf[gn::kMaxDatagram];
    gn::Address from;
    int n = 0;
    while ((n = gn::transport_receive(w.client, buf, sizeof buf, from, w.now)) >= 0) {
      ga::key_ask_read(k, buf, static_cast<size_t>(n), from);
    }
  }
  CHECK(k.answered && k.key == ga::service_key(w.svc));
}

TEST(service_signs_up_signs_in_and_logs_a_classic_client_in_by_code) {
  World w;
  const ga::Ask made = w.ask(w.client, ga::Op::create, {"Niclas", "correct horse"}, 10);
  CHECK(made.answered && made.reply.refusal == ga::Refusal::none && made.reply.account == 1);
  CHECK(made.reply.code.size() == 19);  // the recovery code
  CHECK(w.ask(w.client, ga::Op::create, {"n1clas", "another one"}, 11).reply.refusal ==
        ga::Refusal::name_taken);

  const ga::Ask in = w.ask(w.client, ga::Op::sign_in, {"niclas", "correct horse"}, 12);
  CHECK(in.answered && in.reply.refusal == ga::Refusal::none && !in.reply.ticket.empty());
  ga::Ticket t;
  CHECK(ga::ticket_read(in.reply.ticket.data(), in.reply.ticket.size(), ga::service_key(w.svc),
                        w.now / 1000000, t) == ga::TicketCheck::ok);
  CHECK(t.account == 1 && t.name == "Niclas");

  const ga::Ask code = w.ask(w.client, ga::Op::code, {"Niclas", "correct horse"}, 13);
  CHECK(code.reply.refusal == ga::Refusal::none && code.reply.code.size() == 9);
  const ga::Ask login =
      w.ask(w.server, ga::Op::login, {"Niclas", code.reply.code, "10.0.0.7:27001"}, 14);
  CHECK(login.reply.refusal == ga::Refusal::none && login.reply.account == 1);
  CHECK(ga::ticket_read(login.reply.ticket.data(), login.reply.ticket.size(),
                        ga::service_key(w.svc), w.now / 1000000, t) == ga::TicketCheck::ok);
  // The code is spent: the same line again (a new ask) logs nobody in.
  const ga::Ask again =
      w.ask(w.server, ga::Op::login, {"Niclas", code.reply.code, "10.0.0.9:27001"}, 15);
  CHECK(again.reply.refusal == ga::Refusal::wrong && again.reply.ticket.empty());
  // The password is never a classic login.
  CHECK(w.ask(w.server, ga::Op::login, {"Niclas", "correct horse", "10.0.0.8:27001"}, 16)
            .reply.refusal != ga::Refusal::none);
  CHECK(w.biggest_answer <= ga::kAccountAskSize);
}

// A wrong secret holds the asker's address, and another port of it is the same address.
TEST(service_holds_an_address_whatever_its_port) {
  World w;
  w.ask(w.client, ga::Op::create, {"Niclas", "correct horse"}, 10);
  const auto login = [&](const char* name, const char* player, uint8_t seed) {
    return w.ask(w.server, ga::Op::login, {name, "aaaa-bbbb", player}, seed).reply.refusal;
  };
  CHECK(login("nobody", "10.0.0.7:27001", 11) == ga::Refusal::unknown);
  CHECK(login("noone", "10.0.0.7:27002", 12) == ga::Refusal::held);
  CHECK(login("noone", "10.0.0.8:27001", 13) == ga::Refusal::unknown);
}

TEST(service_answers_an_ask_sent_again_the_same_and_makes_the_account_once) {
  World w;
  gn::LinkConditions drop;
  drop.loss = 1.0;
  gn::sim_set_link(w.net, 1, 2, drop);  // every answer to the client lost
  ga::Ask a;
  ga::ask_start(a, ga::Op::create, kServiceAt, ga::service_key(w.svc), {"Rocket", "long enough"},
                key_of(20), w.now);
  for (int i = 0; i < 3; i++) {
    ga::ask_update(a, w.client, w.now);
    w.now += a.ask_us;
    gn::sim_advance(w.net, w.now);
    ga::service_update(w.svc, w.now);
  }
  CHECK(w.svc.stats.asks == 1 && w.svc.stats.resent == 2);
  CHECK(w.svc.store.accounts.size() == 1);
  // Someone who caught the ask sends it from elsewhere: the same answer, which only the asker
  // opens; no second account.
  ga::Ask thief;
  ga::ask_start(thief, ga::Op::create, kServiceAt, ga::service_key(w.svc),
                {"Rocket", "long enough"}, key_of(21), w.now);
  thief.datagram = a.datagram;
  w.ask(w.server, ga::Op::sign_in, {"x", "y"}, 22);  // let the clock run
  ga::ask_update(thief, w.server, w.now);
  w.now += 20000;
  gn::sim_advance(w.net, w.now);
  ga::service_update(w.svc, w.now);
  gn::sim_advance(w.net, w.now);
  uint8_t buf[gn::kMaxDatagram];
  gn::Address from;
  int n = gn::transport_receive(w.server, buf, sizeof buf, from, w.now);
  CHECK(n > 0);
  CHECK(!ga::ask_read(thief, buf, static_cast<size_t>(n), from) || !thief.answered);
  CHECK(w.svc.store.accounts.size() == 1);
}

TEST(service_refuses_an_ask_sealed_to_another_key) {
  World w;
  const gn::Key wrong = gn::sign_keys(key_of(99)).pub;
  ga::Ask a;
  ga::ask_start(a, ga::Op::create, kServiceAt, wrong, {"Rocket", "long enough"}, key_of(30), w.now);
  a.max_tries = 2;
  for (int i = 0; i < 40 && !a.done; i++) {
    ga::ask_update(a, w.client, w.now);
    w.now += 50000;
    gn::sim_advance(w.net, w.now);
    ga::service_update(w.svc, w.now);
  }
  CHECK(a.done && !a.answered);
  CHECK(w.svc.stats.refused == 2 && w.svc.store.accounts.empty());
}

TEST(service_trades_its_own_ticket_for_a_login_code) {
  World w;
  CHECK(w.ask(w.client, ga::Op::create, {"Niclas", "correct horse"}, 10).reply.refusal ==
        ga::Refusal::none);
  const ga::Ask in = w.ask(w.client, ga::Op::sign_in, {"niclas", "correct horse"}, 11);
  CHECK(!in.reply.ticket.empty());
  const std::string ticket(in.reply.ticket.begin(), in.reply.ticket.end());
  const ga::Ask code = w.ask(w.client, ga::Op::ticket_code, {ticket}, 12);
  CHECK(code.reply.refusal == ga::Refusal::none && code.reply.account == 1);
  CHECK(code.reply.code.size() == 9);
  // The code logs a classic client in once, as any login code does.
  const ga::Ask login =
      w.ask(w.server, ga::Op::login, {"Niclas", code.reply.code, "10.0.0.7:27001"}, 13);
  CHECK(login.reply.refusal == ga::Refusal::none && login.reply.account == 1);
  // A ticket changed by one byte, or signed by another key, gets nothing.
  std::string bent = ticket;
  bent[bent.size() - 1] = static_cast<char>(bent[bent.size() - 1] ^ 1);
  CHECK(w.ask(w.client, ga::Op::ticket_code, {bent}, 14).reply.refusal == ga::Refusal::wrong);
  ga::Ticket other = ga::ticket_issue(gn::sign_keys(key_of(9)), 1, "Niclas", w.now / 1000000);
  uint8_t buf[ga::kTicketMax];
  const size_t n = ga::ticket_write(other, buf, sizeof buf);
  CHECK(w.ask(w.client, ga::Op::ticket_code, {std::string(reinterpret_cast<char*>(buf), n)}, 15)
            .reply.refusal == ga::Refusal::wrong);
}

TEST(service_friends_ask_list_presence_and_invite_by_ticket) {
  World w;
  auto ticket_of = [&](const char* name, uint8_t fresh) {
    CHECK(w.ask(w.client, ga::Op::create, {name, "correct horse"}, fresh).reply.refusal ==
          ga::Refusal::none);
    const ga::Ask in = w.ask(w.client, ga::Op::sign_in, {name, "correct horse"}, fresh + 1);
    return std::string(in.reply.ticket.begin(), in.reply.ticket.end());
  };
  const std::string ann = ticket_of("Ann", 20), bob = ticket_of("Bob", 22),
                    cid = ticket_of("Cid", 24);
  // Ann asks Bob; Bob sees the ask; Bob asks back: friends.
  ga::Ask a = w.ask(w.client, ga::Op::friend_, {ann, "ask", "bob"}, 30);
  CHECK(a.reply.refusal == ga::Refusal::none && a.reply.code == "asked");
  CHECK(a.reply.words.find("Friend request sent to Bob") == 0);
  std::vector<ga::FriendRow> rows;
  bool more = true;
  CHECK(ga::friends_page_read(w.ask(w.client, ga::Op::friends, {bob, "0"}, 31).reply.ticket, rows,
                              more));
  CHECK(rows.size() == 1 && rows[0].kind == ga::FriendRowKind::asks_you && rows[0].name == "Ann" &&
        !more);
  CHECK(w.ask(w.client, ga::Op::friend_, {bob, "ask", "Ann"}, 32).reply.code == "made");
  // Bob says where he plays; Ann sees it on her list.
  CHECK(w.ask(w.client, ga::Op::presence,
              {bob, "playing", "shooters_edge", "203.0.113.4:27500", "dm4 duel"}, 33)
            .reply.refusal == ga::Refusal::none);
  CHECK(ga::friends_page_read(w.ask(w.client, ga::Op::friends, {ann, "0"}, 34).reply.ticket, rows,
                              more));
  CHECK(rows.size() == 1 && rows[0].kind == ga::FriendRowKind::friend_ && rows[0].name == "Bob");
  CHECK(rows[0].presence.state == ga::PresenceState::playing &&
        rows[0].presence.words == "dm4 duel");
  // Ann invites Bob; Bob reads it once. Cid, no friend, cannot invite.
  CHECK(w.ask(w.client, ga::Op::invite, {ann, "Bob", "shooters_edge", "203.0.113.9:27500", "2on2?"},
              35)
            .reply.words == "Invite sent to Bob.");
  CHECK(
      w.ask(w.client, ga::Op::invite, {cid, "Bob", "shooters_edge", "x", "hi"}, 36).reply.refusal ==
      ga::Refusal::unknown);
  std::vector<ga::InviteRow> inv;
  CHECK(ga::invites_read(w.ask(w.client, ga::Op::invites, {bob}, 37).reply.ticket, inv));
  CHECK(inv.size() == 1 && inv[0].from == "Ann" && inv[0].note == "2on2?");
  CHECK(ga::invites_read(w.ask(w.client, ga::Op::invites, {bob}, 38).reply.ticket, inv) &&
        inv.empty());
  // No such player; a bent ticket.
  CHECK(w.ask(w.client, ga::Op::friend_, {ann, "ask", "zed"}, 39).reply.words ==
        "There is no player called zed.");
  std::string bent = ann;
  bent[bent.size() - 1] = static_cast<char>(bent[bent.size() - 1] ^ 1);
  CHECK(w.ask(w.client, ga::Op::friends, {bent, "0"}, 40).reply.refusal == ga::Refusal::wrong);
  CHECK(w.biggest_answer <= ga::kAccountAskSize);  // no answer outgrows its ask
  CHECK(w.svc.friends.log.find("friend ask") != std::string::npos);
}

TEST(service_a_long_friends_list_comes_in_pages) {
  World w;
  ga::Friends& f = w.svc.friends;
  for (int i = 0; i < 40; i++) {
    ga::Fresh fr{};
    fr.fill(static_cast<uint8_t>(i + 1));
    char name[16];
    std::snprintf(name, sizeof name, "player%02d", i);
    const uint64_t id = ga::create(w.svc.store, name, "correct horse", w.now, fr).id;
    if (i == 0) continue;
    ga::friend_ask(f, 1, id);
    ga::friend_ask(f, id, 1);
  }
  const ga::Ask in = w.ask(w.client, ga::Op::sign_in, {"player00", "correct horse"}, 50);
  const std::string t(in.reply.ticket.begin(), in.reply.ticket.end());
  size_t seen = 0;
  bool more = true;
  for (int page = 0; more && page < 10; page++) {
    std::vector<ga::FriendRow> rows;
    CHECK(ga::friends_page_read(
        w.ask(w.client, ga::Op::friends, {t, std::to_string(page)}, static_cast<uint8_t>(51 + page))
            .reply.ticket,
        rows, more));
    CHECK(!rows.empty());
    seen += rows.size();
  }
  CHECK(seen == 39 && !more);
  CHECK(w.biggest_answer <= ga::kAccountAskSize);
}

// The matchmaker's ops: a server's signed offer of seats (`time_s` its clock).
std::vector<std::string> offer_fields(const gn::SignKeys& server, const char* mode, int seats,
                                      int64_t time_s) {
  const std::string text = ga::offer_text("se", mode, 27500, seats, time_s);
  const gn::Signature sig =
      gn::sign(server, reinterpret_cast<const uint8_t*>(text.data()), text.size());
  return {std::string(server.pub.begin(), server.pub.end()),
          std::string(sig.begin(), sig.end()),
          "se",
          mode,
          "27500",
          std::to_string(seats),
          std::to_string(time_s)};
}

TEST(service_matchmaker_queues_by_ticket_and_pairs_on_a_trusted_servers_offer) {
  World w;
  auto ticket_of = [&](const char* name, uint8_t fresh) {
    CHECK(w.ask(w.client, ga::Op::create, {name, "correct horse"}, fresh).reply.refusal ==
          ga::Refusal::none);
    const ga::Ask in = w.ask(w.client, ga::Op::sign_in, {name, "correct horse"}, fresh + 1);
    return std::string(in.reply.ticket.begin(), in.reply.ticket.end());
  };
  const std::string ann = ticket_of("Ann", 60), bob = ticket_of("Bob", 62);
  ga::QueueView v;
  ga::Ask a = w.ask(w.client, ga::Op::queue, {ann, "join", "se", "duel", ""}, 64);
  CHECK(a.reply.words.find("Looking for a game (0 s, within 100 points)") == 0);
  CHECK(ga::queue_read(a.reply.ticket, v) && v.state == ga::LookState::waiting);
  CHECK(w.ask(w.client, ga::Op::queue, {bob, "join", "se", "duel", ""}, 65).reply.refusal ==
        ga::Refusal::none);
  // An untrusted server's offer, and a trusted one's with a stale time, are refused.
  const gn::SignKeys server = gn::sign_keys(key_of(9));
  const int64_t now_s = w.now / 1000000;
  CHECK(w.ask(w.server, ga::Op::offer, offer_fields(server, "duel", 8, now_s), 66).reply.refusal ==
        ga::Refusal::wrong);
  ga::matches_trust(w.svc.matches, server.pub);
  CHECK(w.ask(w.server, ga::Op::offer, offer_fields(server, "duel", 8, now_s - 600), 67)
            .reply.refusal == ga::Refusal::wrong);
  std::vector<std::string> bent = offer_fields(server, "duel", 8, now_s);
  bent[5] = "64";  // more seats than it signed
  CHECK(w.ask(w.server, ga::Op::offer, bent, 68).reply.refusal == ga::Refusal::wrong);
  CHECK(w.ask(w.server, ga::Op::offer, offer_fields(server, "duel", 8, now_s), 69).reply.refusal ==
        ga::Refusal::none);
  a = w.ask(w.client, ga::Op::queue, {ann, "look", "se", "duel", ""}, 70);
  CHECK(ga::queue_read(a.reply.ticket, v));
  CHECK(v.state == ga::LookState::matched);
  CHECK(v.address == gn::to_string(kServerAt));  // the offer's own address, its port named
  CHECK(v.mine.size() == 1 && v.mine[0] == "Ann" && v.theirs.size() == 1 && v.theirs[0] == "Bob");
  CHECK(a.reply.words.find("Game found: duel against Bob on ") == 0);
  CHECK(w.biggest_answer <= ga::kAccountAskSize);
}

namespace {

gn::MatchReport report_of(uint64_t id) {
  gn::MatchReport r;
  r.id = id;
  r.game = "id1";
  r.mode = "1on1";
  r.map = "dm3";
  gn::ReportPlayer p;
  p.name = "Ann";
  p.account = 1;
  p.score = p.frags = 10;
  r.players = {p};
  return r;
}

// A report sent from the server's port until the service answers it.
ga::ReportAsk send_report(World& w, const gn::SignKeys& keys, const gn::MatchReport& r,
                          bool drop_first = false) {
  ga::ReportAsk a;
  CHECK(ga::report_ask_start(a, kServiceAt, ga::service_key(w.svc), keys, r, w.now));
  for (int i = 0; i < 200 && !a.done; i++) {
    ga::report_ask_update(a, w.server, w.now);
    w.now += 20000;
    gn::sim_advance(w.net, w.now);
    ga::service_update(w.svc, w.now);
    gn::sim_advance(w.net, w.now);
    uint8_t buf[gn::kMaxDatagram];
    gn::Address from;
    int n = 0;
    while ((n = gn::transport_receive(w.server, buf, sizeof buf, from, w.now)) >= 0) {
      if (drop_first) {  // the first answer is lost: the report goes again
        drop_first = false;
        continue;
      }
      ga::report_ask_read(a, buf, static_cast<size_t>(n), from);
    }
  }
  return a;
}

}  // namespace

TEST(service_a_trusted_server_s_report_counts_once_however_often_sent) {
  World w;
  const gn::SignKeys server = gn::sign_keys(key_of(9));
  ga::matches_trust(w.svc.matches, server.pub);
  const ga::ReportAsk a = send_report(w, server, report_of(5), true);
  CHECK(a.answered && a.taken == ga::Taken::counted);
  CHECK(a.tries >= 2);
  CHECK(w.svc.stats.reports >= 2);  // the report came twice
  CHECK(w.svc.matches.kept.size() == 1);
  CHECK(ga::totals_sum(w.svc.matches, 1, {}).matches == 1);
  CHECK(ga::totals_sum(w.svc.matches, 1, {.map = "dm3"}).frags == 10);
}

TEST(service_a_cheat_a_trusted_server_reports_bans_the_account_every_way_in) {
  World w;
  CHECK(w.ask(w.client, ga::Op::create, {"Ann", "correct horse"}, 10).reply.account == 1);
  const gn::SignKeys trusted = gn::sign_keys(key_of(9)), other = gn::sign_keys(key_of(8));
  ga::matches_trust(w.svc.matches, trusted.pub);
  gn::MatchReport r = report_of(6);
  r.start_s = w.now / 1000000;
  r.players[0].flagged = "off-range x40; worst score 80.0; out";
  // A server the owner has not listed bans nobody.
  CHECK(send_report(w, other, r).taken == ga::Taken::shown);
  CHECK(w.ask(w.client, ga::Op::sign_in, {"Ann", "correct horse"}, 11).reply.refusal ==
        ga::Refusal::none);
  // A trusted one does: no ticket, no code, no seat for the ban's length.
  r.id = 7;
  CHECK(send_report(w, trusted, r).taken == ga::Taken::counted);
  const ga::Ask in = w.ask(w.client, ga::Op::sign_in, {"Ann", "correct horse"}, 12);
  CHECK(in.reply.refusal == ga::Refusal::banned && in.reply.ticket.empty());
  CHECK_MSG(in.reply.words == "This account is banned for cheating. The ban ends in 14 days.",
            in.reply.words);
  CHECK(w.ask(w.client, ga::Op::code, {"Ann", "correct horse"}, 13).reply.refusal ==
        ga::Refusal::banned);
  // When it has run, Ann signs in again.
  w.now += (ga::kBanDays * 24 * 3600 + 60) * 1000000;
  CHECK(w.ask(w.client, ga::Op::sign_in, {"Ann", "correct horse"}, 14).reply.refusal ==
        ga::Refusal::none);
}

TEST(service_an_unlisted_server_s_report_is_shown_and_a_forged_one_refused) {
  World w;
  const gn::SignKeys server = gn::sign_keys(key_of(9));
  const ga::ReportAsk a = send_report(w, server, report_of(6));
  CHECK(a.answered && a.taken == ga::Taken::shown);
  CHECK(ga::totals_sum(w.svc.matches, 1, {}).matches == 0);
  // A report whose signature is not its server's: refused, never answered.
  ga::ReportAsk forged;
  CHECK(ga::report_ask_start(forged, kServiceAt, ga::service_key(w.svc), server, report_of(7),
                             w.now));
  forged.datagrams[0][5 + 32] ^= 1;
  forged.max_tries = 3;
  const uint64_t refused = w.svc.stats.refused;
  for (int i = 0; i < 50 && !forged.done; i++) {
    ga::report_ask_update(forged, w.server, w.now);
    w.now += 1000000;
    gn::sim_advance(w.net, w.now);
    ga::service_update(w.svc, w.now);
  }
  CHECK(!forged.answered);
  CHECK(w.svc.stats.refused > refused);
  CHECK(w.svc.matches.kept.size() == 1);
}

TEST(service_a_report_too_big_for_a_datagram_comes_in_pieces) {
  World w;
  const gn::SignKeys server = gn::sign_keys(key_of(9));
  ga::matches_trust(w.svc.matches, server.pub);
  // Sixteen players with sixty columns of big numbers: several datagrams' worth.
  gn::MatchReport r = report_of(8);
  for (int c = 0; c < 60; c++) r.columns.push_back("column_number_" + std::to_string(c));
  r.players.clear();
  for (int i = 0; i < 16; i++) {
    gn::ReportPlayer p;
    p.name = "player" + std::to_string(i);
    p.account = static_cast<uint64_t>(i) + 1;
    for (int c = 0; c < 60; c++) p.columns.push_back(int64_t{1000000} + c);
    r.players.push_back(p);
  }
  const ga::ReportAsk a = send_report(w, server, r, true);
  CHECK(a.datagrams.size() >= 2);
  for (const std::vector<uint8_t>& d : a.datagrams) CHECK(d.size() <= gn::kMaxDatagram);
  CHECK(a.answered && a.taken == ga::Taken::counted);
  CHECK(w.svc.matches.kept.size() == 1);
  CHECK(w.svc.pieces.empty());
  CHECK(ga::totals_sum(w.svc.matches, 16, {}).columns.at("column_number_59") == 1000059);
  // Pieces that never finish are dropped once they are a minute old.
  ga::ReportAsk half;
  r.id = 9;
  CHECK(ga::report_ask_start(half, kServiceAt, ga::service_key(w.svc), server, r, w.now));
  half.datagrams.pop_back();
  half.max_tries = 1;
  ga::report_ask_update(half, w.server, w.now);
  w.now += 20000;
  gn::sim_advance(w.net, w.now);
  ga::service_update(w.svc, w.now);
  CHECK(w.svc.pieces.size() == 1);
  CHECK(!send_report(w, server, report_of(10)).datagrams.empty());
  w.now += ga::kPiecingLife_us + 1;
  CHECK(send_report(w, server, r).answered);  // its own pieces, the stale ones dropped
  CHECK(w.svc.pieces.empty());
}
