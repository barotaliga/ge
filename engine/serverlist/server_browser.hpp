// JOIN A GAME: the server browser page any multiplayer game's menu opens. It asks the masters,
// the LAN, the player's favourites, the community masters, the rendezvous's list and web lists
// for servers, shows them filtered and sorted in the modern menu look, finds faster routes
// through forwarders and joins the one picked. The servers a game has met are kept
// (server_index.hpp): they show the moment the page opens, `stale` until they answer, and the
// network is asked only what has aged. `set_search` narrows the list to a player's words
// (server_search.hpp). docs/networking.md § The server browser page.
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
// ge:keywords game-filter filter-choice server-marks saved-filter wait-for-slot friends-on
// ge:keywords map-picture server-look own-keys arrange-columns
// ge:skill net ui
// ge:test tests/serverlist_server_browser_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "hops/forward/routes.hpp"
#include "net/server_list.hpp"
#include "net/server_record.hpp"
#include "net/shared_servers.hpp"
#include "net/transport.hpp"
#include "serverlist/game_filter.hpp"
#include "serverlist/server_index.hpp"
#include "serverlist/server_search.hpp"
#include "ui/draw.hpp"
#include "ui/menu_view.hpp"

namespace ge::ui {
struct PageLetters;
}

namespace ge::serverlist {

// What a key or a click asks for.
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
  filter,
  saved,
  watch,
  favourite,
  wait,
  find,  // a look that draws a search line gives its box: UP from the first row goes there too
  panel,
  preview,
  friended,
  save,
  quick,
  routes,
  columns,
  flip
};

// What the game gives the page. A null `query.status`: nothing to ask. A null `routes.ask`: no
// routes are looked for. The four transports are a lab's, in place of the page's own sockets.
struct BrowserGame {
  std::string name{"ge"};  // the user agent web lists are fetched with
  net::ServerQuery query;
  forward::RouteQuery routes;
  std::vector<std::string> masters;  // host:port words the install names
  // The masters the game ships, of every game its programs know (net/shared_servers.hpp): those
  // of `id` are asked, but for the ones the player switched off.
  std::span<const net::ShippedServer> shipped;
  uint16_t lan_first{27500};
  uint16_t lan_last{27505};
  uint16_t master_port{27000};
  std::vector<GameFilter> filters;  // shown in this order, stepped by a click
  // Whose servers a hub's list (sb_hubs) gives this page, as the hub names the game; "": every
  // server of it.
  std::string hub_game;
  // The servers met are kept in `<folder>/servers/<id>.servers`; either "": in memory alone.
  std::string folder;
  std::string id;  // the game's, as its folder names it
  // The servers folder itself, in place of `<folder>/servers`; "": that one.
  std::string servers_folder;
  // For a program beside the game: servers asked every time and never taken for favourites; and
  // whether the player's own lists (sb_masters) may be moved into the servers folder, which a
  // program that only reads his settings leaves to the game.
  std::vector<net::Address> also;
  bool moves_lists{true};
  ServerWords words;  // how the search reads its names and maps
  std::function<std::optional<std::string>(const std::string& name)> read;
  // What a join takes, each null where the game does not say: whether the player has the map, what
  // else the server asks for in words ("PASSWORD"), and the console command that watches its match
  // ("": it can't be; no function: the console's `observe <address>`, where the game has it).
  std::function<bool(const std::string& map)> has_map;
  std::function<std::vector<std::string>(const net::ServerInfo&)> needs;
  std::function<std::string(const net::ServerInfo&, const net::Address&)> watch;
  // Drawn into the box: a map's picture (false: none, or not yet; asked for the picked server
  // while the list is open too), and the game's own scoreboard in the look at one server (false:
  // the page lists who is there).
  std::function<bool(ui::DrawList&, const ui::Rect&, const std::string& map)> map_picture;
  std::function<bool(ui::DrawList&, const ui::Rect&, const net::ServerInfo&)> board;
  // Keys other than the page's own (`ServerBrowser::key_words`): one letter ("T") is read off the
  // typed text in place of the page's; a longer name ("SHIFT+ENTER") is only told, and the game
  // sets the key's field in `BrowserInput` itself.
  std::vector<std::pair<Press, std::string>> keys;
  // In the look at one server UP and DOWN pick a player, for a board that lists them down, and LEFT
  // and RIGHT the server. False: the other way round.
  bool players_by_rows{false};
  net::Transport* list_net{nullptr};
  net::Transport* rendezvous_net{nullptr};
  net::Transport* forwarder_net{nullptr};
  net::Transport* wait_net{nullptr};
  std::function<int64_t()> unix_now;  // a lab's clock in unix seconds, in place of the computer's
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
  bool watch{false};
  bool favourite{false};
  bool wait{false};      // for a place on a full server; again: no longer
  int saved{-1};         // the saved filter pressed (the key 1 is 0), -1 none
  int filter{-1};        // the game's filter pressed, -1 none
  bool find{false};      // to the search line
  bool panel{false};     // V, or a game's TAB: the filters
  bool preview{false};   // SPACE: the server's match
  bool columns{false};   // C: the columns' own list
  bool friended{false};  // the player picked in the preview: a friend, or no longer
  bool quick{false};     // join the best server listed (`quick_join`)
  bool routes{false};    // sb_findroutes on or off
  bool save{false};      // the typed words under the first free number, or that number freed
  bool page_up{false}, page_down{false}, home{false}, end{false};
  bool erase{false};   // BACKSPACE
  bool remove{false};  // DELETE: the typed words go
  // The text typed this frame, a space with it. On the search line it is the words; elsewhere the
  // page reads its own letters off it, so a game hands over either these or the fields above for a
  // letter, never both: / or F find, T watch, Q wait, L favourite, K save, V the filters, R
  // refresh, O the sort turned, E M P empty, mode and ping, N in the preview friend, J quick join,
  // X routes, C the columns, 1 to 9 the saved filters.
  std::string typed;
  int wheel{0};  // rows down
  ui::Vec2 pointer;
  bool moved{false};
  bool click{false};
};

