// WHAT A JOIN SHOWS WHILE IT IS ON ITS WAY IN: a game that draws its own screen for a server being
// joined (game_screen.hpp `draw_joining`) reads it from the join (`Remote::join_shown`, set by the
// game's join), until the level's own loading picture takes over. The server's name as typed, the
// step of the way in and how often it was asked, the level once the server named it, and the
// file coming down with how much of it came and for how long.
//
// ge:summary A server join's way in as a game's own connecting screen reads it
// ge:keywords join-shown connecting-screen connect-screen awaiting-challenge awaiting-connection
// ge:keywords awaiting-gamestate download-progress draw_joining
// ge:skill net ui
// ge:test tests/shooters_edge_q3_connect_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace shooters_edge::client {

struct JoinShown {
  enum class Step : uint8_t {
    challenge,   // the server asked for its challenge (a route still dialled counts)
    connection,  // the challenge came: the server asked to take the player
    level,       // taken: waiting for the level's state
  };
  std::string game;    // the joined game's module id ("q3"), whose screen draws it
  std::string server;  // as the player named it
  Step step = Step::challenge;
  int asked = 0;       // the step's requests sent so far
  std::string answer;  // the server's words to them while it does not let the player in yet
  std::string map;     // the level the server named ("": not yet)
  // A file coming down the connection ("": none): its name, the bytes come so far, its size
  // (-1: not told yet), and the seconds since it started.
  std::string file;
  int64_t got = 0, size = -1;
  int64_t held = 0;  // of `got`, what was here before it started (a download taken up again)
  double for_s = 0;
};

}  // namespace shooters_edge::client
