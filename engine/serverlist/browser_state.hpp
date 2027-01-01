// The server browser page's insides, shared by its source files: the player's settings as
// fields, the list and its helpers (the rendezvous's directory, the web lists, the route finder),
// the rows, the clock and the boxes the last frame drew. Nothing outside engine/serverlist includes
// it.
//
// ge:summary The server browser page's state, shared by its source files
// ge:keywords server-browser browser-state sb-settings web-lists route-finder page-clock
// ge:skill net ui
// ge:test tests/serverlist_server_browser_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "net/directory.hpp"
#include "net/http_fetch.hpp"
#include "net/shared_servers.hpp"
#include "serverlist/hub_servers.hpp"
#include "serverlist/server_browser.hpp"
#include "serverlist/server_index.hpp"
#include "serverlist/server_search.hpp"
#include "ui/list_page.hpp"

namespace ge::serverlist {

// The player's sb_ settings by what they steer, each at its default until a console writes it
// (browser_settings.cpp names them).
struct Knobs {
  std::string order{"32"};
  std::string columns;  // "": as `show` says
  struct From {
    bool lan{true};
    std::string masters;
    std::string hubmasters;
    std::string hubs;
    std::string rendezvous;
    std::string servers;
    std::string friends;  // names, a ";" between
  } from;
  struct Saved {
    std::array<std::string, 9> slots{"PLAYERS=players:>0", "NEAR=ping:<60"};
    std::string on;  // the digits of those in force
  } saved;
  struct Show {
    bool ping{true};
    bool map{true};
    bool players{true};
    bool facts{true};
    bool address{false};
    bool game{false};
    bool frags{false};
    bool time{false};
  } show;
  struct Hide {
    std::string mode;
    std::string mod;
    std::string info;
    int32_t ping_cap{0};
    int32_t slow_ms{80};
    bool silent{true};
    bool full{false};
    bool empty{false};
    bool busy{false};
    bool only_bots{false};
    bool locked{false};
    bool slow{false};
  } hide;
  struct Pace {
    double live_s{2};
    int32_t per_second{100};
    int32_t server_tries{3};
    int32_t server_wait_ms{1000};
    int32_t master_tries{3};
    int32_t master_wait_ms{1000};
  } pace;
  struct Hops {
    bool find{false};
    int32_t tries{3};
    int32_t wait_ms{1000};
    int32_t per_second{10};
  } hops;
  struct Keep {
    bool reopen{true};
    int32_t close_on_join{1};
  } keep;
};

// A master that is a list on the web: text (one address a line) or records of `record` bytes.
struct HttpListing {
  std::string url;
  int record{0};  // 0: text
  net::HttpFetch fetch;
  bool going{false};
};

// A hub's list of servers, asked once a minute while the page is open and read on a thread.
struct HubListing {
  std::string base;  // "https://hub.example.org"
  net::HttpFetch fetch;
  bool going{false};
  int64_t asked_us{-1};
  std::future<std::vector<HubServer>> reading;
};

// The routes through forwarders, one finding a refresh.
struct Routes {
  forward::RouteFinder finder;
  forward::RouteTable table;
  net::Transport own;
  bool own_tried{false};
  bool finding{false};
  bool ready{false};
  bool started{false};
  bool told{true};  // false: the key turned them on, and the note says what was found
};

struct ServerBrowser::State {
  // Sources, sockets, files, routes (browser_list.cpp).
  // Rows, keys, words (browser_rows.cpp).
  void read_choices();
  std::vector<net::ServerSortKey> effective_keys() const;
  void rank_shown();
  int pick_entry() const;
  void step_sort(int way);
  void flip_sort();
  void next_mode();
  void next_ping();
  // The keys and the pointer (browser_input.cpp).
  void show(BrowserView v);
  void read_letters(BrowserInput& in);
  void press_filters(ServerBrowser& page, const BrowserInput& in);
  // The columns (browser_columns.cpp).
  void read_columns();
  void press_columns(const BrowserInput& in);
  // The page drawn (browser_draw.cpp).
  bool map_behind(ui::DrawList& out, const ui::Rect& box, const std::string& map) const;
  void draw_look(ServerBrowser& page, ui::DrawList& out, const ui::PageLetters& letters,
                 const BrowserDress& dress);
  void turn_routes();
  BrowserResult start_join(ServerBrowser& page);  // the picked server
  // Quick join (browser_quick.cpp).
  void step_quick(ServerBrowser& page);
  // The console, when there is one (browser_settings.cpp).
  void put(std::string_view name, std::string_view value);
  void say(std::string_view line);
  const console::Cvar* other(std::string_view name) const;
  std::filesystem::path servers_folder() const;  // browser_shared.cpp; empty: none
  // The kept servers and the search (browser_known.cpp).
  int64_t unix_s() const;
  void open_known();
  bool source_asked(std::string_view source, bool pressed) const;
  void choose_sources(bool pressed);  // into `list.config`, those due, before a refresh
  void lay_known();                   // after a refresh: the index's servers into the list
  bool has_sources() const;
  void feed_known();                         // each frame: what came in, or did not, into the index
  bool learns(const net::Address& a) const;  // whether the index takes news of it
  void ask_first();
  void read_cards(size_t most);
  void apply_search();
  uint32_t marks_of(int index) const;
  void rank_round_pick();  // the rows again, the same server picked
  void read_saved();       // the saved searches, when their settings changed (browser_filters.cpp)
  // The servers folder every program shares (browser_shared.cpp): the player's own lists moved into
  // it and its files read; then a setting's words with the folder's after them.
  void open_shared();
  std::vector<std::string> with_shared(std::string_view words, net::SharedKind kind,
                                       bool engines = false) const;
  bool ships(std::string_view word) const;  // whether it is a master the game ships
  // The hubs (browser_hubs.cpp).
  void name_hubs(const std::vector<std::string>& words);
  void step_hubs();
  void take_hub(const std::vector<HubServer>& servers);
  // An entry's info with the relays a hub knows, when it names none itself.
  net::ServerInfo with_relays(const net::ServerEntry& e) const;
  // Favourites, friends, recent servers, the wait, the facts (browser_people.cpp).
  std::string plain_name(std::string_view name) const;
  void read_friends();
  bool is_named(const net::Address& a) const;
  void keep_named();  // the index holds the favourites, and no server it no longer is
  void find_recent();
  void group_rows();
  void fold_ports();
  std::map<int, std::vector<net::Address>> ports;  // by entry: the same match at other ports
  void step_wait();
  bool lacks_map(const std::string& map) const;
  std::string watch_words(const net::ServerEntry& e) const;

