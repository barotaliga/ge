// The window joined to a server (remote.hpp).
//
// ge:summary The window joined to a server: the QuakeWorld client driven by hands, drawn as a demo
// ge:keywords remote_connect remote_step remote_disconnect remote_status
// ge:skill net shooter
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/classic/teleporters.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <utility>

#include "net/crypto.hpp"
#include "net/net_commands.hpp"
#include "net/rendezvous.hpp"
#include "net/udp_socket.hpp"
#include "shooter/speedjump_assist.hpp"
#include "shooters_edge/net/download_cvars.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/remote_rulesets.hpp"
#include "shooters_edge/q1/net/qw_remote_macros.hpp"
#include "shooters_edge/q1/net/qw_remote_predict.hpp"

namespace shooters_edge::net {

namespace {

// The game's id in a presence (the game CLI's Spec::game), so a friend's list names it.
constexpr const char* kPresenceGame = "shooters_edge";

// The folder the ranked games' ladders are kept under, whichever game is played.
constexpr const char* kLadderFolder = "id1";

int64_t unix_now(const RemoteLogin& l) { return l.unix_us != nullptr ? l.unix_us() : 0; }

void login_close(RemoteLogin& l) {
  if (l.opened) gn::close_transport(l.own);
  l.opened = false;
}

// Leaving: friends told the player is offline, and the presence socket closed.
void presence_close(RemoteLogin& l) {
  if (l.presence.started) {
    gn::Transport& link = l.link != nullptr ? *l.link : l.presence_own;
    if (l.link != nullptr || l.presence_opened)
      ge::account::client_presence_leave(l.presence, link, unix_now(l));
  }
  l.presence.started = false;
  if (l.presence_opened) gn::close_transport(l.presence_own);
  l.presence_opened = false;
}

// The stage of whichever client the window joined with.
ClientStage stage_of(const Remote& r) {
  if (const JoinedEnd* j = joined_end(r)) return j->stage;
  return ClientStage::challenge;
}

// While in the game, with the account file's ticket: friends see the player on this server and
// its map, and their invites are said on the console. A file that does not load says nothing
// here (the login says why, on a server that keeps logins).
void presence_step(Remote& r, std::vector<std::string>& said) {
  if (!r.login || !r.active || stage_of(r) != ClientStage::active) return;
  RemoteLogin& l = *r.login;
  if (!l.done) return;  // the login's ask first: a test's shared link would read its answer here
  if (!l.presence_tried) {
    l.presence_tried = true;
    std::error_code ec;
    if (!std::filesystem::exists(l.path, ec)) return;
    ge::account::ClientLogin c;
    std::string why;
    if (!ge::account::client_login_load(c, l.path, unix_now(l) / 1000000, why)) return;
    if (l.link == nullptr && !l.presence_opened) {
      std::string error;
      if (!gn::open_udp_transport(l.presence_own, gn::ipv4(0, 0, 0, 0, 0), &error)) return;
      l.presence_opened = true;
    }
    ge::account::client_presence_start(l.presence, c, l.fresh, l.fresh_ctx);
  }
  if (!l.presence.started) return;
  ge::account::client_presence_set(l.presence, ge::account::PresenceState::playing, kPresenceGame,
                                   r.server_name, r.demo.state.map);
  gn::Transport& link = l.link != nullptr ? *l.link : l.presence_own;
  ge::account::client_presence_update(l.presence, link, unix_now(l));
  for (const ge::account::InviteRow& i : l.presence.got) {
    std::string line = i.from + " invites you to join them on " + i.where;
    line += i.note.empty() ? "." : ": " + i.note;
    said.push_back(line);
    said.push_back("Type connect " + i.where + " to join.");
  }
  l.presence.got.clear();
}

// Once in the game on a server whose info names the account file's master: the ticket traded for
// a code, and the login line sent. Said on the console in a player's words.
void login_step(Remote& r, std::vector<std::string>& said) {
  if (!r.login || !r.active || stage_of(r) != ClientStage::active) return;
  RemoteLogin& l = *r.login;
  if (l.done) return;
  ge::account::ClientLogin& c = l.c;
  if (!l.asked) {
    // Quake II's server says its key in a message of its own (svc 127) once in the game, so
    // the client waits for it there; Quake's names it in its info; a server that never says keeps
    // no logins.
    const bool by_message = r.joined != nullptr && r.joined->login_by_message;
    const std::string tag = by_message ? r.demo.account_tag
                            : r.joined != nullptr && r.joined->quirks.account_tag != nullptr
                                ? r.joined->quirks.account_tag(r)
                                : std::string();
    if (tag.empty() && by_message) return;
    l.done = true;
    if (tag.empty()) return;  // a server that keeps no logins
    std::error_code ec;
    if (!std::filesystem::exists(l.path, ec)) return;  // never signed in here: the server says how
    std::string why;
    if (!ge::account::client_login_load(c, l.path, unix_now(l) / 1000000, why)) {
      said.push_back(why);
      return;
    }
    if (!ge::account::client_login_fits(c, tag)) return;  // another master's server
    if (l.link == nullptr) {
      std::string error;
      if (!gn::open_udp_transport(l.own, gn::ipv4(0, 0, 0, 0, 0), &error)) {
        said.push_back("Couldn't reach the account server to log you in.");
        return;
      }
      l.opened = true;
    }
    gn::Key fresh{};
    if (l.fresh != nullptr)
      l.fresh(l.fresh_ctx, fresh.data(), fresh.size());
    else
      gn::os_random_bytes(fresh.data(), fresh.size());
    ge::account::client_login_ask(c, fresh, unix_now(l));
    said.push_back("Logging in as " + c.file.name + ".");
    l.asked = true;
    l.done = false;
  }
  gn::Transport& link = l.link != nullptr ? *l.link : l.own;
  if (!ge::account::client_login_update(c, link, unix_now(l))) return;
  l.done = true;
  login_close(l);
  switch (c.step) {
    case ge::account::ClientLoginStep::code:
      if (r.joined != nullptr) r.joined->remote_command(r, "login " + c.file.name + " " + c.code);
      break;
    case ge::account::ClientLoginStep::refused:
      said.push_back(c.words.empty() ? "Couldn't log you in." : c.words);
      break;
    default:
      said.push_back("The account server didn't answer. You can still log in with a code.");
      break;
  }
}

}  // namespace

const char* remote_stage_words(ClientStage s) {
  switch (s) {
    case ClientStage::challenge:
    case ClientStage::connect:
      return "connecting to ";
    case ClientStage::signon:
      return "signing on to ";
    case ClientStage::active:
      return "playing on ";
    case ClientStage::dropped:
      return "dropped by ";
  }
  return "";
}

bool remote_stage_news(ClientStage was, ClientStage now) {
  return now == ClientStage::dropped ||
         std::string_view(remote_stage_words(was)) != remote_stage_words(now);
}

namespace {

std::string coming(const std::string& name, int percent, double& progress) {
  progress = std::clamp(percent, 0, 100) / 100.0;
  return name;  // the console draws the bar and the percentage after it
}

// The file the web downloads are fetching and its share (-1 while its size is unknown); "" none.
std::string coming_by_web(const ge::classic::content::WebDownloads& h, double& progress) {
  ge::classic::content::WebProgress p;
  if (!ge::classic::content::web_progress(h, p)) return {};
  progress = p.total > 0
                 ? std::clamp(static_cast<double>(p.got) / static_cast<double>(p.total), 0.0, 1.0)
                 : -1;
  return p.path;
}

}  // namespace

std::string remote_coming(const std::string& name, int percent, double& progress) {
  return coming(name, percent, progress);
}

std::string remote_coming_by_web(const ge::classic::content::WebDownloads& h, double& progress) {
  return coming_by_web(h, progress);
}

const ge::hud::NetHistory* remote_net(const Remote& r) {
  if (!r.active || r.watch || r.joined == nullptr) return nullptr;
  if (r.joined->quirks.net_graph != nullptr) return r.joined->quirks.net_graph(r);
  const JoinedEnd* j = joined_end(r);
  return j != nullptr ? &j->net : nullptr;
}

bool remote_net_trouble(const Remote& r) {
  if (!r.active || r.watch || r.joined == nullptr || r.joined->quirks.net_icon == nullptr)
    return false;
  return r.joined->quirks.net_icon(r);
}

int remote_unanswered(const Remote& r) {
  const JoinedEnd* j = joined_end(r);
  if (!r.active || r.watch || j == nullptr || !r.joined->quirks.counts_unanswered ||
      j->stage != ClientStage::active)
    return 0;
  return static_cast<int>(j->ch.outgoing_sequence - 1 - j->ch.incoming_acknowledged);
}

std::string remote_foot(const Remote& r, double& progress) {
  progress = -1;
  if (!r.active || r.watch) return {};
  if (r.joined != nullptr) return r.joined->remote_foot(r, progress);
  return {};
}

void remote_console_foot(Remote& r, ge::console::ConsoleView& view) {
  double share = -1;
  std::string foot = remote_foot(r, share);  // first: it sets the share the call below reads
  // The game's own connecting screen tells the way in: the console stays where it was.
  if (remote_join_shown(r)) foot.clear();
  view.set_foot(std::move(foot), share);
  if (const bool joining = r.active && !view.foot().empty(); joining != r.console_held) {
    r.console_held = joining;
    view.set_full(joining);
  }
}

namespace {

// The port `net_clientport` asks for (-1 any free one), in every game.
int wanted_port(const Remote& r) {
  if (!r.setting) return -1;
  const std::string v = r.setting("net_clientport");
  const int port = v.empty() ? -1 : std::atoi(v.c_str());
  return port > 0 && port <= 65535 ? port : -1;
}

// The client's socket on `port` (-1 any free one), else on any free port with `r.port_note`
// saying so; false only when no port opens.
bool open_own(Remote& r, int port, std::string& error) {
  r.own_port = port;
  r.port_note.clear();
  // The address the socket is bound to: any of this machine's, or the one Quake II's `net_ip6`
  // names for an IPv6 server.
  gn::Address any = gn::ipv4(0, 0, 0, 0, 0);
  if (r.own_v6) {
    any = {};
    any.family = gn::Family::ipv6;
    const std::string ip = r.setting ? r.setting("net_ip6") : std::string();
    if (gn::Address named; !ip.empty() && gn::parse_address("[" + ip + "]:0", named)) any = named;
  }
  if (port > 0) {
    gn::Address at = any;
    at.port = static_cast<uint16_t>(port);
    if (gn::open_udp_transport(r.own, at, &error)) return true;
    r.port_note = "Couldn't open port " + std::to_string(port) +
                  " for the client; another program may be using it. Using any free port.";
  }
  any.port = 0;
  return gn::open_udp_transport(r.own, any, &error);
}

// The game a join speaks: the window's, else the first this build holds (a test's remote, which
// names no game).
const NetModule* join_module(const Remote& r) {
  if (const NetModule* m = window_module(r)) return m;
  return net_modules().empty() ? nullptr : net_modules().front();
}

// "host", "host:port", "1.2.3.4", "[::1]:port", or a bare IPv6 address ("::1"), with the game's
// port added where the text names none.
std::string with_port(const std::string& text, uint16_t port) {
  const std::string p = ":" + std::to_string(port);
  if (!text.empty() && text[0] == '[')
    return text.find("]:") == std::string::npos ? text + p : text;
  const size_t colons = static_cast<size_t>(std::count(text.begin(), text.end(), ':'));
  if (colons == 0) return text + p;
  return colons == 1 ? text : "[" + text + "]" + p;
}

}  // namespace

bool remote_connect(Remote& r, const std::string& address, const ClientConfig& cfg,
                    std::string& error) {
  remote_disconnect(r);
  std::string text = address;
  if (text.rfind("localhost", 0) == 0) text = "127.0.0.1" + text.substr(9);
  const NetModule* module = join_module(r);
  if (module == nullptr) {
    error = "this build holds no game whose servers it can join.";
    return false;
  }
  const uint16_t port = module->port;
  text = with_port(text, port);
  gn::Address to;
  if (std::string why; !gn::parse_address(text, to) && !gn::resolve_ipv4(text, port, to, &why)) {
    error = "'" + address + "' is not an address the client reads (" + why +
            "). Give a host name or an IPv4 or IPv6 address with an optional port (connect "
            "192.168.1.20, connect 192.168.1.20:27500, connect [2001:db8::7]:27500, connect "
            "example.org:27500) or localhost.";
    return false;
  }
  // Quake II's `net_ipv6` 0 keeps the client on IPv4 (unset: allowed in every game).
  const std::string v6 = r.setting ? r.setting("net_ipv6") : std::string();
  if (to.family == gn::Family::ipv6 && !v6.empty() && std::atoi(v6.c_str()) == 0) {
    error = "IPv6 is turned off; set net_ipv6 to 1 to join " + address + ".";
    return false;
  }
  r.own_v6 = to.family == gn::Family::ipv6;
  if (!open_own(r, module->quirks.client_port ? wanted_port(r) : -1, error)) {
    error =
        "the client's socket did not open: " + error + ". Check that the computer is on a network.";
    return false;
  }
  r.transport = &r.own;
  r.server = to;
  r.server_name = text;
  r.map_tries = 0;
  r.trace.where = text;
  r.joined = module;
  module->remote_start(r, cfg);
  return true;
}

void remote_login_from(Remote& r, const std::string& path, int64_t (*unix_us)(),
                       gn::Transport* link) {
  if (!r.login) r.login = std::make_unique<RemoteLogin>();
  r.login->path = path;
  r.login->unix_us = unix_us;
  r.login->link = link;
}

bool remote_ranked(Remote& r, const std::string& game, const std::string& mode,
                   const std::string& duo, std::string& said) {
  if (!r.login) {
    said = "Ranked games need an account. Sign in with the game's command line first.";
    return false;
  }
  RemoteLogin& l = *r.login;
  ge::account::ClientLogin c;
  if (!ge::account::client_login_load(c, l.path, unix_now(l) / 1000000, said)) return false;
  if (l.link == nullptr && !l.queue_opened) {
    std::string error;
    if (!gn::open_udp_transport(l.queue_own, gn::ipv4(0, 0, 0, 0, 0), &error)) {
      said = "Couldn't reach the account server.";
      return false;
    }
    l.queue_opened = true;
  }
  ge::account::client_queue_start(l.queue, c, game, mode, duo, l.fresh, l.fresh_ctx);
  said = "Looking for a ranked " + mode + " game as " + c.file.name + ".";
  return true;
}

bool remote_ranked_leave(Remote& r) {
  if (!r.login || r.login->queue.step != ge::account::QueueStep::waiting) return false;
  RemoteLogin& l = *r.login;
  ge::account::client_queue_leave(l.queue, l.link != nullptr ? *l.link : l.queue_own, unix_now(l));
  return true;
}

std::string remote_queue_step(Remote& r, std::vector<std::string>& said) {
  if (!r.login) return "";
  RemoteLogin& l = *r.login;
  ge::account::ClientQueue& q = l.queue;
  if (q.step != ge::account::QueueStep::waiting) return "";
  gn::Transport& link = l.link != nullptr ? *l.link : l.queue_own;
  const bool found = ge::account::client_queue_update(q, link, unix_now(l));
  if (q.step == ge::account::QueueStep::refused) {
    said.push_back(q.words.empty() ? "The matchmaker couldn't take you." : q.words);
    return "";
  }
  if (!found) return "";
  said.push_back(q.words);
  if (l.queue_opened) gn::close_transport(l.queue_own);
  l.queue_opened = false;
  return q.view.address;
}

void remote_run_stuffed(Remote& r, ge::console::Console& con) {
  const auto source = r.joined != nullptr && r.joined->stuffed_local ? ge::console::Source::local
                                                                     : ge::console::Source::server;
  for (const std::string& line : std::exchange(r.stuffed_run, {})) con.execute(line, source);
  for (const std::string& line : std::exchange(r.own_run, {}))
    con.execute(line, ge::console::Source::local);
}

namespace {

double steady_s() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

constexpr double kAskAgainWithinS = 120;

}  // namespace

bool remote_join_outlived_its_game(const Remote& r) {
  if (r.watch || r.asked.empty() || r.asked_answered) return false;
  return window_module(r) != r.asked_under && steady_s() - r.asked_at_s < kAskAgainWithinS;
}

void remote_queue_frame(Remote& r, ge::console::Console& con) {
  for (const NetModule* m : net_modules())  // each game's join's own (Quake's follow and localid)
    if (m->quirks.each_frame != nullptr) m->quirks.each_frame(r, con);
  // A server answered the join once it is past its first ask; one no server answered, sent before
  // the game opened, is asked again in the game's protocol.
  if (r.active && !r.asked.empty() && !r.asked_answered) {
    const JoinedEnd* theirs = joined_end(r);
    const ClientStage at = theirs != nullptr ? theirs->stage : ClientStage::challenge;
    r.asked_answered = at != ClientStage::challenge;
  }
  if (remote_join_outlived_its_game(r)) con.execute("connect " + std::string(r.asked));
  remote_rulesets_frame(r, con);  // the ruleset: its book, locked while joined
  std::vector<std::string> said;
  const std::string found = remote_queue_step(r, said);
  for (const std::string& line : said) con.print(line);
  if (!found.empty()) con.execute("connect " + found);
  const double wall =  // the wall clock: the match's recording and the rcon answers run on it
      std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  remote_match_frame(r, con, wall);
  for (const NetModule* m : net_modules()) {  // each module's own (Quake II's `pingservers`)
    said.clear();
    const std::string called = m->remote_frame(r, wall, said);
    for (const std::string& line : said) con.print(line);
    if (!called.empty()) con.execute("connect " + called);
  }
  if (!r.away && !r.status_ask) return;
  said.clear();  // the answers to an rcon sent while not joined, and to `serverstatus`
  remote_rcon_step(r, wall, said);
  for (const std::string& line : said) con.print(line);
}

namespace {

std::vector<uint8_t> oob_bytes(const std::string& text) {
  std::vector<uint8_t> b = {0xff, 0xff, 0xff, 0xff};
  b.insert(b.end(), text.begin(), text.end());
  b.push_back(0);
  return b;
}

double steady_now_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

bool remote_rcon(Remote& r, const std::string& address, const std::string& text,
                 std::string& error) {
  const std::vector<uint8_t> b = oob_bytes(text + "\n");
  if (r.active && !r.watch && r.transport != nullptr) {  // joined: to that server
    gn::transport_send(*r.transport, r.server, b.data(), b.size(), r.now_us);
    return true;
  }
  const NetModule* module = window_module(r);
  if (address.empty()) {
    error = module != nullptr
                ? module->rcon_unjoined
                : "You must either be connected or set rcon_address to send rcon commands.";
    return false;
  }
  std::string where = address;
  if (where.rfind("localhost", 0) == 0) where = "127.0.0.1" + where.substr(9);
  const uint16_t port = module != nullptr ? module->port : kPortServer;
  if (where.find(':') == std::string::npos) where += ":" + std::to_string(port);
  gn::Address to;
  if (std::string why; !gn::parse_address(where, to) && !gn::resolve_ipv4(where, port, to, &why)) {
    error = "Bad address: " + address;
    return false;
  }
  if (!r.away) r.away = std::make_unique<RconAway>();
  RconAway& a = *r.away;
  if (a.link == nullptr && !a.opened) {
    std::string why;
    if (!gn::open_udp_transport(a.own, gn::ipv4(0, 0, 0, 0, 0), &why)) {
      error = "Couldn't open a network socket for rcon.";
      return false;
    }
    a.opened = true;
  }
  a.to = to;
  const double now = a.link != nullptr ? static_cast<double>(r.now_us) * 1e-6 : steady_now_s();
  a.until_s = now + kRconQuietS;
  gn::Transport& link = a.link != nullptr ? *a.link : a.own;
  gn::transport_send(link, to, b.data(), b.size(), r.now_us);
  return true;
}

void remote_rcon_step(Remote& r, double now_s, std::vector<std::string>& said) {
  serverstatus_step(r, now_s, said);  // `serverstatus`'s answer (qw_serverstatus.hpp)
  if (!r.away || r.away->until_s < 0) return;
  RconAway& a = *r.away;
  gn::Transport& link = a.link != nullptr ? *a.link : a.own;
  uint8_t buf[2048];
  gn::Address from;
  for (int n; (n = gn::transport_receive(link, buf, sizeof buf, from, r.now_us)) >= 0;) {
    if (n < 5 || buf[0] != 0xff || buf[1] != 0xff || buf[2] != 0xff || buf[3] != 0xff) continue;
    std::string text(reinterpret_cast<const char*>(buf) + 4,
                     strnlen(reinterpret_cast<const char*>(buf) + 4, static_cast<size_t>(n) - 4));
    if (text.rfind("print\n", 0) == 0)
      text.erase(0, 6);  // Quake II's answer
    else if (!text.empty() && text[0] == 'n')
      text.erase(0, 1);  // QuakeWorld's
    else
      continue;
    a.until_s = now_s + kRconQuietS;
    size_t at = 0;
    while (at < text.size()) {
      size_t end = text.find('\n', at);
      if (end == std::string::npos) end = text.size();
      said.push_back(text.substr(at, end - at));
      at = end + 1;
    }
  }
  if (now_s < a.until_s) return;
  a.until_s = -1;
  if (a.opened) gn::close_transport(a.own);
  a.opened = false;
}

void remote_start(Remote& r, gn::Transport& t, const gn::Address& server, const ClientConfig& cfg) {
  remote_disconnect(r);
  r.transport = &t;
  r.server = server;
  r.server_name = gn::to_string(server);
  r.trace.where = r.server_name;
  if (const NetModule* module = join_module(r); module != nullptr) {
    r.joined = module;
    module->remote_start(r, cfg);
  }
}

void remote_teleporters(Remote& r, const ge::brush::Map* level) {
  if (level != nullptr)
    r.tele.fill(ge::classic::level_teleporters(*level), ge::classic::level_pushers(*level));
  else
    r.tele = {};
  r.tele_guess = {};
  for (const NetModule* m : net_modules()) m->remote_teleporters(r, level);
}

void remote_world(Remote& r, const std::vector<sh::BrushModel>* models,
                  const ge::brush::Map* brushes, const ge::brush::Map* level) {
  if (level != nullptr) remote_teleporters(r, level);
  r.world = models;
  r.smooth = sh::Smoothing{};
  // The movers kept from the last prediction point into the world they ran over: a new world
  // (a level started again, its map read again) leaves none.
  r.movers_last.clear();
  r.movers_prev.clear();
  r.movers_last_level = r.movers_prev_level = -1;
  for (const NetModule* m : net_modules()) m->remote_world(r, brushes);
}

void remote_disconnect(Remote& r) {
  if (!r.active) return;
  r.left = true;
  if (r.ignore.con != nullptr) r.ignore.con->cvars().hold_cheats(false);  // Quake II's cheat lock
  if (r.watch) {
    watch_close(*r.watch);
    r.watch.reset();
    r.active = false;
    return;
  }
  if (r.joined != nullptr) {
    r.joined->remote_stop(r);  // its goodbye, sent at once
    r.joined = nullptr;
  }
  if (r.login) {  // friends told the player left, the login's sockets closed
    login_close(*r.login);
    presence_close(*r.login);
  }
  if (r.transport == &r.own) gn::close_transport(r.own);
  r.transport = nullptr;
  r.active = false;
}

void remote_mic(Remote& r, std::span<const float> samples) {
  if (!r.active || r.joined == nullptr || !r.joined->remote_live_mic(r)) return;
  std::vector<float>& in = joined_end(r)->mic_in;
  in.insert(in.end(), samples.begin(), samples.end());
  if (in.size() > static_cast<size_t>(kMicMostSamples))  // a stall: the oldest dropped
    in.erase(in.begin(), in.end() - kMicMostSamples);
}

void remote_command(Remote& r, const std::string& line) {
  if (r.joined != nullptr) r.joined->remote_command(r, line);
}

bool remote_talking(const Remote& r) {
  if (!r.active || r.joined == nullptr) return false;
  if (const JoinedEnd* j = joined_end(r); j == nullptr || !j->voice_on)
    return false;  // our server's only
  if (r.talk != nullptr && ge::console::talk_voice(*r.talk).on) return true;
  return r.voip_key != nullptr && r.voip_key->down();
}

namespace {

// A broadcast watched: its whole frames read, their news kept together, nothing predicted.
RemoteStep watch_step(Remote& r, std::vector<std::string>& said) {
  client::Demo& d = r.demo;
  const bool live = watch_take(*r.watch, d);
  std::string error;
  bool any = false;
  std::vector<client::DemoSound> started;
  std::vector<std::pair<int, int>> stopped;
  std::vector<client::DemoVoice> voice;
  std::vector<client::DemoPrint> prints;
  std::vector<client::DemoEffect> effects;
  std::string centre;
  weapon_restore(r.weapon, d.state);  // the server's stats and frame back before its news
  for (;;) {
    const client::DemoRead got = client::next_frame(d, error);
    if (got == client::DemoRead::error) {
      r.why = "the broadcast's match did not read: " + error;
      said.push_back(r.why);
      remote_disconnect(r);
      return RemoteStep::dropped;
    }
    if (got != client::DemoRead::frame) break;
    any = true;
    const client::DemoState& st = d.state;
    started.insert(started.end(), st.started.begin(), st.started.end());
    stopped.insert(stopped.end(), st.stopped.begin(), st.stopped.end());
    voice.insert(voice.end(), st.voice.begin(), st.voice.end());
    prints.insert(prints.end(), st.prints.begin(), st.prints.end());
    effects.insert(effects.end(), st.effects.begin(), st.effects.end());
    if (!st.centre.empty()) centre = st.centre;
  }
  d.state.started = std::move(started);
  d.state.stopped = std::move(stopped);
  d.state.voice = std::move(voice);
  r.ignore.chat.relay = true;  // a broadcast: Quake II's message triggers wait
  client::drop_ignored(r.ignore, d.state, prints, d.state.time, &centre);  // chat_ignore.hpp
  d.state.prints = std::move(prints);
  d.state.effects = std::move(effects);
  d.state.centre = std::move(centre);
  d.bytes.erase(d.bytes.begin(), d.bytes.begin() + static_cast<std::ptrdiff_t>(d.pos));
  d.pos = 0;
  if (!live || d.ended) {
    r.why = live ? std::string("the broadcast ended") : r.watch->why;
    said.push_back(r.why);
    remote_disconnect(r);
    return RemoteStep::dropped;
  }
  if (!any || d.state.map.empty()) return RemoteStep::waiting;
  if (d.state.levels != r.levels) {
    r.levels = d.state.levels;
    return RemoteStep::new_level;
  }
  return RemoteStep::frame;
}

}  // namespace

bool remote_watch(Remote& r, const std::string& address, const std::string& name,
                  const std::string& password, std::string& error) {
  remote_disconnect(r);
  std::string text = address;
  if (text.rfind("localhost", 0) == 0) text = "127.0.0.1" + text.substr(9);
  gn::Address to;
  if (std::string why; text.find(':') == std::string::npos ||
                       (!gn::parse_address(text, to) && !gn::resolve_ipv4(text, 0, to, &why))) {
    error = "'" + address +
            "' is not a broadcast's address: give its host and port, as in "
            "watch 192.168.1.20:28000";
    return false;
  }
  auto w = std::make_unique<StreamWatch>();
  if (!watch_open(*w, to, name, password, error)) return false;
  r.watch = std::move(w);
  watch_demo(r.demo);
  r.server = to;
  r.server_name = text;
  r.active = true;
  r.levels = 0;
  r.why.clear();
  return true;
}

namespace {

// The window's settings its server reads, told to the server joined when they moved since the
// join (the game's row: Quake's `setinfo`, Quake II's whole user info again).
void user_info_step(Remote& r) {
  if (r.setting && r.joined != nullptr) r.joined->remote_user_info(r);
}

}  // namespace

RemoteStep remote_step(Remote& r, double wall_s, std::vector<std::string>& said) {
  if (!r.active) return RemoteStep::waiting;
  if (r.watch) return watch_step(r, said);
  if (r.joined == nullptr) return RemoteStep::waiting;
  remote_rates_step(r, wall_s);  // $cl_pps and the other rates (qw_remote_macros.hpp)
  user_info_step(r);
  // net_clientport moved: the socket opened again on the new port, the connection carrying on
  // (the server knows the client by its qport).
  if (const int port = wanted_port(r);
      r.joined->quirks.client_port && port != r.own_port && r.transport == &r.own) {
    std::string error;
    if (!open_own(r, port, error)) said.emplace_back("Couldn't open a port for the client.");
    if (!r.port_note.empty()) said.push_back(r.port_note);
  }
  const RemoteStep step = r.joined->remote_step(r, wall_s, said);
  remote_record_flush(r);  // `record`'s file (match_record.hpp)
  remote_token_step(r);    // a sealed server's token, before its node connects
  login_step(r, said);     // logged in by the account file, and seen by friends
  presence_step(r, said);
  return step;
}

std::string remote_status(const Remote& r) {
  if (!r.active) return "not connected";
  if (r.watch)
    return (r.watch->state == WatchState::watching ? "watching " : "asking to watch ") +
           r.server_name;
  return remote_stage_words(stage_of(r)) + r.server_name;
}

void remote_hands(Remote& r, const client::Moves& m, const ge::input::InputState& in,
                  const client::ControlSettings& c, double dt) {
  client::turn_view(in, m, c, dt, r.view);
  r.mouse_x += in.mouse.dx;
  r.mouse_y += in.mouse.dy;
  sh::MoveCmd cmd = client::read_controls(m, in, c);
  // The aim help's turn: toward the player the server last bent a shot onto, while firing.
  const client::DemoState& st = r.demo.state;
  const int target = r.aim_turn.target;
  sh::Vec3f middle;
  const sh::Vec3f* at = nullptr;
  if (target >= 1 && static_cast<size_t>(target - 1) < st.players.size()) {
    const client::DemoEntity& p = st.players[static_cast<size_t>(target - 1)];
    if (p.present && !p.dead) {
      middle = p.origin + sh::Vec3f{0, 0, 4};  // the player's box middle (-24..32 up)
      at = &middle;
    }
  }
  client::aim_turn_view(c, r.aim_turn, r.view, st.eye, at, (cmd.buttons & sh::kButtonAttack) != 0,
                        dt);
  // A server that takes weapons by name (Quake II's) gets a weapon key's number as `use <name>`.
  if (r.joined != nullptr && cmd.impulse != 0)
    if (const std::string use = r.joined->weapon_command(cmd.impulse); !use.empty()) {
      remote_command(r, use);
      cmd.impulse = 0;
    }
  if (cmd.impulse == 0) cmd.impulse = r.hands.impulse;
  r.taps |= cmd.buttons;
  r.hands = cmd;
  r.walking = c.run == m.speed;
  r.keys_caught = m.caught;
}

namespace {

void add_skins_command(ge::console::Console& con, Remote& r) {
  // Every game's (QuakeWorld's and a module's word alike; a module's players by their looks): the
  // level read again, so every figure and skin fetched since is drawn; each player's look listed as
  // it is now.
  con.add_command("skins", "skins: Reads every player's model and skin again.",
                  [&r](ge::console::Console& c, const ge::console::Args&) {
                    const client::DemoState& st = r.demo.state;
                    if (!r.active || r.watch || st.map.empty()) {
                      c.print("Must be in a level to load skins.");
                      return;
                    }
                    r.kept = true;  // the level read again: every figure and skin drawn anew
                    const bool by_look = r.joined == nullptr || r.joined->quirks.skins_by_look;
                    for (size_t i = 0; i < st.names.size(); i++) {
                      const std::string& look = by_look ? st.looks[i] : st.skins[i];
                      if (st.names[i].empty() && look.empty()) continue;
                      if (by_look && look.empty()) continue;
                      c.print("client " + std::to_string(i) + ": " + st.names[i] + "\\" +
                              (look.empty() ? std::string("base") : look) + " --> " +
                              (look.empty() ? std::string("base") : look));
                    }
                  });
  con.set_command_related("skins", "serverskins");
}

}  // namespace

void add_remote_commands(ge::console::Console& con, Remote& r) {
  using Con = ge::console::Console;
  using Args = ge::console::Args;
  client::add_qw_ignore(con, r.ignore, r.demo.state);
  add_remote_macros(con, r);    // $cl_server, $cl_ping, $cl_lag and the rates
  add_remote_rulesets(con, r);  // ruleset, rulesets, f_ruleset (remote_rulesets.hpp)
  add_serverstatus_command(con, r);
  add_skins_command(con, r);                                            // skins: every game's
  for (const NetModule* m : net_modules()) m->remote_commands(con, r);  // Quake II's download ...
  gn::add_net_commands(con, [&r]() -> const gn::Transport* { return r.transport; });  // dns
  gn::add_client_showip(con, [&r]() -> const gn::Transport* { return r.transport; });
  r.setting = [&con](const std::string& name) {
    if (const ge::console::Cvar* v = con.cvars().find(name)) return v->value;
    if (const ge::console::Synonym* s = con.cvars().synonym(name))
      return con.cvars().synonym_value(*s);
    return std::string();
  };
  r.made_user_info = [&con] {
    std::vector<std::pair<std::string, std::string>> out;
    for (const ge::console::Cvar* v : con.cvars().sorted())
      if ((v->flags & ge::console::kCreated) != 0 && (v->flags & ge::console::kUserInfo) != 0)
        out.emplace_back(v->name, v->value);
    return out;
  };
  r.told = [&con](const std::string& name, const std::string& value) {
    if (con.cvars().find(name)) con.cvars().set(name, value, ge::console::Source::code);
  };
  // The player's own `record` of the server joined ends when the window leaves it (a disconnect,
  // a reconnect to watch instead, another server): closed here with its line, never silently.
  const auto own_recording_ends = [&r](Con& c) {
    if (r.file.path.empty() || r.match.recording) return;
    c.print(remote_record_close(r, c, static_cast<double>(r.now_us) * 1e-6 + r.owed_s));
  };
  const auto join = [&r, own_recording_ends](Con& c, const std::string& address) {
    own_recording_ends(c);
    ClientConfig cfg;
    const auto cvar = [&c](const char* name, const std::string& fallback) {
      const ge::console::Cvar* v = c.cvars().find(name);
      return v != nullptr && !v->value.empty() ? v->value : fallback;
    };
    cfg.name = cvar("name", "player");
    cfg.skin = cvar("skin", "base");
    cfg.model = cvar("model", "");
    cfg.fetch_looks = cvar("noskins", "0") == "0";  // 1: none drawn; 2: none fetched
    cfg.fetch_lit = cvar("r_loadlit", "1") != "0";
    cfg.fetch_locs = cvar("tp_loadlocs", "1") != "0";
    cfg.keep_file = [&r](const std::string& gamedir, const std::string& path,
                         const std::vector<uint8_t>& bytes, const ge::vfs::ArchiveOrigin* origin) {
      if (r.keep_file) r.keep_file(gamedir, path, bytes, origin);
      r.kept = true;
    };
    cfg.topcolor = std::atoi(cvar("topcolor", "0").c_str());
    cfg.bottomcolor = std::atoi(cvar("bottomcolor", "0").c_str());
    cfg.speedjump = cvar("cl_speedjump", "0") == "1";
    // Each module's join settings, registered while it is the game (Quake II's q2_session.cpp).
    for (const NetModule* m : net_modules())
      m->remote_settings(
          r, [&cvar](const char* name, const char* fallback) { return cvar(name, fallback); });
    // Quake II's downloads over HTTP (shooters_edge/classic/content/web_downloads.hpp), registered
    // while it is the game.
    cfg.fetch_map_repo = cvar("cl_map_repo", "1") != "0";
    cfg.web.downloads = cvar("cl_http", "1") != "0";
    cfg.web.filelists = cvar("cl_http_filelists", "1") != "0";
    cfg.web.max_connections = std::atoi(cvar("cl_http_maxconnections", "2").c_str());
    cfg.web.proxy = cvar("cl_http_proxy", "");
    cfg.web.default_url = cvar("cl_http_url", "");
    cfg.web.debug = cvar("cl_http_debug", "0") != "0";
    cfg.web.insecure = cvar("cl_http_insecure", "0") != "0";
    cfg.web.max_rate_kb = std::atoll(cvar("cl_http_maxrate", "0").c_str());
    cfg.web.max_size_mb = std::atoll(cvar("cl_http_maxsize", "512").c_str());
    cfg.rate = std::atoi(cvar("rate", "25000").c_str());  // the loaded game's default (classic)
    cfg.msg = std::atoi(cvar("msg", "1").c_str());
    cfg.noaim = cvar("noaim", "0") == "1";
    cfg.extra_info = r.extra_info;
    for (size_t i = 0; i < std::size(kGameInfoSettings); ++i) {
      const std::string now = cvar(kGameInfoSettings[i], "");
      r.seen_game_info[i] = now;
      if (now.empty()) continue;  // not a setting of the game loaded
      std::erase_if(cfg.extra_info,
                    [i](const auto& kv) { return kv.first == kGameInfoSettings[i]; });
      cfg.extra_info.emplace_back(kGameInfoSettings[i], now);
    }
    cfg.ruleset = cvar("ruleset", "default");  // the competition ruleset (remote_rulesets.hpp)
    cfg.password = cvar("password", "");       // a closed server's password
    // `spectator 1` joins to watch; any other word but 0 is a spectators' password as well.
    const std::string watch = cvar("spectator", "");
    cfg.spectator = !watch.empty() && watch != "0";
    cfg.spectator_password = cfg.spectator && watch != "1" ? watch : "";
    cfg.w_switch = cvar("w_switch", "");  // Quake's switch rules on a pickup
    cfg.b_switch = cvar("b_switch", "");
    // cl_novweps 1: the visible weapons not asked for, so the server sends neither list nor index.
    if (cvar("cl_novweps", "0") != "0") cfg.ask[ExtFamily::z] &= ~kZVwep;
    // cl_pext_weaponprediction 0: the weapon's state not asked for (remote_weapon.hpp).
    if (cvar("cl_pext_weaponprediction", "1") == "0") cfg.ask[ExtFamily::mvd] &= ~kMvdWeaponPred;
    // cl_pext_lagteleport 0: the teleport's kind not asked for, the moves in flight left as made.
    cfg.lag_turn = cvar("cl_pext_lagteleport", "1") != "0";
    if (!cfg.lag_turn) cfg.ask[ExtFamily::mvd] &= ~kMvdTeleport;
    // cl_predict_teleport 1: the teleport foreseen, its moves made the new way from the first, so
    // the server must not turn them again: the high-lag teleport is not asked for.
    if (cvar("cl_predict_teleport", "1") != "0") cfg.ask[ExtFamily::mvd] &= ~kMvdTeleport;
    // The lens Quake II's user info carries (`fov`): fov rounded, 0 (the rig's own) its 90.
    const double fov = std::atof(cvar("fov", "0").c_str());
    cfg.fov = fov > 0 ? static_cast<int>(std::lround(fov)) : 90;
    // Quake II's hand and gender (its layer's; gender_auto picks it from the skin's figure).
    cfg.hand = std::atoi(cvar("hand", "0").c_str());
    cfg.gender = c.cvars().find("gender") != nullptr ? cvar("gender", "male") : "";
    cfg.gender_auto = !cfg.gender.empty() && cvar("gender_auto", "0") == "1";
    cfg.native = cvar("cl_native", "1") != "0";  // through our server's node when it offers
    // cl_reach "<session>[/<host>/<tag>]@<address>" (JOIN A GAME's, for a match the rendezvous
    // lists that never answered it): this address joined through sb_rendezvous by the session's
    // id; a sealed one's token first bought for the host from the master the tag names.
    const std::string reach = cvar("cl_reach", "");
    if (const size_t at = reach.find('@');
        at != std::string::npos && reach.substr(at + 1) == address) {
      std::string why;
      const std::string rv = cvar("sb_rendezvous", "");
      if (!rv.empty() && (gn::parse_address(rv, cfg.rendezvous) ||
                          gn::resolve_ipv4(rv, gn::kRendezvousPort, cfg.rendezvous, &why))) {
        char* end = nullptr;
        cfg.reach_session = std::strtoull(reach.c_str(), &end, 10);
        if (*end == '/') cfg.reach_host = std::strtoull(end + 1, &end, 10);
        if (*end == '/') cfg.reach_tag = std::strtoull(end + 1, &end, 10);
      }
    }
    cfg.voice = r.voip;
    cfg.live_mic = true;  // the window's microphone (remote_mic), while a voice key is held
    // qport: the number the server knows this client by when a NAT moves its port; 0 one
    // picked from the name, so the same player keeps it from run to run.
    const int qport = std::atoi(cvar("qport", "0").c_str());
    cfg.qport = qport > 0 ? static_cast<uint16_t>(qport)
                          : static_cast<uint16_t>(1 + std::hash<std::string>{}(cfg.name) % 65000);
    cfg.timeout = std::atof(cvar("cl_timeout", "60").c_str());  // 0: never
    cfg.trace = &r.trace;                                       // showpackets, showdrop
    // Read at call time: a `+connect` on the command line joins before the window wires the files.
    cfg.read_file = [&r](const std::string& gamedir, const std::string& path) {
      return r.read_file ? r.read_file(gamedir, path) : std::vector<uint8_t>{};
    };
    cfg.map_versions = [&r](const std::string& map) {
      return r.map_versions ? r.map_versions(map)
                            : std::vector<std::pair<std::string, std::vector<uint8_t>>>{};
    };
    cfg.keep_version = [&r](const std::string& map, uint32_t sum,
                            const std::vector<uint8_t>& bytes) {
      return r.keep_version ? r.keep_version(map, sum, bytes) : std::string();
    };
    cfg.use_map = [&r](const std::string& map, const std::string& version) {
      if (r.use_map) r.use_map(map, version);
    };
    cfg.map_begins = [&r](const std::string& map_file) {
      if (r.map_begins) r.map_begins(map_file);
    };
    cfg.remembered = [&r](const std::string& map) {
      return r.remembered ? r.remembered(r.server_name, map) : std::optional<uint32_t>();
    };
    cfg.keep_choice = [&r](const std::string& server, const std::string& map, uint32_t sum) {
      if (r.keep_choice) r.keep_choice(server, map, sum);
    };
    // Through forwarders (cl_proxyaddr, "fwd1:port@fwd2:port"): the packets to the first, the
    // rest and the server in `prx`, each hop taking its own off the front.
    const std::string chain = cvar("cl_proxyaddr", "");
    std::string first = address;
    if (const NetModule* m = window_module(r); !chain.empty() && (m == nullptr || m->proxy_chain)) {
      const size_t at = chain.find('@');
      first = chain.substr(0, at);
      cfg.prx = (at == std::string::npos ? std::string() : chain.substr(at + 1) + "@") + address;
    }
    std::string error;
    if (!remote_connect(r, first, cfg, error)) {
      c.print("connect: " + error);
      return;
    }
    r.asked = address;
    r.asked_under = window_module(r);
    r.asked_at_s = steady_s();
    r.asked_answered = false;
    if (!r.port_note.empty()) c.print(r.port_note);
    if (!cfg.prx.empty()) r.server_name = address;  // reconnect: the server, through the chain
    c.print(remote_status(r));
  };
  con.add_command(
      "connect",
      "connect <host>[:port]: Joins a server. The port is 27500 when none is given, 27910 in Quake "
      "II; port 26000 is a server of Quake's own protocol.",
      [join, &r](Con& c, const Args& a) {
        if (a.size() < 2) {
          c.print("connect: name a server (connect 192.168.1.20)");
          return;
        }
        if (const NetModule* m = window_module(r); a.size() > 2 && m != nullptr)
          c.print(m->connect_second);
        else if (a.size() > 2)
          c.print("Second argument to connect is ignored.");
        join(c, a[1]);
      });
  con.set_command_related("connect", "reconnect disconnect passive");
  con.add_command(
      "watch",
      "watch <host>:<port> [password]: Watches a broadcast: a server's stream port or a TV relay.",
      [&r](Con& c, const Args& a) {
        if (a.size() < 2) {
          c.print("watch: name a broadcast (watch 192.168.1.20:28000)");
          return;
        }
        const ge::console::Cvar* v = c.cvars().find("name");
        const std::string name = v != nullptr && !v->value.empty() ? v->value : "viewer";
        std::string error;
        if (!remote_watch(r, a[1], name, a.size() >= 3 ? a[2] : std::string(), error))
          c.print("watch: " + error);
        else
          c.print(remote_status(r));
      });
  con.set_command_related("watch", "tv_streamport");
  con.add_command(
      "ranked",
      "ranked <mode> [duo]: Finds a ranked game by your rating, alone or with your duo's name for "
      "2on2. ranked leave stops looking.",
      [&r](Con& c, const Args& a) {
        if (a.size() < 2) {
          c.print("ranked: name a mode (ranked 1on1, or ranked 2on2 <your duo's name>)");
          return;
        }
        if (a[1] == "leave") {
          c.print(remote_ranked_leave(r) ? "You stopped looking for a ranked game."
                                         : "You aren't looking for a ranked game.");
          return;
        }
        std::string said;
        remote_ranked(r, kLadderFolder, a[1], a.size() > 2 ? a[2] : "", said);
        c.print(said);
      });
  con.set_command_related("ranked", "lobby");
  // `fullinfo <info string>`: every key and value of it made the player's own (a setting's key sets
  // the setting; any other kept for the next join). Nothing is sent now; star keys are refused.
  con.add_command("fullinfo", "fullinfo <\\key\\value...>: Sets your whole user info at once.",
                  [&r](Con& c, const Args& a) {
                    if (a.size() != 2) {
                      c.print("fullinfo <complete info string>");
                      return;
                    }
                    std::string_view s = a[1];
                    if (!s.empty() && s.front() == '\\') s.remove_prefix(1);
                    while (!s.empty()) {
                      const size_t k_end = s.find('\\');
                      const std::string key(s.substr(0, k_end));
                      if (k_end == std::string_view::npos) {
                        c.print("MISSING VALUE");
                        return;
                      }
                      s.remove_prefix(k_end + 1);
                      const size_t v_end = s.find('\\');
                      const std::string value(s.substr(0, v_end));
                      s.remove_prefix(v_end == std::string_view::npos ? s.size() : v_end + 1);
                      std::string low = key;
                      for (char& ch : low)
                        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                      if (low == "pmodel" || low == "emodel") continue;  // the client's own checks
                      if (!key.empty() && key.front() == '*') {
                        c.print("Can't set * keys");
                        continue;
                      }
                      const ge::console::Cvar* v = c.cvars().find(key);
                      if (v != nullptr && (v->flags & ge::console::kUserInfo) != 0) {
                        c.cvars().set(key, value, ge::console::Source::local);
                        continue;
                      }
                      std::erase_if(r.extra_info,
                                    [&key](const auto& kv) { return kv.first == key; });
                      if (!value.empty()) r.extra_info.emplace_back(key, value);
                    }
                  });
  con.set_command_related("fullinfo", "setinfo userinfo");
  // `version`: the build's own, printed in the window; never asked of a server.
  con.add_command("version", "version: Prints the game's version.",
                  [](Con& c, const Args&) { c.print(std::string("Version ") + kProgramVersion); });
  con.add_command("reconnect", "reconnect: Joins the last server again.",
                  [&r, join](Con& c, const Args&) {
                    if (r.server_name.empty())
                      c.print("reconnect: you haven't joined a server yet (use connect <host>)");
                    else
                      join(c, r.server_name);
                  });
  con.set_command_related("reconnect", "connect disconnect rerecord");
  con.add_command("disconnect", "disconnect: Leaves the server and goes back to your own game.",
                  [&r, own_recording_ends](Con& c, const Args&) {
                    if (!r.active) {
                      c.print("disconnect: not connected");
                      return;
                    }
                    own_recording_ends(c);
                    remote_disconnect(r);
                    r.asked.clear();
                    c.print("disconnected from " + r.server_name);
                  });
  con.set_command_related("disconnect", "connect reconnect");
  r.trace.print = [&con](const std::string& line) { con.print(line); };
  add_match_record_commands(con, r);  // match_*, match_save; record while joined
  add_remote_predict_cvars(con, r);   // cl_predict and its kin, cl_lerp (qw_remote_predict.hpp)
  {  // Quake's move rate, its servers' `maxfps` lowered (qw_client.hpp)
    const ge::console::CvarLayer qw(con.cvars(), "classic");
    con.cvars().add({.name = "cl_timeout",
                     .fallback = "60",
                     .flags = ge::console::kArchive,
                     .help = "How long a joined server may send nothing before you leave it, in "
                             "seconds.",
                     .min = 0,
                     .max = 86400,
                     .values = "0: never; 1..86400: that many seconds (60 the default)",
                     .related = "connect"});
    add_download_cvars(con);  // cl_http and its kin, cl_map_pack (net/download_cvars.hpp)
    con.cvars().add({.name = "qport",
                     .fallback = "0",
                     .help = "The number the server you join knows you by when your router moves "
                             "your port; it applies from the next connect.",
                     .kind = ge::console::CvarKind::integer,
                     .min = 0,
                     .max = 65535,
                     .values = "0: one picked from your name (the default); 1..65535: that "
                               "number",
                     .related = "net_clientport"});
    con.cvars().add({.name = "rcon_password",
                     .flags = ge::console::kArchive,
                     .help = "The password rcon sends the server joined.",
                     .kind = ge::console::CvarKind::text,
                     .values = "\"\": none, rcon takes it first on its line; TEXT: the password"});
    con.cvars().bind({.name = "scr_allowsnap",
                      .fallback = "1",
                      .flags = ge::console::kArchive,
                      .help = "Whether a server that asks for a picture of your screen gets one.",
                      .kind = ge::console::CvarKind::boolean,
                      .values = "0: it is told no; 1: yes (the default)",
                      .related = "snap"},
                     &r.allow_snap);
    con.cvars().add({.name = "cl_proxyaddr",
                     .flags = ge::console::kArchive,
                     .help = "The forwarders connect goes through on the way to a server, the "
                             "nearest first.",
                     .kind = ge::console::CvarKind::text,
                     .values =
                         "\"\": straight to the server (the default); HOST:PORT[@HOST:PORT...]: "
                         "through those forwarders",
                     .related = "connect sb_findroutes"});
    con.cvars().add({.name = "cl_reach",
                     .help = "The match behind a home router that JOIN A GAME joins through the "
                             "rendezvous (sb_rendezvous), set by the browser as you join it.",
                     .kind = ge::console::CvarKind::text,
                     .values =
                         "\"\": none (the default); SESSION[/HOST/TAG]@HOST:PORT: connecting to "
                         "that address goes through the rendezvous by that session, with a "
                         "token for that host from your account first when one is named",
                     .related = "connect sb_rendezvous"});
    con.cvars().add({.name = "rcon_address",
                     .flags = ge::console::kArchive,
                     .help = "The server rcon goes to while you are not joined to one.",
                     .kind = ge::console::CvarKind::text,
                     .values = "\"\": none, rcon needs a server joined; HOST[:PORT]: that server "
                               "(the game's server port when none is given)"});
    con.cvars().bind({.name = "showpackets",
                      .fallback = "0",
                      .help = "Whether each packet to and from the server joined is shown on the "
                              "console.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 3,
                      .values = "0: none (the default); 1: both ways; 2: those sent; 3: those "
                                "received",
                      .related = "showdrop"},
                     &r.trace.packets);
    con.cvars().bind({.name = "showdrop",
                      .fallback = "0",
                      .help = "Whether packets from the server you joined that were lost or came "
                              "out of order are shown on the console.",
                      .kind = ge::console::CvarKind::boolean,
                      .values = "0: not shown (the default); 1: shown",
                      .related = "showpackets"},
                     &r.trace.drop);
    con.cvars().bind(
        {.name = "cl_predict_solid",
         .fallback = "1",
         .flags = ge::console::kArchive,
         .help = "Whether the other players block your predicted moves on a QuakeWorld server.",
         .kind = ge::console::CvarKind::boolean,
         .values = "0: you pass through them until the server says otherwise; 1: they block you "
                   "(the default)"},
        &r.solid_players);
    con.cvars().bind({.name = "localid",
                      .fallback = "",
                      .help = "The id a server browser on this computer puts on the commands it "
                              "sends the game; one with another id is refused.",
                      .kind = ge::console::CvarKind::text,
                      .values = "\"\": none, every command taken (the default); TEXT: that id",
                      .related = "sb_lan"},
                     &r.localid);
    con.cvars().bind({.name = "cl_physfps",
                      .fallback = "0",
                      .flags = ge::console::kArchive,
                      .help = "How many moves a second you send a QuakeWorld server; it may allow "
                              "fewer.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 1000,
                      .values = "0: as many as the server allows (the default); 10..: that many, "
                                "never more than the server allows"},
                     &r.physfps);
    con.cvars().bind({.name = "cl_physfps_spectator",
                      .fallback = "77",
                      .flags = ge::console::kArchive,
                      .help = "How many moves a second you send a QuakeWorld server while you "
                              "watch.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 1000,
                      .values = "77: the default; 0: as many as the server allows; 10..: that "
                                "many, never more than the server allows"},
                     &r.physfps_spectator);
    con.cvars().bind({.name = "cl_c2spps",
                      .fallback = "0",
                      .flags = ge::console::kArchive,
                      .help = "How many packets a second you send a QuakeWorld server; the moves "
                              "between ride in the next one.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 1000,
                      .values = "0: one with every move (the default); 10..72: that many (more is "
                                "72, fewer 10)",
                      .related = "rate"},
                     &r.c2spps);
    con.cvars().bind({.name = "cl_c2sImpulseBackup",
                      .fallback = "3",
                      .flags = ge::console::kArchive,
                      .help = "How many of the moves a packet carries are checked for a weapon or "
                              "command key before cl_c2spps may hold one back.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 3,
                      .values = "3: the new move and the two before (the default); 2: the new one "
                                "and the one before; 1: the new one; 0: none"},
                     &r.c2s_impulse_backup);
  }
  con.cvars().bind(
      {.name = "cl_voip",
       .fallback = "1",
       .flags = ge::console::kArchive,
       .help = "Whether you ask a server you join for voice, to hear the players it routes to you "
               "and talk while +voip is held. It takes effect with the next connect.",
       .kind = ge::console::CvarKind::boolean,
       .values = "0: no voice; 1: voice (the default)"},
      &r.voip);
  r.voip_key = &con.add_button("voip",
                               "+voip: Talks over voice chat while held, to whoever the server "
                               "sends your voice to, usually your team.");
  con.add_command("serverskins",
                  "serverskins: Lists the skins and player models the server you joined offers, "
                  "and whether you may download them.",
                  [&r](Con& c, const Args&) {
                    if (!r.active) {
                      c.print("serverskins: not connected");
                      return;
                    }
                    remote_command(r, "listskins");
                  });
  con.set_command_related("serverskins", "skins download");
  con.add_command(
      "netstatus",
      "netstatus: Prints the server you joined, how far the join has got and the traffic.",
      [&r](Con& c, const Args&) {
        c.print(remote_status(r));
        if (!r.active) return;
        if (r.joined == nullptr) return;
        std::vector<std::string> lines;
        r.joined->remote_status(r, lines);
        for (const std::string& line : lines) c.print(line);
      });
  con.set_command_related("netstatus", "net_stats");
}

}  // namespace shooters_edge::net
