// THE LOBBY PAGE: a session's lobby as the joined player sees it (net/session.hpp's client: the
// seats the host mirrors to every client), for the player to get ready, pick a team and, as the
// leader, start (docs/networking.md § Sessions).
//
// - A ROW A SEAT in use: the name, the team ("TEAM 2", none in a game without teams), READY or
//   not, "(away)" for one whose link dropped and "(leader)" for the leader; the player's own row
//   is marked "(you)". The seats are words, never stops.
// - READY (a toggle) and TEAM (a choice of the session's teams) ask the host for the player's own
//   seat (`session_client_ready`, `session_client_team`); the rows show what the host decided
//   when its roster comes back, not what was asked.
// - START (the leader's, dimmed for anyone else) asks the host to start (`session_client_start`).
// - LEAVE (the page's back) is the game's: it leaves the session (`session_client_leave`).
//
// ge:summary The lobby page: its seats; ready and team asked of the host, the leader's start
// ge:keywords lobby-page lobby session seats ready team start leader away menupages
// ge:keywords lobby_row
// ge:skill ui net
// ge:test tests/menupages_lobby_page_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "net/session.hpp"
#include "ui/menu.hpp"

namespace ge::menupages {

// A seat's row: "NAME  TEAM 2  READY", with " (leader)", " (away)" and " (you)" as they apply.
std::string lobby_row(const ge::net::Player& p, bool teams, bool you);

class LobbyPage {
 public:
  // The page `id` filled from the client's mirror of the seats (added the first time; the focus
  // kept).
  void fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
            const ge::net::SessionClient& client);
  // A frame's menu event: READY, TEAM and START asked of the host. True when one was its.
  bool event(const ge::ui::MenuEvent& e, const ge::ui::Menu& menu, ge::net::SessionClient& client);

 private:
  std::string page_;
};

}  // namespace ge::menupages
