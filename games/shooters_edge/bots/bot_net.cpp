// sv_botnet (bot_net.hpp): the rule and the weights file read for the server's bots.
//
// ge:summary sv_botnet's file opened under the game's folder and checked against the bots' view
// ge:keywords sv_botnet bot_net_open sv_botwhere bot_where_open genet
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_bot_net_test.cpp
#include "shooters_edge/bots/bot_net.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "shooterbots/net_view.hpp"
#include "shooterbots/where.hpp"

namespace shooters_edge::bots {

namespace sb = ge::shooterbots;
namespace fs = std::filesystem;

bool is_bot_net_rule(std::string_view rule) {
  for (const ge::server::GameRule& r : kBotNetRules)
    if (rule == r.name) return true;
  return false;
}

namespace {

// The file `rule` names, read and checked by `fits`; `what` names it in the console's line.
std::shared_ptr<const sb::Net> open_net(const ge::server::ServerConfig& config,
                                        std::string_view folder, std::string_view rule,
                                        bool (*fits)(const sb::Net&), const std::string& what,
                                        const std::string& before, const std::string& with,
                                        std::string& said) {
  const auto set = config.rules.find(std::string(rule));
  if (set == config.rules.end() || set->second.empty()) return nullptr;
  fs::path path(set->second);
  if (!path.is_absolute()) path = fs::path(config.root) / folder / path;
  std::ifstream in(path, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
  auto net = std::make_shared<sb::Net>();
  std::string error;
  if (bytes.empty()) {
    said = what + " " + path.string() + " does not open, so " + before;
    return nullptr;
  }
  if (!sb::read_net(bytes, *net, error)) {
    said = what + " " + path.string() + " is damaged (" + error + "), so " + before;
    return nullptr;
  }
  if (!fits(*net)) {
    said = what + " " + path.string() + " was trained for another version of the game, so " +
           before;
    return nullptr;
  }
  said = with + " " + path.string() + ".";
  return net;
}

bool move_net_fits(const sb::Net& net) {
  return net.view_version == sb::kNetViewVersion && net.inputs == sb::kNetInputs &&
         net.outputs() == static_cast<uint32_t>(sb::kNetOutputs);
}

}  // namespace

std::shared_ptr<const sb::Net> bot_net_open(const ge::server::ServerConfig& config,
                                            std::string_view folder, std::string& said) {
  return open_net(config, folder, kBotNetRules[0].name, move_net_fits, "The bots' net",
                  "the bots play as before.", "The bots move with the net", said);
}

std::shared_ptr<const sb::Net> bot_where_open(const ge::server::ServerConfig& config,
                                              std::string_view folder, std::string& said) {
  return open_net(config, folder, kBotNetRules[1].name, sb::where_net_fits,
                  "The bots' where head", "the bots choose where to hold by their own rules.",
                  "The bots choose where to hold with the head", said);
}

}  // namespace shooters_edge::bots
