// sv_botnet (bot_net.hpp): the rule and the weights file read for the server's bots.
//
// ge:summary sv_botnet's file opened under the game's folder and checked against the bots' view
// ge:keywords sv_botnet bot_net_open genet
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_bot_net_test.cpp
#include "shooters_edge/bots/bot_net.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "shooterbots/net_view.hpp"

namespace shooters_edge::bots {

namespace sb = ge::shooterbots;
namespace fs = std::filesystem;

bool is_bot_net_rule(std::string_view rule) {
  for (const ge::server::GameRule& r : kBotNetRules)
    if (rule == r.name) return true;
  return false;
}

std::shared_ptr<const sb::Net> bot_net_open(const ge::server::ServerConfig& config,
                                            std::string_view folder, std::string& said) {
  const auto rule = config.rules.find(kBotNetRules[0].name);
  if (rule == config.rules.end() || rule->second.empty()) return nullptr;
  fs::path path(rule->second);
  if (!path.is_absolute()) path = fs::path(config.root) / folder / path;
  std::ifstream in(path, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
  auto net = std::make_shared<sb::Net>();
  std::string error;
  if (bytes.empty()) {
    said = "The bots' net " + path.string() + " does not open, so the bots play as before.";
    return nullptr;
  }
  if (!sb::read_net(bytes, *net, error)) {
    said = "The bots' net " + path.string() + " is damaged (" + error +
           "), so the bots play as before.";
    return nullptr;
  }
  if (net->view_version != sb::kNetViewVersion || net->inputs != sb::kNetInputs ||
      net->outputs() != static_cast<uint32_t>(sb::kNetOutputs)) {
    said = "The bots' net " + path.string() +
           " was trained for another version of the game, so the bots play as before.";
    return nullptr;
  }
  said = "The bots move with the net " + path.string() + ".";
  return net;
}

}  // namespace shooters_edge::bots
