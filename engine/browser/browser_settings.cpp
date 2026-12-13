// The server browser page's player settings (every sb_ name, its help and values) bound to the
// page's fields, its two commands, and the few ways it writes to or reads from a console.
//
// ge:summary The server browser page's sb_ settings, connectbr and observebr, console helpers
// ge:keywords server-browser sb-settings sb_lan sb_hubmasters sb_rendezvous sb_liveupdate
// ge:keywords sb_showproxies sb_listcache sb_mastercache connectbr observebr settings-table
// ge:skill net console
// ge:test tests/browser_server_browser_test.cpp

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

#include "browser/browser_state.hpp"

namespace ge::browser {
namespace {

using console::CvarKind;
using console::CvarSpec;
using Target = console::CvarTarget;

// A setting and where its value lives in the page's knobs.
struct Setting {
  CvarSpec spec;
  Target (*at)(Knobs&);
};

constexpr uint32_t kKeep = console::kArchive;
constexpr std::string_view kOnByDefault = "0: no; 1: yes (the default)";
constexpr std::string_view kOffByDefault = "0: no (the default); 1: yes";

CvarSpec flag(std::string_view name, bool on, std::string_view help, std::string_view values,
              std::string_view related = {}) {
  return {.name = name,
          .fallback = on ? "1" : "0",
          .flags = kKeep,
          .help = help,
          .kind = CvarKind::boolean,
          .values = values,
          .related = related};
}

CvarSpec words(std::string_view name, std::string_view fallback, std::string_view help,
               std::string_view values, std::string_view related = {}) {
  return {.name = name,
          .fallback = fallback,
          .flags = kKeep,
          .help = help,
          .kind = CvarKind::text,
          .values = values,
          .related = related};
}

CvarSpec whole(std::string_view name, std::string_view fallback, double lo, double hi,
               std::string_view help, std::string_view values, std::string_view related = {}) {
  return {.name = name,
          .fallback = fallback,
          .flags = kKeep,
          .help = help,
          .kind = CvarKind::integer,
          .min = lo,
          .max = hi,
          .values = values,
          .related = related};
}

const std::vector<Setting>& settings() {
  static const std::vector<Setting> table = {
      // Where servers come from.
      {flag("sb_lan", true, "Whether JOIN A GAME looks for servers on the LAN, by a broadcast.",
            "0: no; 1: yes (the default)", "sb_masters"),
       [](Knobs& k) -> Target { return &k.from.lan; }},
      {words("sb_masters", "",
             "The masters JOIN A GAME asks for their servers, beside those the loaded game's own "
             "server lists name.",
             "\"\": none of your own (the default); TEXT: host:port words with spaces between",
             "sb_servers sb_mastercache"),
       [](Knobs& k) -> Target { return &k.from.masters; }},
      {words("sb_hubmasters", "",
             "The community masters JOIN A GAME asks: the ones our own servers announce "
             "themselves to (sv_master), a hub's.",
             "\"\": none (the default); TEXT: host:port words with spaces between (port 27900 "
             "when none is given)",
             "sv_master sb_mastercache"),
       [](Knobs& k) -> Target { return &k.from.hubmasters; }},
      {words("sb_rendezvous", "",
             "The rendezvous whose list JOIN A GAME reads: the matches our own servers and "
             "windows list there (sv_visibility listed), even behind a home router.",
             "\"\": none (the default); TEXT: host:port (port 3478 when none is given)",
             "sb_masters sv_visibility"),
       [](Knobs& k) -> Target { return &k.from.rendezvous; }},
      {words("sb_servers", "", "The servers JOIN A GAME always asks, your favourites.",
             "\"\": none (the default); TEXT: host:port words with spaces between", "sb_masters"),
       [](Knobs& k) -> Target { return &k.from.servers; }},
      // What is hidden.
      {flag("sb_hidefull", false,
            "Whether JOIN A GAME hides the servers with every slot taken (F).",
            "0: shows them (the default); 1: hides them", "sb_hideempty"),
       [](Knobs& k) -> Target { return &k.hide.full; }},
      {flag("sb_hideempty", false,
            "Whether JOIN A GAME hides the servers nobody is playing on (E).",
            "0: shows them (the default); 1: hides them", "sb_hidenotempty sb_hidefull"),
       [](Knobs& k) -> Target { return &k.hide.empty; }},
      {words("sb_mode", "",
             "The one mode JOIN A GAME shows (M steps through those the servers name).",
             "\"\": every mode (the default); TEXT: a mode, such as ffa, team, duel or coop",
             "sb_info_filter"),
       [](Knobs& k) -> Target { return &k.hide.mode; }},
      {whole("sb_maxping", "0", 0, 999, "The highest ping JOIN A GAME shows, in milliseconds (P).",
             "0: any ping (the default); 1-999: hide servers slower than this", "sb_showping"),
       [](Knobs& k) -> Target { return &k.hide.ping_cap; }},
      {flag("sb_hidenotempty", false, "Whether JOIN A GAME hides the servers somebody is on.",
            "0: shows them (the default); 1: only the empty servers are listed",
            "sb_hidedead sb_showplayers"),
       [](Knobs& k) -> Target { return &k.hide.busy; }},
      {flag("sb_hidedead", true, "Whether JOIN A GAME hides the servers that didn't answer.",
            "0: lists them with no ping; 1: hides them (the default)", "sb_hideempty sb_hidefull"),
       [](Knobs& k) -> Target { return &k.hide.silent; }},
      {flag("sb_hidehighping", false, "Whether JOIN A GAME hides the servers above sb_pinglimit.",
            "0: shows them (the default); 1: hides them"),
       [](Knobs& k) -> Target { return &k.hide.slow; }},
      {whole("sb_pinglimit", "80", 0, 999,
             "The ping above which sb_hidehighping hides a server, in milliseconds.",
             "80: the default; 0-999: that many milliseconds"),
       [](Knobs& k) -> Target { return &k.hide.slow_ms; }},
      {words("sb_info_filter", "",
             "Words on the servers' own settings that show or hide them in JOIN A GAME.",
             "\"\": every server (the default); TEXT: +key or -key words, each with =pattern if "
             "you like, such as +map=dm or -*gamedir=fortress",
             "sb_mode"),
       [](Knobs& k) -> Target { return &k.hide.info; }},
      // The columns and the facts.
      {flag("sb_showaddress", false, "Whether JOIN A GAME shows each server's address.",
            kOffByDefault, "sb_showmap sb_showping"),
       [](Knobs& k) -> Target { return &k.show.address; }},
      {flag("sb_showping", true, "Whether JOIN A GAME shows each server's ping.", kOnByDefault,
            "sb_maxping"),
       [](Knobs& k) -> Target { return &k.show.ping; }},
      {flag("sb_showgamedir", false, "Whether JOIN A GAME shows the game folder each server runs.",
            kOffByDefault, "sb_showmap"),
       [](Knobs& k) -> Target { return &k.show.game; }},
      {flag("sb_showmap", true, "Whether JOIN A GAME shows each server's map.", kOnByDefault,
            "sb_showplayers"),
       [](Knobs& k) -> Target { return &k.show.map; }},
      {flag("sb_showplayers", true, "Whether JOIN A GAME shows each server's players and slots.",
            kOnByDefault, "sb_hidenotempty sb_showping"),
       [](Knobs& k) -> Target { return &k.show.players; }},
      {flag("sb_showfraglimit", false, "Whether JOIN A GAME shows each server's frag limit.",
            kOffByDefault, "sb_showtimelimit"),
       [](Knobs& k) -> Target { return &k.show.frags; }},
      {flag("sb_showtimelimit", false, "Whether JOIN A GAME shows each server's time limit.",
            kOffByDefault, "sb_showfraglimit"),
       [](Knobs& k) -> Target { return &k.show.time; }},
      {flag("sb_status", true, "Whether JOIN A GAME shows the selected server's facts and players.",
            "0: no; 1: yes (the default)", "sb_liveupdate"),
       [](Knobs& k) -> Target { return &k.show.facts; }},
      {words("sb_sortservers", "32",
             "How JOIN A GAME sorts its servers: column codes, the first that differs deciding.",
             "\"\": the busy servers first; TEXT: codes 1 name, 2 address, 3 ping, 4 game, 5 map, "
             "6 players, 7 frag limit, 8 time limit, m mode, s skill, a - before the ones to sort "
             "high to low (32, the default: by ping, then address)",
             "sb_showping"),
       [](Knobs& k) -> Target { return &k.order; }},
      // The pace of the asking.
      {whole("sb_inforetries", "3", 1, 10,
             "How many times JOIN A GAME asks a server before giving it up.",
             "3: the default; 1-10: that many queries", "sb_infotimeout sb_infospersec"),
       [](Knobs& k) -> Target { return &k.pace.server_tries; }},
      {whole("sb_infotimeout", "1000", 100, 10000,
             "How long JOIN A GAME waits for a server before asking again.",
             "1000: the default; 100-10000: that many milliseconds", "sb_inforetries"),
       [](Knobs& k) -> Target { return &k.pace.server_wait_ms; }},
      {whole("sb_infospersec", "100", 10, 1000, "How many servers JOIN A GAME asks a second.",
             "100: the default; 10-1000: that many queries a second", "sb_inforetries"),
       [](Knobs& k) -> Target { return &k.pace.per_second; }},
      {whole("sb_masterretries", "3", 1, 10,
             "How many times JOIN A GAME asks a master for its servers.",
             "3: the default; 1-10: that many asks", "sb_mastertimeout sb_masters"),
       [](Knobs& k) -> Target { return &k.pace.master_tries; }},
      {whole("sb_mastertimeout", "1000", 100, 10000,
             "How long JOIN A GAME waits for a master before asking again.",
             "1000: the default; 100-10000: that many milliseconds", "sb_masterretries"),
       [](Knobs& k) -> Target { return &k.pace.master_wait_ms; }},
      {CvarSpec{.name = "sb_liveupdate",
                .fallback = "2",
                .flags = kKeep,
                .help = "How often JOIN A GAME asks the selected server again, so its players "
                        "and scores stay current.",
                .kind = CvarKind::number,
                .min = 0,
                .max = 60,
                .values = "0: never; 2: every 2 seconds (the default); 1-60: that many seconds",
                .related = "sb_status"},
       [](Knobs& k) -> Target { return &k.pace.live_s; }},
      {whole("sb_autohide", "1", 0, 2, "Whether joining a server from JOIN A GAME closes the menu.",
             "0: the menu stays open; 1: it closes (the default); 2: it closes too",
             "sb_autoupdate"),
       [](Knobs& k) -> Target { return &k.keep.close_on_join; }},
      {flag("sb_colorservers", false,
            "Whether JOIN A GAME colours each server: grey when locked, green when very near.",
            "0: no (the default); 1: grey for a password or a cheat guard, green under 30 ms",
            "sb_maxping"),
       [](Knobs& k) -> Target { return &k.show.tint; }},
      // Forwarders.
      {flag("sb_findroutes", false,
            "Whether JOIN A GAME looks for faster routes to the servers through forwarders.",
            "0: no (the default); 1: yes, and joining goes the fastest way",
            "cl_proxyaddr sb_ignore_proxy"),
       [](Knobs& k) -> Target { return &k.hops.find; }},
      {whole("sb_showproxies", "1", 0, 2,
             "Whether JOIN A GAME lists the forwarders among the servers.",
             "0: hidden; 1: listed (the default); 2: only the forwarders", "sb_findroutes"),
       [](Knobs& k) -> Target { return &k.show.forwarders; }},
      {words("sb_ignore_proxy", "", "Forwarders JOIN A GAME leaves out of its routes.",
             "\"\": none (the default); TEXT: addresses, or parts of them, with spaces between",
             "sb_findroutes"),
       [](Knobs& k) -> Target { return &k.hops.skip; }},
      {whole("sb_proxinfopersec", "10", 1, 100, "How many forwarders JOIN A GAME asks a second.",
             "10: the default; 1-100: that many a second", "sb_proxretries"),
       [](Knobs& k) -> Target { return &k.hops.per_second; }},
      {whole("sb_proxretries", "3", 1, 10,
             "How many times JOIN A GAME asks a forwarder for its servers.",
             "3: the default; 1-10: that many asks", "sb_proxtimeout"),
       [](Knobs& k) -> Target { return &k.hops.tries; }},
      {whole("sb_proxtimeout", "1000", 100, 10000,
             "How long JOIN A GAME waits for a forwarder before asking again.",
             "1000: the default; 100-10000: that many milliseconds", "sb_proxretries"),
       [](Knobs& k) -> Target { return &k.hops.wait_ms; }},
      // Kept between sessions.
      {flag("sb_listcache", false,
            "Whether JOIN A GAME keeps its list between sessions, shown at once the next time.",
            "0: no (the default); 1: yes, in sb/servers.txt in the game's folder",
            "sb_mastercache"),
       [](Knobs& k) -> Target { return &k.keep.list; }},
      {flag("sb_mastercache", true,
            "Whether each master's last list is kept, asked when the master is silent.",
            "0: no; 1: yes (the default), in sb/cache in the game's folder",
            "sb_listcache sb_masters"),
       [](Knobs& k) -> Target { return &k.keep.masters; }},
      {flag("sb_autoupdate", true,
            "Whether JOIN A GAME looks for servers again each time it opens.",
            "0: the last list stays until you press R; 1: yes (the default)",
            "sb_autohide sb_listcache"),
       [](Knobs& k) -> Target { return &k.keep.reopen; }},
  };
  return table;
}

// The two route joins: each word's command, its help, what it relates to, and whether it watches.
struct RouteCommand {
  std::string_view word, help, related;
  bool watch;
};
constexpr std::array<RouteCommand, 2> kRouteCommands = {{
    {"connectbr",
     "connectbr <host>[:port]: Joins a server by the fastest route the server browser found.",
     "connect observebr", false},
    {"observebr",
     "observebr <host>[:port]: Watches a server by the fastest route the server browser found.",
     "connectbr", true},
}};

// Text a console would set, written straight into a field.
struct Writer {
  const std::string& text;
  void operator()(std::monostate) const {}
  void operator()(std::string* f) const { *f = text; }
  void operator()(bool* f) const { *f = std::atof(text.c_str()) != 0; }
  void operator()(int32_t* f) const { *f = static_cast<int32_t>(std::atof(text.c_str())); }
  void operator()(uint32_t* f) const { *f = static_cast<uint32_t>(std::atof(text.c_str())); }
  void operator()(double* f) const { *f = std::atof(text.c_str()); }
  void operator()(float* f) const { *f = static_cast<float>(std::atof(text.c_str())); }
};

}  // namespace

void ServerBrowser::attach(console::Console& con) {
  State& st = *st_;
  st.con = &con;
  for (const Setting& row : settings()) {
    const Target where = row.at(st.k);
    std::visit(
        [&](auto field) {
          if constexpr (std::is_pointer_v<decltype(field)>) con.cvars().bind(row.spec, field);
        },
        where);
  }
  for (const RouteCommand& c : kRouteCommands) {
    const bool watch = c.watch;
    const std::string word(c.word);
    con.add_command(word, c.help,
                    [this, watch, word](console::Console& on, const console::Args& a) {
                      if (a.size() >= 2) {
                        route_join(a[1], watch);
                        return;
                      }
                      on.print(word + ": name a server (" + word + " 192.168.1.20)");
                    });
    con.set_command_related(word, c.related);
  }
}

void ServerBrowser::State::put(std::string_view name, std::string_view value) {
  if (con != nullptr) {
    con->cvars().set(name, value, console::Source::code);
    return;
  }
  const std::string text(value);
  const auto row = std::find_if(settings().begin(), settings().end(),
                                [&](const Setting& s) { return s.spec.name == name; });
  if (row != settings().end()) std::visit(Writer{text}, row->at(k));
}

const console::Cvar* ServerBrowser::State::other(std::string_view name) const {
  return con == nullptr ? nullptr : con->cvars().find(name);
}

void ServerBrowser::State::say(std::string_view line) {
  if (con != nullptr) con->print(line);
}

OwnKnobs& ServerBrowser::own() { return st_->own; }

}  // namespace ge::browser
