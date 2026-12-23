// JOIN A GAME: the server browser page any multiplayer game's menu opens. It asks the masters,
// the LAN, the player's favourites, the community masters, the rendezvous's list and web lists
// for servers, shows them filtered and sorted in the modern menu look, finds faster routes
// through forwarders, keeps its lists between sessions and joins the one picked.
// docs/networking.md § The server browser page.
//
// A game hands a `BrowserGame` to `open`, calls `frame` and `input` once a frame, and `draw` (or
// draws its own look from the readers and gives back its boxes with `take_layout`). `attach` puts
// the page's sb_ settings and its two commands on a console; without one the page keeps them in
// its own fields.
//
// A game's own filters (`BrowserGame::filters`) stand beside the shared ones (full, empty, mode,
// ping): each names a word its servers answer with and the values that hide one.
//
// ge:summary The server browser page: lists, filters, sort, caches, routes, joins, the modern look
// ge:keywords server-browser join-a-game sb_masters sb_sortservers sb_findroutes connectbr
// ge:keywords observebr server_browser masters-cache list-cache forwarder-routes favourites
// ge:keywords game-filter filter-choice server-marks
// ge:skill net ui
// ge:test tests/browser_server_browser_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "forward/routes.hpp"
#include "net/server_list.hpp"
#include "net/transport.hpp"
#include "ui/draw.hpp"
#include "ui/menu_view.hpp"

namespace ge::browser {

// One choice of a game's filter: with the filter's setting at `at`, a server whose word is `value`
// (any case) is hidden, or with `all_but` every server whose word is anything else. `words` is what
// the page says while it is in force ("NO FRIENDLY FIRE").
struct FilterChoice {
  int32_t at{1};
  std::string words;
  std::string value{"0"};
  bool all_but{false};
};

// A filter of the game's own, on the info word `key` its servers answer with; a server that does
// not send the word is taken to say `unsaid`. The player's choice is the game's setting `setting`
// (registered by the game; "" or a console without it: the page remembers). A press steps through
// `choices` in order, then back to `all`, at which every server shows, as at a value no choice has.
//
//   {"FRIENDLY FIRE", "cl_list_ff", "ff", {{1, "NO FRIENDLY FIRE", "0", true},
//                                         {2, "FRIENDLY FIRE ONLY", "0"}}}
struct GameFilter {
  std::string name;
  std::string setting;
  std::string key;
  std::vector<FilterChoice> choices;
  int32_t all{0};
  std::string unsaid{"0"};
};

// What the game gives the page. A null `query.status`: nothing to ask. A null `routes.ask`: no
// routes are looked for. The three transports are a lab's, in place of the page's own sockets.
struct BrowserGame {
  std::string name{"ge"};  // the user agent web lists are fetched with
  net::ServerQuery query;
  forward::RouteQuery routes;
  std::vector<std::string> masters;  // host:port words the install names
  uint16_t lan_first{27500};
  uint16_t lan_last{27505};
  uint16_t master_port{27000};
  std::vector<GameFilter> filters;  // shown in this order, pressed by the keys 1 to 9
  std::string folder;               // where sb/ is kept ("": nothing is kept)
  std::function<std::optional<std::string>(const std::string& name)> read;
  net::Transport* list_net{nullptr};
  net::Transport* rendezvous_net{nullptr};
  net::Transport* forwarder_net{nullptr};
};

// The keys of one frame, already told apart by the game; the pointer in frame pixels.
struct BrowserInput {
  bool back{false};
  bool refresh{false};
  bool join{false};
  bool up{false};
  bool down{false};
  bool left{false};
  bool right{false};
  bool flip{false};
  bool full{false};
  bool empty{false};
  bool mode{false};
  bool ping{false};
  int filter{-1};  // the game's filter pressed (the key 1 is 0), -1 none
  ui::Vec2 pointer;
  bool moved{false};
  bool click{false};
};

enum class BrowserResult : uint8_t { none, leave, join, door };

// A box a look drew and what a click on it does; `door` names the page below for `Press::door`,
// `filter` the game's filter for `Press::filter`.
enum class Press : uint8_t {
  join,
  leave,
  refresh,
  sort,
  up,
  down,
  full,
  empty,
  mode,
  ping,
  door,
  filter
};
struct LookButton {
  Press press{Press::join};
  ui::Rect box;
  std::string door;
  int filter{-1};
};

// A game's own knob in place of sb_sortservers, bound to its own setting: `column` 99 is off
// (the start).
struct OwnKnobs {
  int32_t column{99};
};

class ServerBrowser {
 public:
  ServerBrowser();
  ~ServerBrowser();
  ServerBrowser(const ServerBrowser&) = delete;
  ServerBrowser& operator=(const ServerBrowser&) = delete;

  // The settings and connectbr, observebr on `con` (kept for the page's life).
  void attach(console::Console& con);
  OwnKnobs& own();

  // One open's words in place of the configured sources (favorites://, broadcast://, quake2://,
  // file:///, web lists), used up by the next `open`.
  void use_sources(std::vector<std::string> words);
  // False with the reason in `note()`.
  bool open(const BrowserGame& game);
  void refresh();
  void frame(double seconds);
  BrowserResult input(const BrowserInput& in);

  // The modern look over the whole frame, or a game's own: `first_row` for `fits` rows, then
  // the boxes it drew.
  void draw(ui::DrawList& out, const ui::MenuStyle& style);
  int first_row(int fits);
  void take_layout(std::vector<ui::Rect> rows, std::vector<LookButton> buttons);
  const std::vector<std::string>& problems() const;

  // Read by either look.
  bool refreshing() const;
  bool asks_masters() const;  // any master, a community one or a web list
  bool hide_full() const;
  bool hide_empty() const;
  std::string mode_shown() const;
  int ping_bound() const;
  const net::ServerList& list() const;
  const std::vector<int>& rows() const;
  int selected() const;
  std::string sort_words() const;
  std::string filter_label() const;
  int hidden() const;
  // The game's filters, and what the one at `index` says now ("": it shows every server).
  const std::vector<GameFilter>& filters() const;
  std::string filter_words(int index) const;
  std::string note() const;
  int64_t clock_us() const;
  // The ping column's words for entry `index`, and its best route.
  std::string latency_text(int index) const;
  std::optional<forward::Route> route_to(int index) const;
  std::string path_summary() const;

  // After `input` said join or door.
  const std::string& address() const;  // the selected server, printed
  const std::string& reach() const;    // a listed match behind a home router, else ""
  bool hide_on_join() const;           // sb_autohide
  const std::string& door() const;
  // Join `target` by the fastest route found, watching with `watch` (connectbr, observebr).
  void route_join(std::string_view target, bool watch);

  struct State;

 private:
  std::unique_ptr<State> st_;
};

}  // namespace ge::browser
