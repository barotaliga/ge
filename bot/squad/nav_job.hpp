// A MAP LEARNT BESIDE THE GAME: a squad's nav built on a thread of its own, so its clients keep
// answering the server while a big map is worked out. (A map of many nodes takes a minute or more;
// built between two ticks, every server dropped the squad for its silence.) The job owns all the
// build reads and writes; the squad takes the map and the nav out of it once `done`.
//
// ge:summary A squad's nav built on a thread of its own while its clients keep answering
// ge:keywords nav-job nav_beside background build thread stop keepalive map-change silence timeout
// ge:skill bots shooterbots
// ge:test tests/shooters_edge_bot_team_test.cpp
#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <thread>

#include "bot/squad/squad_client.hpp"
#include "bot/squad/squad_map.hpp"
#include "bot/squad/team_nav.hpp"
#include "shooterbots/hotspots.hpp"
#include "shooterbots/map_book.hpp"
#include "shooterbots/nav.hpp"

namespace shooters_edge::net {

struct NavJob {
  std::unique_ptr<SquadMap> loaded;   // the map file (in place: the spec points into it)
  std::unique_ptr<SquadMirror> rest;  // the client's world with every entity at rest
  std::unique_ptr<TeamNav> nav;
  ge::shooterbots::NavSettings set;
  const ge::shooterbots::MapBook* book = nullptr;
  const char* start_class = "";
  ge::shooterbots::HotSpots hot;  // the server's hot file, when one is on this disk
  std::string hot_file;
  bool built = false;  // once `done`: the nav holds; else `error` says why
  std::string error;
  std::atomic<bool> stop{false};  // set to give the build up
  std::atomic<bool> done{false};
  std::thread worker;

  NavJob() = default;
  NavJob(const NavJob&) = delete;
  NavJob& operator=(const NavJob&) = delete;
  ~NavJob();  // stops the build and waits for it
};

// Builds the job's nav: on a thread of its own when `beside`, else before it returns.
void nav_job_start(NavJob& job, bool beside);

}  // namespace shooters_edge::net
