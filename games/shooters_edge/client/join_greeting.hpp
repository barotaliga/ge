// WHAT A JOINED SERVER SAYS OF ITSELF WHILE ITS LEVEL LOADS: its name, its greeting (the message
// of the day) and the level's title, whatever the game's protocol calls them, so every game's
// loading page tells them alike.
//
// - **Where they come from** (`greeting_told`, `greeting_of`): the server info's `hostname` or
//   `sv_hostname` and its `motd`; a game whose greeting comes some other way (Quake III Arena's
//   config string) hands it in. A server that never tells its name is named as the player asked
//   for it.
// - **The page** (`draw_greeting_page`), for a game with no loading picture of its own: the
//   server's name, the level's title and the greeting centred over a dimmed backdrop, in the
//   HUD's letters. A game with a picture of its own writes `greeting_lines` over it in its own.
// - **Off until asked for** (`scr_greeting`, screen_2d.hpp): the older games loaded a level under
//   their console, and still do by default and always in classic mode.
//
// Every line is plain text: colour marks and coloured letters are taken out, a long greeting is
// broken at its spaces into kGreetingColumns columns and cut after kGreetingRows rows.
//
// ge:summary A joined server's name, greeting and level title on every game's loading page
// ge:keywords join-greeting motd message-of-the-day hostname server-name loading-page welcome
// ge:keywords greeting_told greeting_of greeting_lines draw_greeting_page
// ge:skill ui net
// ge:test tests/shooters_edge_join_greeting_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ui/draw.hpp"

namespace shooters_edge::client {

struct DemoState;

inline constexpr size_t kGreetingColumns = 64, kGreetingRows = 8;

struct JoinGreeting {
  std::string server;    // its name, plain ("": none known)
  std::string greeting;  // its message of the day, plain, a line break kept ("": none)
  std::string level;     // the level's title, plain ("": none)
};

using InfoPairs = std::span<const std::pair<std::string, std::string>>;

// Read off a server's info. `asked`: the server as the player named it, when it tells no name.
// `motd`: the greeting where the protocol sends it apart ("": the info's own).
JoinGreeting greeting_told(InfoPairs info, std::string_view level, std::string_view asked = {},
                           std::string_view motd = {});
// The same off an info string (`\key\value`).
JoinGreeting greeting_of(const std::string& info, std::string_view level,
                         std::string_view asked = {}, std::string_view motd = {});

// What the server joined as `asked` told of the level now loading (`s`: the game as joined). The
// player's own server on this machine is not named to its player.
JoinGreeting joined_greeting(const DemoState& s, const std::string& asked);

// The greeting's rows, broken as above.
std::vector<std::string> greeting_lines(const JoinGreeting& told, size_t columns = kGreetingColumns,
                                        size_t rows = kGreetingRows);

// The page over a `width` by `height` screen; false: nothing told, nothing drawn.
bool draw_greeting_page(ge::ui::DrawList& dl, const JoinGreeting& told, int width, int height);

}  // namespace shooters_edge::client
