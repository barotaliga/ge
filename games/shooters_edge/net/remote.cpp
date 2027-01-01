// The window joined to a server (remote.hpp).
//
// ge:summary The window joined to a server: the QuakeWorld client driven by hands, drawn as a demo
// ge:keywords remote_connect remote_step remote_disconnect remote_status
// ge:skill net shooter
#include "shooters_edge/net/remote.hpp"

#include "shooters_edge/net/remote_internal.hpp"

namespace shooters_edge::net {

using namespace detail::remote;

namespace detail::remote {

// The game's id in a presence (the game CLI's Spec::game), so a friend's list names it.
constexpr const char* kPresenceGame = "shooters_edge";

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

}  // namespace detail::remote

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

namespace detail::remote {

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

}  // namespace detail::remote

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

namespace {

// `r.coming` as the join stands now: the file its module says is coming, timed from the frame it
// was first seen.
void track_coming(Remote& r) {
  client::JoinShown now;
  if (!r.active || r.watch || r.joined == nullptr || r.joined->remote_fetching == nullptr ||
      !r.joined->remote_fetching(r, now)) {
    r.coming.reset();
    return;
  }
  if (!r.coming || r.coming->file != now.file) r.coming_since_us = r.now_us;
  now.game = r.joined->id;
  now.server = r.server_name;
  now.for_s = static_cast<double>(r.now_us - r.coming_since_us) / 1e6;
  r.coming = std::move(now);
}

}  // namespace

void remote_fetching_web(const ge::classic::content::WebProgress& p, client::JoinShown& shown) {
  shown.file = p.path;
  shown.got = p.got;
  shown.size = p.total;
  shown.held = p.held;
}

int64_t remote_size_by_share(int64_t got, int percent) {
  // The share is told cut to a whole percent: the middle of what it may stand for is the best
  // guess.
  if (percent <= 0) return -1;
  return percent >= 100 ? got : got * 200 / (2 * percent + 1);
}

void remote_console_foot(Remote& r, ge::console::ConsoleView& view) {
  track_coming(r);
  double share = -1;
  std::string foot = remote_foot(r, share);  // first: it sets the share the call below reads
  // The game's own connecting screen tells the way in: the console stays where it was.
  if (remote_join_shown(r)) foot.clear();
  view.set_foot(std::move(foot), share);
  // Held every frame: a game's start or a load that ends meanwhile lets the console go.
  const bool joining = r.active && !view.foot().empty();
  if (joining || r.console_held) view.set_full(joining);
  r.console_held = joining;
}

namespace detail::remote {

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

}  // namespace detail::remote

const NetModule* join_module(const Remote& r) {
  if (const NetModule* m = window_module(r)) return m;
  return net_modules().empty() ? nullptr : net_modules().front();
}

bool remote_connect(Remote& r, const std::string& address, const JoinConfig& cfg,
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

namespace detail::remote {

double steady_s() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

constexpr double kAskAgainWithinS = 120;

}  // namespace detail::remote

void remote_leave_game(Remote& r, bool game_was_open) {
  const bool wanted = r.active || steady_s() - r.asked_at_s < kAskAgainWithinS;
  remote_disconnect(r);
  join_game_stop(r.join_game);
  r.left = false;  // the new game opens its own title, not a left server's
  if (!game_was_open && wanted) r.ask_again = r.asked;
  r.asked.clear();
}

bool remote_mount_program(Remote& r) {
  return r.active && r.joined != nullptr && r.joined->remote_multiplayer != nullptr &&
         r.mount_program && r.mount_program(r.joined->remote_multiplayer(r));
}

void remote_queue_frame(Remote& r, ge::console::Console& con) {
  for (const NetModule* m : net_modules())  // each game's join's own (Quake's follow and localid)
    if (m->quirks.each_frame != nullptr) m->quirks.each_frame(r, con);
  if (!r.ask_again.empty()) con.execute(std::exchange(r.ask_again, {}));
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

namespace detail::remote {

std::vector<uint8_t> oob_bytes(const std::string& text) {
  std::vector<uint8_t> b = {0xff, 0xff, 0xff, 0xff};
  b.insert(b.end(), text.begin(), text.end());
  b.push_back(0);
  return b;
}

double steady_now_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace detail::remote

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
  const NetModule* speaks = join_module(r);  // the port its address leaves out
  const uint16_t port = speaks != nullptr ? speaks->port : uint16_t{0};
  if (where.find(':') == std::string::npos && port != 0) where += ":" + std::to_string(port);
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
  serverstatus_step(r, now_s, said);  // `serverstatus`'s answer (serverstatus.hpp)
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

bool follow_due(Remote& r, bool free, int players) {
  constexpr int64_t kAskUs = 2'000'000;
  constexpr int kMostAsks = 3;
  Remote::FirstFollow& f = r.first_follow;
  if (!f.on) return false;
  const sh::MoveCmd& h = r.hands;
  if (!free || r.taps != 0 || h.buttons != 0 || h.forward != 0 || h.side != 0 || h.up != 0) {
    f.on = false;
    return false;
  }
  if (players != f.players) f = {.on = true, .players = players};
  if (players <= 0 || f.asks >= kMostAsks || (f.asks > 0 && r.now_us - f.asked_us < kAskUs))
    return false;
  f.asks++;
  f.asked_us = r.now_us;
  return true;
}

void remote_start(Remote& r, gn::Transport& t, const gn::Address& server, const JoinConfig& cfg) {
  remote_disconnect(r);
  r.transport = &t;
  r.server = server;
  r.server_name = gn::to_string(server);
  r.trace.where = r.server_name;
  if (const NetModule* module = join_module(r); module != nullptr) {
    r.joined = module;
    // The window's or the page's files when the join brings no reader of its own: without them the
    // map's checksum is 0, and a server that checks maps lets nobody in with that.
    JoinConfig with_files = cfg;
    if (!with_files.read_file && r.read_file)
      with_files.read_file = [&r](const std::string& gamedir, const std::string& path) {
        return r.read_file ? r.read_file(gamedir, path) : std::vector<uint8_t>{};
      };
    module->remote_start(r, with_files);
  }
}

void remote_teleporters(Remote& r, const ge::bsp::Map* level) {
  if (level != nullptr)
    r.tele.fill(ge::classic::level_teleporters(*level), ge::classic::level_pushers(*level));
  else
    r.tele = {};
  r.tele_guess = {};
  for (const NetModule* m : net_modules()) m->remote_teleporters(r, level);
}

void remote_world(Remote& r, const std::vector<sh::BrushModel>* models, const ge::bsp::Map* brushes,
                  const ge::bsp::Map* level) {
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
    if (r.watch_by != nullptr) r.watch_by->quirks.watch_close(r);
    r.watch.reset();
    r.watch_by = nullptr;
    r.active = false;
    return;
  }
  if (r.joined != nullptr) {
    r.joined->remote_stop(r);  // its goodbye, sent at once
    r.joined = nullptr;
  }
  r.sheet.map_repo_told.clear();  // its map repositories, forgotten at the page's next step
  if (r.login) {                  // friends told the player left, the login's sockets closed
    login_close(*r.login);
    presence_close(*r.login);
  }
  if (r.transport == &r.own) gn::close_transport(r.own);
  r.transport = nullptr;
  r.held_turn = {};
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

bool remote_has_voice(const Remote& r) {
  if (!r.active || r.joined == nullptr) return false;
  const JoinedEnd* j = joined_end(r);
  return j != nullptr && j->voice_on;  // our server's only
}

std::string remote_voice_route(Remote& r) {
  if (!remote_talking(r)) return "";
  const bool all = std::exchange(r.voice_to_all, false);
  if (r.talk != nullptr)
    if (const auto held = ge::console::talk_voice(*r.talk); held.on)
      return std::string(ge::console::chat_to_word(held.to));
  return all ? "all" : "";
}

bool remote_talking(const Remote& r) {
  if (!remote_has_voice(r)) return false;
  if (r.voice_open) return true;
  if (r.talk != nullptr && ge::console::talk_voice(*r.talk).on) return true;
  return r.voip_key != nullptr && r.voip_key->down();
}

namespace detail::remote {

// A broadcast watched: its whole frames read, their news kept together, nothing predicted.
RemoteStep watch_step(Remote& r, std::vector<std::string>& said) {
  client::Demo& d = r.demo;
  const bool live = r.watch_by->quirks.watch_take(r);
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
    r.why = live ? std::string("the broadcast ended") : r.watch_by->quirks.watch_why(r);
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

}  // namespace detail::remote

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
  const NetModule* module = join_module(r);
  if (module == nullptr || module->quirks.watch_open == nullptr) {
    // No stream of the game's own: a broadcast of ours, which the window plays as `-tv` does.
    if (module != nullptr && r.watch_tv && r.watch_tv(gn::to_string(to))) return true;
    error = "this game has no broadcasts to watch";
    return false;
  }
  if (!module->quirks.watch_open(r, to, name, password, error)) return false;
  r.watch_by = module;
  r.server = to;
  r.server_name = text;
  r.active = true;
  r.levels = 0;
  r.why.clear();
  return true;
}

namespace detail::remote {

// The window's settings its server reads, told to the server joined when they moved since the
// join (the game's row: Quake's `setinfo`, Quake II's whole user info again).
void user_info_step(Remote& r) {
  if (r.setting && r.joined != nullptr) r.joined->remote_user_info(r);
}

}  // namespace detail::remote

RemoteStep remote_step(Remote& r, double wall_s, std::vector<std::string>& said) {
  if (!r.active) return RemoteStep::waiting;
  if (r.watch) return watch_step(r, said);
  if (r.joined == nullptr) return RemoteStep::waiting;
  remote_rates_step(r, wall_s);  // $cl_pps and the other rates (remote_macros.hpp)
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
    return (r.watch_by->quirks.watch_live(r) ? "watching " : "asking to watch ") + r.server_name;
  return remote_stage_words(stage_of(r)) + r.server_name;
}

void remote_hands(Remote& r, const client::Moves& m, const ge::input::InputState& in,
                  const client::ControlSettings& c, double dt) {
  // The hands turn the view he sees, the server's turn in it: the pitch is held within its limits
  // there, not in the part of it sent. (Held in that part, a teleport walked into looking down
  // left him short of the range one way and turning past it, unseen, the other.)
  const sh::Vec3f held = r.held_turn;
  sh::Vec3f view = r.view + held;
  while (view.x > 180) view.x -= 360;
  while (view.x < -180) view.x += 360;
  client::ControlSettings feel = c;
  if (r.joined != nullptr && r.joined->pitch_limit > 0)
    feel.pitch_limit = std::min(feel.pitch_limit, r.joined->pitch_limit);
  client::turn_view(in, m, feel, dt, view);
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
  client::aim_turn_view(c, r.aim_turn, view, st.eye, at, (cmd.buttons & sh::kButtonAttack) != 0,
                        dt);
  r.view = view - held;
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

}  // namespace shooters_edge::net
