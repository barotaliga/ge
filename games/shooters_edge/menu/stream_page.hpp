// OPTIONS ▸ STREAMING: the player's own game sent live to a video service, on the menu model, so
// every game's look draws it as it draws every other page.
//
// - THE STREAM'S SETTINGS: the service (or another server's address), the picture's size, how many
//   pictures a second, how much of the upload it takes. Each is a `stream_` setting
//   (broadcast/broadcast_cfg.hpp) written as its row is turned.
// - THE STREAM KEY is no setting. What is typed or pasted on its row is taken out of the menu's
//   input before the menu sees it and kept in this page alone, the row showing a star a letter; it
//   goes to the window's key store (`StreamDesk::keep`) when the player leaves the row, presses
//   ENTER on it or starts the stream, and is wiped here. A key kept already shows as stars too.
// - START STREAMING is the player's press on this page and nothing else: there is no command, no
//   setting and no bind that starts a stream. The row stops it again.
// - Under it the page says what the stream does now, or why it ended, in the player's words.
//
// The page knows no stream: what it shows and what it asks for go through `StreamDesk`, which the
// window fills (client/window/window_stream.hpp). With no desk (a lab, a test) the page shows its
// rows.
//
// ge:summary OPTIONS > STREAMING: service, picture, upload, the key as stars, start and stop
// ge:keywords stream-page streaming menu live twitch youtube stream-key stars
// ge:keywords stream_service stream_server stream_size stream_fps stream_bitrate menu_stream
// ge:keywords stream_desk start stop
// ge:skill ui replay
// ge:test tests/shooters_edge_stream_page_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

#include "console/console.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

inline constexpr std::string_view kStreamPage = "stream";

// What the window's stream does now.
struct StreamView {
  enum class State : uint8_t { off, connecting, live, waiting, ending };
  State state = State::off;
  bool key_kept = false;  // a key is kept for the service chosen
  std::string says = {};  // what it does now or why it ended, a sentence or two; "" nothing
};

// The page's calls to the window. Any may be empty.
struct StreamDesk {
  std::function<StreamView()> view = {};
  std::function<void()> look = {};  // the page came up or the service changed: is a key kept?
  // The key kept for the service chosen: what to tell the player.
  std::function<std::string(std::string_view key)> keep = {};
  std::function<std::string()> forget = {};
  std::function<void()> start = {};
  std::function<void()> stop = {};
};

class StreamPage {
 public:
  StreamPage() = default;
  StreamPage(const StreamPage&) = delete;
  StreamPage& operator=(const StreamPage&) = delete;
  ~StreamPage() { wipe(); }

  static bool owns(std::string_view page) { return page == kStreamPage; }
  void set_desk(StreamDesk desk) { desk_ = std::move(desk); }

  // The page's rows made from the settings on `con` and the stream now, the focus kept on its row.
  // `lower`: a game whose pages write their words in small letters. `classic`: a look whose ESCAPE
  // goes back, with no row for it.
  void fill(ge::ui::Menu& menu, const ge::console::Console& con, bool lower, bool classic);
  // Before the menu reads a frame's presses: what was typed on the key's row taken out of `in`.
  void take_typed(const ge::ui::Menu& menu, ge::ui::MenuInput& in);
  void event(const ge::ui::MenuEvent& e, ge::ui::Menu& menu, ge::console::Console& con);
  // After a frame's presses: a row of words left (`item_before` where the focus was) is taken.
  void after(ge::ui::Menu& menu, std::string_view page_before, std::string_view item_before,
             ge::console::Console& con);
  // The menu closed: a key half typed is wiped.
  void leave();
  // How many letters of a key wait on its row.
  size_t typed() const { return key_.size(); }

 private:
  void take_key();
  void take_address(ge::ui::Menu& menu, ge::console::Console& con);
  void wipe();

  StreamDesk desk_;
  std::string key_;      // typed and not yet kept
  std::string address_;  // the address as typed and not yet set
  bool address_typed_ = false;
  std::string note_;  // what came of the last press, until the next
};

}  // namespace shooters_edge::menu
