// The server browser page's player settings (every sb_ name, its help and values) bound to the
// page's fields, its three commands, and the few ways it writes to or reads from a console.
//
// ge:summary The server browser page's sb_ settings, connectbr and observebr, console helpers
// ge:keywords server-browser sb-settings sb_lan sb_hubmasters sb_rendezvous sb_liveupdate
// ge:keywords connectbr observebr quickjoin settings-table
// ge:skill net console
// ge:test tests/serverlist_server_browser_test.cpp

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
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

// One each game keeps for itself: another game's servers, modes and mods are not this one's.
CvarSpec per_game(CvarSpec spec, uint32_t more = 0) {
  spec.flags |= console::kPerGame | more;
  return spec;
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

template <size_t kSlot>
Setting saved_search(std::string_view name, std::string_view fallback = "") {
  return {words(name, fallback,
                "A search JOIN A GAME keeps under this number, turned on and off by its key.",
                "\"\": free; TEXT: NAME=words, the words as in the search line with '' for a "
                "double quote, such as KTX NEAR=ktx ping:<40 players:>0",
                "sb_filters"),
          [](Knobs& k) -> Target { return &k.saved.slots[kSlot]; }};
}

const std::vector<Setting>& settings() {
  static const std::vector<Setting> table = {
      // Where servers come from.
      {flag("sb_lan", true, "Whether JOIN A GAME looks for servers on the LAN, by a broadcast.",
            "0: no; 1: yes (the default)", "sb_masters"),
       [](Knobs& k) -> Target { return &k.from.lan; }},
      {words("sb_masters", "",
             "The masters JOIN A GAME asks for their servers, beside those the loaded game's own "
             "server lists name and the files in servers/masters, where they move when the page "
             "opens.",
             "\"\": none of your own (the default); TEXT: host:port words with spaces between",
             "sb_servers"),
       [](Knobs& k) -> Target { return &k.from.masters; }},
      {words("sb_hubmasters", "",
             "The community masters JOIN A GAME asks: the ones our own servers announce "
             "themselves to (sv_master), a hub's.",
             "\"\": none (the default); TEXT: host:port words with spaces between (port 27900 "
             "when none is given)",
             "sv_master"),
       [](Knobs& k) -> Target { return &k.from.hubmasters; }},
      {words("sb_hubs", "",
             "The hubs JOIN A GAME reads once a minute: a hub knows who plays where, and which "
             "matches can be watched, before any server is asked.",
             "\"\": none (the default); TEXT: web addresses with spaces between "
             "(https://hub.example.org)",
             "sb_hubmasters sb_masters"),
       [](Knobs& k) -> Target { return &k.from.hubs; }},
      {words("sb_rendezvous", "",
             "The rendezvous whose list JOIN A GAME reads: the matches our own servers and "
             "windows list there (sv_visibility listed), even behind a home router.",
             "\"\": none (the default); TEXT: host:port (port 3478 when none is given)",
             "sb_masters sv_visibility"),
       [](Knobs& k) -> Target { return &k.from.rendezvous; }},
      {per_game(words("sb_servers", "",
                      "The servers JOIN A GAME always asks and shows first, your favourites. "
                      "Each game keeps its own.",
                      "\"\": none (the default); TEXT: host:port words with spaces between",
                      "sb_masters"),
                console::kOldToAll),
       [](Knobs& k) -> Target { return &k.from.servers; }},
      {words("sb_friends", "",
             "Your friends: the servers they are on stand near the top of JOIN A GAME.",
             "\"\": none (the default); TEXT: names with semicolons between, colours and capitals "
             "left out",
             "sb_servers"),
       [](Knobs& k) -> Target { return &k.from.friends; }},
      // The saved searches.
      {words("sb_filters", "", "The saved searches JOIN A GAME has on.",
             "\"\": none (the default); TEXT: their numbers, such as 13 for the first and third",
             "sb_filter1"),
       [](Knobs& k) -> Target { return &k.saved.on; }},
      saved_search<0>("sb_filter1", "PLAYERS=players:>0"),
      saved_search<1>("sb_filter2", "NEAR=ping:<60"),
      saved_search<2>("sb_filter3"),
      saved_search<3>("sb_filter4"),
      saved_search<4>("sb_filter5"),
      saved_search<5>("sb_filter6"),
      saved_search<6>("sb_filter7"),
      saved_search<7>("sb_filter8"),
      saved_search<8>("sb_filter9"),
      // What is hidden.
      {flag("sb_hidefull", false,
            "Whether JOIN A GAME hides the servers with every slot taken (F).",
            "0: shows them (the default); 1: hides them", "sb_hideempty"),
       [](Knobs& k) -> Target { return &k.hide.full; }},
      {flag("sb_hideempty", false,
            "Whether JOIN A GAME hides the servers nobody is playing on (E).",
            "0: shows them (the default); 1: hides them", "sb_hidenotempty sb_hidefull"),
       [](Knobs& k) -> Target { return &k.hide.empty; }},
      {per_game(
           words("sb_mode", "",
                 "The one mode JOIN A GAME shows (M steps through those the servers name).",
                 "\"\": every mode (the default); TEXT: a mode, such as ffa, team, duel or coop",
                 "sb_info_filter")),
       [](Knobs& k) -> Target { return &k.hide.mode; }},
      {per_game(words("sb_mod", "", "The one game or mod folder JOIN A GAME shows.",
                      "\"\": every mod (the default); TEXT: a folder, as the servers name it",
                      "sb_mode sb_showgamedir")),
       [](Knobs& k) -> Target { return &k.hide.mod; }},
      {flag("sb_hideonlybots", false,
            "Whether JOIN A GAME hides the servers with bots on and no people.",
            "0: shows them (the default); 1: hides them", "sb_hideempty"),
       [](Knobs& k) -> Target { return &k.hide.only_bots; }},
      {flag("sb_hidelocked", false, "Whether JOIN A GAME hides the servers that take a password.",
            "0: shows them (the default); 1: hides them", "sb_hidefull"),
       [](Knobs& k) -> Target { return &k.hide.locked; }},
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
      {words(
           "sb_columns", "",
           "The columns JOIN A GAME has, from the left; C on the page arranges them.",
           "\"\": those the sb_show settings name (the default); TEXT: names with spaces between, "
           "of name map mode mod state address skill fraglimit timelimit players bots ping",
           "sb_sortservers sb_showmap"),
       [](Knobs& k) -> Target { return &k.columns; }},
      {words("sb_sortservers", "32",
             "How JOIN A GAME sorts its servers: column codes, the first that differs deciding.",
             "\"\": the busy servers first; TEXT: codes 1 name, 2 address, 3 ping, 4 game, 5 map, "
             "6 players, 7 frag limit, 8 time limit, m mode, s skill, a - before the ones to sort "
             "high to low (32, the default: by ping, then address)",
             "sb_showping"),
       [](Knobs& k) -> Target { return &k.order; }},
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
      // Forwarders.
      {flag("sb_findroutes", false,
            "Whether JOIN A GAME looks for faster routes to the servers through forwarders.",
            "0: no (the default); 1: yes, and joining goes the fastest way", "cl_proxyaddr"),
       [](Knobs& k) -> Target { return &k.hops.find; }},
      {flag("sb_autoupdate", true,
            "Whether JOIN A GAME looks for servers again each time it opens.",
            "0: the last list stays until you press R; 1: yes (the default)", "sb_autohide"),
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
     "observe connectbr", true},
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
          if constexpr (std::is_pointer_v<decltype(field)>) {
            // Another page registered it on this console first: this one's field follows it too.
            console::Cvar& c = con.cvars().bind(row.spec, field);
            if (c.target == where || std::find(c.also.begin(), c.also.end(), where) != c.also.end())
              return;
            c.also.push_back(where);
            console::write_fields(c);
          }
        },
        where);
  }
  for (const RouteCommand& c : kRouteCommands) {
    const bool watch = c.watch;
    const std::string word(c.word);
    con.add_command(
        word, c.help, [this, watch, word](console::Console& on, const console::Args& a) {
          if (a.size() >= 2) {
            route_join(a[1], watch);
            return;
          }
          on.print(
              std::string(word).append(": name a server (").append(word).append(" 192.168.1.20)"));
        });
    con.set_command_related(word, c.related);
  }
  con.add_command("quickjoin",
                  "quickjoin: Joins the best server the server browser's search and filters leave.",
                  [this](console::Console&, const console::Args&) { quick_join(); });
  con.set_command_related("quickjoin", "connectbr sb_filters");
}

void ServerBrowser::State::put(std::string_view name, std::string_view value) {
  if (con != nullptr) {
    const console::Cvar* c = con->cvars().find(name);
    const bool per_game = c != nullptr && (c->flags & console::kPerGame) != 0;  // the loaded game's
    con->cvars().set(name, value, per_game ? console::Source::local : console::Source::code);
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

const std::vector<GameFilter>& ServerBrowser::filters() const { return st_->marks.filters; }

std::string ServerBrowser::filter_words(int index) const {
  return st_->marks.words(index, st_->con);
}

}  // namespace ge::serverlist