// `join`: the console has the command, a join or a watch; the page is done.
enum class BrowserResult : uint8_t { none, leave, join, door };

// `list`: the servers. `preview`: the picked one's match as it stands, UP and DOWN going on to the
// next server, LEFT and RIGHT along its players. `filters`: every filter as a row to step.
// `columns`: every column, LEFT and RIGHT to move the picked one, ENTER to hide or show it.
enum class BrowserView : uint8_t { list, preview, filters, columns };

// Where a row stands in the list: the groups in this order, each by the sort.
enum class ServerGroup : uint8_t { favourites, friends, recent, others };

// A search the player keeps under a number.
struct SavedFilter {
  std::string name;
  std::string words;  // "": the number is free
  bool on{false};
};

// A filter as a panel shows it.
struct FilterRow {
  std::string name;
  std::string value;
  bool on{false};  // it hides something
};

struct ServerFacts {
  bool locked{false};
  bool full{false};  // no place for a player
  bool map_missing{false};
  std::vector<std::string> needs;
  bool watchable{false};
};

struct WaitingFor {
  net::Address address;
  std::string name;
  int seconds{0};
  int people{0}, slots{0};  // by its last answer
};

// A box a look drew and what a click on it does; `door` names the page below for `Press::door`,
// `filter` the game's filter for `Press::filter`, or the saved one's number for `Press::saved`.
struct LookButton {
  Press press{Press::join};
  ui::Rect box;
  std::string door;
  int filter{-1};
};

// How a game dresses the page: a frame less than the window leaves room for rows of its own.
struct BrowserDress {
  ui::Rect frame;  // no size: the whole window
  std::string title{"SERVERS"};
  bool caret{true};  // of the search line, drawn this frame
};

// A game's own knob in place of sb_sortservers, bound to its own setting: `column` 99 is off
// (the start).
struct OwnKnobs {
  int32_t column{99};
};

// How many places the last `open` asks for servers, by kind.
struct BrowserSources {
  int masters{0}, community{0}, web{0}, hubs{0};
  // Those four as the player named them, also one whose name has no address now, and how many of
  // them have answered since.
  int lists{0}, lists_heard{0};
  int named{0};  // favourites and `BrowserGame::also`
  bool lan{false};
  std::string rendezvous;  // its address, "" none
};

class ServerBrowser {
 public:
  ServerBrowser();
  ~ServerBrowser();
  ServerBrowser(const ServerBrowser&) = delete;
  ServerBrowser& operator=(const ServerBrowser&) = delete;

  // The settings and connectbr, observebr, quickjoin on `con` (kept for the page's life).
  void attach(console::Console& con);
  // The game quickjoin looks for servers of when the page was never opened.
  void offer(std::function<BrowserGame()> game);
  OwnKnobs& own();

  // One open's words in place of the configured sources (favorites://, broadcast://, quake2://,
  // file:///, web lists), used up by the next `open`.
  void use_sources(std::vector<std::string> words);
  // False with the reason in `note()`.
  bool open(const BrowserGame& game);
  void refresh();  // the player asks: a master again after 30 s, not 5 min
  void frame(double seconds);
  BrowserResult input(const BrowserInput& in);

  // In a game's own letters (ui/list_page.hpp), or in the engine's. A look all of a game's own
  // asks `first_row` for `fits` rows (of the filters in their view), then gives the boxes it drew.
  void draw(ui::DrawList& out, const ui::PageLetters& letters, const BrowserDress& dress);
  void draw(ui::DrawList& out, const ui::MenuStyle& style);
  int first_row(int fits);
  void take_layout(std::vector<ui::Rect> rows, std::vector<LookButton> buttons);
  const std::vector<std::string>& problems() const;
  // The keys that work now, "ENTER JOIN", the most needed first; and one's name alone, "W".
  std::vector<std::string> keys() const;
  std::string key_words(Press press) const;