  // Given, kept between frames, and drawn.
  Knobs k;
  OwnKnobs own;
  FilterSet marks;  // the game's own filters (`game.filters`)
  BrowserGame game;
  console::Console* con{nullptr};
  int64_t now_us{0};  // whole microseconds; `carry` the fraction left over
  double carry{0};
  double since_asked{0};

  BrowserView view{BrowserView::list};
  bool searching{false};
  int player{0};     // picked in the preview, by `preview_order`
  int filter_at{0};  // picked among the filters
  int filter_top{0};
  std::vector<ui::ColumnChoice> columns;
  std::string columns_text{"\x01"};  // what `columns` was read from
  std::vector<std::string> no_room;  // the shown ones the last frame had no room for
  int column_at{0}, column_top{0};

  std::vector<int> rows;
  int pick{0};
  int top{0};
  int hidden_count{0};
  std::vector<ui::Rect> row_boxes;
  std::vector<LookButton> buttons;
  std::vector<std::string> faults;
  std::string note;
  std::string after_key;  // what the last key did; gone at the next one
  std::string address;
  std::string reach;
  std::string door;

  net::ServerList list;
  net::Transport* list_on{nullptr};
  net::Transport list_own;
  net::Transport dir_own;
  net::Directory dir;
  std::vector<HttpListing> web;
  std::vector<HubListing> hubs;
  net::SharedServers shared;
  struct HubWord {  // what only a hub says of a server; its own answer does not wipe it
    std::vector<net::ServerRelay> relays;
    std::vector<net::StatusStream> streams;
  };
  std::unordered_map<uint64_t, HubWord> hub_words;  // by address_hash
  Routes routes;
  std::vector<std::string> sources;

