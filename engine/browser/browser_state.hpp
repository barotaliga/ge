// The server browser page's insides, shared by its source files: the player's settings as
// fields, the list and its helpers (the rendezvous's directory, the web lists, the route finder),
// the rows, the clock and the boxes the last frame drew. Nothing outside engine/browser includes
// it.
//
// ge:summary The server browser page's state, shared by its source files
// ge:keywords server-browser browser-state sb-settings web-lists route-finder page-clock
// ge:skill net ui
// ge:test tests/browser_server_browser_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "browser/server_browser.hpp"
#include "net/directory.hpp"
#include "net/http_fetch.hpp"

namespace ge::browser {

// The player's sb_ settings by what they steer, each at its default until a console writes it
// (browser_settings.cpp names them).
struct Knobs {
  std::string order{"32"};
  struct From {
    bool lan{true};
    std::string masters;
    std::string hubmasters;
    std::string rendezvous;
    std::string servers;
  } from;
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
    std::string info;
    int32_t ping_cap{0};
    int32_t slow_ms{80};
    bool silent{true};
    bool full{false};
    bool empty{false};
    bool busy{false};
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

// The routes through forwarders, one finding a refresh.
struct Routes {
  forward::RouteFinder finder;
  forward::RouteTable table;
  net::Transport own;
  bool own_tried{false};
  bool finding{false};
  bool ready{false};
  bool started{false};
};

struct ServerBrowser::State {
  // Sources, sockets, files, routes (browser_list.cpp).
  // Rows, keys, words (browser_rows.cpp).
  void read_choices();
  std::vector<net::ServerSortKey> effective_keys() const;
  void rank_shown();
  int pick_entry() const;
  // The game's own filters (browser_filters.cpp): the rows they hide taken out, one stepped on.
  void drop_marked(std::vector<int>& shown) const;
  void step_filter(int index);
  // The console, when there is one (browser_settings.cpp).
  void put(std::string_view name, std::string_view value);
  void say(std::string_view line);
  const console::Cvar* other(std::string_view name) const;

  // Given, kept between frames, and drawn.
  Knobs k;
  OwnKnobs own;
  std::map<std::string, int32_t> kept_choices;  // a filter's value where no console keeps it
  BrowserGame game;
  console::Console* con{nullptr};
  int64_t now_us{0};  // whole microseconds; `carry` the fraction left over
  double carry{0};
  double since_asked{0};

  std::vector<int> rows;
  int pick{0};
  int top{0};
  int hidden_count{0};
  std::vector<ui::Rect> row_boxes;
  std::vector<LookButton> buttons;
  std::vector<std::string> faults;
  std::string note;
  std::string address;
  std::string reach;
  std::string door;

  net::ServerList list;
  net::Transport* list_on{nullptr};
  net::Transport list_own;
  net::Transport dir_own;
  net::Directory dir;
  std::vector<HttpListing> web;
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
  bool opened{false};
  bool cache_written{false};
  bool hook_ran{false};
};

// Text helpers (browser_rows.cpp): the printable form of a server's words, words split at spaces,
// commas and semicolons, a-to-z capitals, and a right cut with "..." to a width.
std::string printable(std::string_view text);
std::vector<std::string> tokens_of(std::string_view text);
std::string capitals(std::string_view text);
std::string cut_to(const ui::Font& font, float size, std::string_view text, float width,
                   float tracking = 0);
// A key's word among the page's sort codes, or the engine's name for its column.
std::string key_word(const net::ServerSortKey& key);
// A listed match behind a home router, as the reach setting names it.
std::string reach_words(const net::ServerEntry& e, const std::string& address);
bool folded_equal(std::string_view a, std::string_view b);

}  // namespace ge::browser