  // Read by either look.
  bool refreshing() const;
  // Nothing more is on its way: every server, list, hub and route asked has answered or been given
  // up. True for the first time after a `frame`.
  bool settled() const;
  BrowserSources sources() const;
  // A server's own words as plain letters: the game's decoration off, printable ASCII alone.
  std::string plain(std::string_view words) const;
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
  BrowserView view() const;
  bool searching() const;  // the typed text goes to the search line
  // The picked server's players by its roster, the best first and those watching last, and the one
  // of them picked (-1: nobody is on).
  std::vector<int> preview_order() const;
  int preview_player() const;
  int filter_selected() const;  // a place in `filter_rows`
  // The words the list is narrowed to, by a player's typing or a look's own; "" none.
  void set_search(std::string_view typed);
  const std::string& search() const;
  // Where they were found on a shown server, and on which player; nothing while there are none.
  ServerMatch match(int index) const;
  // Shown as it last was: no answer from it yet since the page opened.
  bool stale(int index) const;
  const ServerIndex& known() const;

  // The nine saved searches (sb_filter1 to sb_filter9): any number are on at once, each under the
  // typed words and the other filters. Saving no words frees the slot. `slot` counts from 0.
  const std::array<SavedFilter, 9>& saved_filters() const;
  void toggle_saved(int slot);
  void save_filter(int slot, std::string_view name, std::string_view words);
  // Every filter as a row, the standing ones and then the game's; `way` -1 or 1 steps its value.
  std::vector<FilterRow> filter_rows() const;
  void step_filter(int row, int way);
  // For a caller that names what it wants in place of stepping to it. `clear_filters`: every
  // filter shows everything again, the saved searches are off, the words are gone. `set_filter`:
  // the game's filter `name` at the choice `words` ("" or "all": every server), any case; false
  // when there is none. `sort_by`: a column's word ("ping", "players", "time limit"; a "-" before
  // it turns it round, players start with the most); false for no column.
  void clear_filters();
  bool set_filter(std::string_view name, std::string_view words);
  bool sort_by(std::string_view word);
  static std::vector<std::string> sort_columns();

  // By entry, as `rows` holds them. The favourites are what sb_servers and the address book name.
  ServerGroup group(int index) const;
  // One match that answers at several addresses is one row: the others.
  std::vector<net::Address> also_at(int index) const;
  // The people on under a name they chose, not the one a game gives who never did.
  int named_people(int index) const;
  bool is_favourite(int index) const;
  void toggle_favourite(int index);
  // Friends go by their names' plain letters (sb_friends); places in the server's roster.
  std::vector<int> friends_on(int index) const;
  bool is_friend(std::string_view name) const;
  void toggle_friend(std::string_view name);

  // A FULL SERVER WAITED FOR: `frame` asks it alone every 5 s (every 10 s after 5 minutes, and no
  // more after 30), so a game goes on calling `frame` with the page closed. `take_opened` gives its
  // address once when a player's place is free (a bot gives way to a person).
  void wait_for(int index);
  std::optional<WaitingFor> waiting() const;
  void stop_waiting();
  std::optional<net::Address> take_opened();

  // QUICK JOIN: the best server the search and the filters leave, joined. It has answered since the
  // list was last asked for, has a place, and wants nothing the player lacks (a password, a map).
  // One with people on comes before an empty one, then the best ping, by the route when one is
  // found; a favourite or a friend's server wins over one a little nearer. A list never asked for,
  // or not for two minutes, is asked for first, so a game calls `frame` while `quick_joining`, page
  // open or not; any key ends the wait. `note` (and the console) says which it chose, or why none
  // fits. The next `input` gives `join`.
  void quick_join();
  bool quick_joining() const;

  // Its answer as the engine's status record (phase, time left, teams, players), and what a join
  // of it takes.
  net::Status record(int index) const;
  // The first of sb_hubs' picture of the map it is on, for a look whose player lacks the map; "".
  std::string still_url(int index) const;
  ServerFacts facts(int index) const;
  // The game's filters, and what the one at `index` says now ("": it shows every server).
  const std::vector<GameFilter>& filters() const;
  std::string filter_words(int index) const;
  std::string note() const;
  int64_t clock_us() const;
  // The ping column's words for entry `index`, and its best route.
  std::string latency_text(int index) const;
  std::optional<forward::Route> route_to(int index) const;
  std::string path_summary() const;
  // "28 through NAME, 52 straight" when a hop is faster than the straight way; else "".
  std::string route_words(int index) const;

  // After `input` said join or door.
  const std::string& address() const;  // the selected server, printed
  const std::string& reach() const;    // a listed match behind a home router, else ""
  bool hide_on_join() const;           // sb_autohide
  const std::string& door() const;
  // Join `target` by the fastest route found, watching with `watch` (connectbr, observebr).
  // Watching is the console's `observe` where it has one, else `spectator 1` before the connect.
  void route_join(std::string_view target, bool watch);
  // Whether W can watch any server here, and X look for ways through others.
  bool can_watch() const;
  bool knows_routes() const;
  bool can_wait() const;  // for a place on the picked server: it is full
  bool searched() const;  // words narrow the list

  struct State;

 private:
  std::unique_ptr<State> st_;
};

}  // namespace ge::serverlist