  std::string keys_text{"\x01"};
  std::string filter_text{"\x01"};
  std::string filter_fault;
  std::vector<net::ServerSortKey> keys;
  std::vector<net::InfoRule> rules;

  bool sources_given{false};
  bool list_own_open{false};
  bool list_started{false};
  bool dir_own_tried{false};
  bool dir_on{false};
  bool community{false};
  int lists{0};  // BrowserSources::lists
  bool opened{false};
  bool framed{false};  // a frame since the sources were last asked
  bool hook_ran{false};

  // Every source this open names; `list.config` holds the ones asked this time.
  std::vector<net::Address> masters, own_masters;
  struct Named {  // by sb_servers or the address book: a favourite
    net::Address address;
    std::string word;
  };
  std::vector<Named> named;
  bool words_given{false};  // this open's sources came from `use_sources`: only they are shown
  ServerIndex known;
  std::string known_for{"\x01"};
  struct Told {  // what the index (or a card) has of an entry already
    int64_t heard_us{-1};
    size_t key_count{0};  // the second question's words add to the same answer
    bool silent{false};
    bool same_answer(const Told& o) const {
      return heard_us == o.heard_us && key_count == o.key_count;
    }
  };
  static Told told_of(const net::ServerEntry& e);
  std::vector<Told> told;            // per entry
  std::vector<size_t> masters_told;  // per asked master: how many of its servers
  size_t own_told{0};
  std::vector<bool> own_answered;

  std::string typed;
  ServerQuestion question;
  std::vector<ServerCard> cards;  // per entry
  std::vector<Told> cards_of;
  std::vector<ServerMatch> matches;    // per entry, while there is a question
  uint32_t marks_asked{0};             // the marks the questions in force look at
  std::vector<std::string> strangers;  // settings asked for that no server sends

  std::array<std::string, 9> saved_text;
  std::string saved_on;
  std::array<SavedFilter, 9> saved;
  std::array<ServerQuestion, 9> saved_asks;

  std::string friends_text;
  std::vector<std::string> friends;                      // plain letters
  std::vector<std::pair<int64_t, net::Address>> recent;  // the last joined, the latest first
  std::vector<ServerGroup> groups;                       // per entry
  mutable std::map<std::string, bool> maps_had;          // asked of the game once an open

  std::function<BrowserGame()> offered;
  int64_t listed_us{-1};  // when the list was last asked for
  struct Quick {
    bool looking{false};
    bool joined{false};  // `input` has yet to say so
    int64_t since_us{0};
  } quick;

  struct Wait {
    net::Transport own;
    bool own_open{false};
    net::ServerList list;  // the one server
    int64_t since_us{0}, asked_us{-1};
    std::optional<WaitingFor> on;
    std::optional<net::Address> opened;
  } wait;
};

// The field of `BrowserInput` a press stands for, null when it needs more (browser_input.cpp).
bool BrowserInput::*button_key(Press p);
bool full_house(const net::ServerEntry& e);  // no place for a player

// Every column there is, and one's words for entry `index` (browser_columns.cpp).
std::vector<ui::PageColumn> server_columns();
std::string server_cell(const ServerBrowser& page, int index, std::string_view column);

// Text helpers (browser_rows.cpp): the printable form of a server's words, words split at spaces,
// commas and semicolons, and a-to-z capitals.
std::string printable(std::string_view text);
// How the index names one of the engine's masters among its sources.
std::string own_master_source(const net::Address& a);
std::vector<std::string> tokens_of(std::string_view text);
std::string capitals(std::string_view text);
// A key's word among the page's sort codes, or the engine's name for its column.
std::string key_word(const net::ServerSortKey& key);
// A listed match behind a home router, as the reach setting names it.
std::string reach_words(const net::ServerEntry& e, const std::string& address);
bool folded_equal(std::string_view a, std::string_view b);

}  // namespace ge::serverlist
