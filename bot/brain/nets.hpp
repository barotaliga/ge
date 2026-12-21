// THE TRAINED NETS A SQUAD PLAYS WITH (docs/sebot.md § Trained nets): weights files the bots'
// offline trainer wrote (kits/shooterbots/train), named in `bot.cfg` or on the command line:
//
// - `net` (`--net=<file>`): every bot moves along its routes with the net's hands, as the people it
//   was trained on move (shooterbots/net_pilot.hpp);
// - `where` (`--where=<file>`): the where head; a bot past the match's opening claims the key area
//   kind the head picks for what it sees (shooterbots/where.hpp).
//
// A file that does not read, is damaged, or was trained on another view leaves the bots on their
// own pilot or rules, and `said` says why; a good one says what the bots now do with it.
//
// ge:summary The trained move net and where head a sebot squad plays with, read from their files
// ge:keywords trained-net where-head genet net-file bot-net sebot brain
// ge:keywords open_move_net open_where_net built_in_where_net shipped-net
// ge:skill bots shooterbots
// ge:test tests/bot_nets_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>

#include "shooterbots/net.hpp"

namespace shooters_edge::net {

// The move net in `bytes` (read from `path`, named in `said`): null when it is empty, damaged or
// of another view.
std::shared_ptr<const ge::shooterbots::Net> move_net_from(std::span<const uint8_t> bytes,
                                                          const std::string& path,
                                                          std::string& said);
// The where head the same way.
std::shared_ptr<const ge::shooterbots::Net> where_net_from(std::span<const uint8_t> bytes,
                                                           const std::string& path,
                                                           std::string& said);
// Either read from the file `path` first.
std::shared_ptr<const ge::shooterbots::Net> open_move_net(const std::string& path,
                                                          std::string& said);
std::shared_ptr<const ge::shooterbots::Net> open_where_net(const std::string& path,
                                                           std::string& said);
// The where head that ships with the bots (kits/shooterbots/nets/where.genet, compiled in): trained on
// QuakeWorld's recorded matches, the one sebot plays QuakeWorld with unless told otherwise.
std::shared_ptr<const ge::shooterbots::Net> built_in_where_net(std::string& said);

}  // namespace shooters_edge::net
