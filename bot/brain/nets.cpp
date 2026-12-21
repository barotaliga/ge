// The trained nets a squad plays with: nets.hpp says how they are read.
//
// ge:summary Reading the move net and where head files a sebot squad plays with
// ge:keywords trained-net where-head genet net-file
// ge:skill bots shooterbots
// ge:test tests/bot_nets_test.cpp
#include "bot/brain/nets.hpp"

#include <cstddef>
#include <fstream>
#include <iterator>
#include <vector>

#include "bot/brain/where.hpp"
#include "shooterbots/net_view.hpp"

// The shipped where head's bytes (bot/CMakeLists.txt, cmake/EmbedBinary.cmake).
extern const unsigned char sebot_where_net[];
extern const std::size_t sebot_where_net_size;

namespace shooters_edge::net {

namespace sb = ge::shooterbots;

namespace {

struct Kind {
  const char* what;     // how a line names the file
  const char* without;  // what the bots do when it is refused
  const char* with;     // what they do with it
  bool (*fits)(const sb::Net&);
};

bool move_fits(const sb::Net& n) {
  return n.view_version == sb::kNetViewVersion && n.inputs == sb::kNetInputs &&
         n.outputs() == static_cast<uint32_t>(sb::kNetOutputs);
}

constexpr Kind kMove{"The bots' net", "the bots move with their own pilot.",
                     "The bots move with the net", move_fits};
constexpr Kind kWhere{"The bots' where head", "the bots choose where to hold by their own rules.",
                      "The bots choose where to hold with the head", sb::where_net_fits};

std::shared_ptr<const sb::Net> net_from(const Kind& k, std::span<const uint8_t> bytes,
                                        const std::string& path, std::string& said) {
  const std::string named = std::string(k.what) + " " + path;
  if (bytes.empty()) {
    said = named + " does not open, so " + k.without;
    return nullptr;
  }
  auto n = std::make_shared<sb::Net>();
  std::string error;
  if (!sb::read_net(bytes, *n, error)) {
    said = named + " is damaged (" + error + "), so " + k.without;
    return nullptr;
  }
  if (!k.fits(*n)) {
    said = named + " was trained for another version of the game, so " + k.without;
    return nullptr;
  }
  said = std::string(k.with) + " " + path + ".";
  return n;
}

std::vector<uint8_t> file_bytes(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

std::shared_ptr<const sb::Net> move_net_from(std::span<const uint8_t> bytes,
                                             const std::string& path, std::string& said) {
  return net_from(kMove, bytes, path, said);
}

std::shared_ptr<const sb::Net> where_net_from(std::span<const uint8_t> bytes,
                                              const std::string& path, std::string& said) {
  return net_from(kWhere, bytes, path, said);
}

std::shared_ptr<const sb::Net> built_in_where_net(std::string& said) {
  return where_net_from({sebot_where_net, sebot_where_net_size}, "(built in)", said);
}

std::shared_ptr<const sb::Net> open_move_net(const std::string& path, std::string& said) {
  return move_net_from(file_bytes(path), path, said);
}

std::shared_ptr<const sb::Net> open_where_net(const std::string& path, std::string& said) {
  return where_net_from(file_bytes(path), path, said);
}

}  // namespace shooters_edge::net
