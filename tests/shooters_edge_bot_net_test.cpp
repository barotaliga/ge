// sv_botnet (games/shooters_edge/bots/bot_net.hpp): unset, a missing file, a net of another view
// and a good one, each read as the server's bots would.
//
// ge:summary Tests: bot_net_open's unset rule, missing file, wrong view and good net
// ge:keywords sv_botnet bot_net_open test
// ge:skill shooterbots bots
#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"
#include "shooters_edge/bots/bot_net.hpp"

namespace sb = ge::shooterbots;
namespace bt = shooters_edge::bots;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& p, uint32_t version) {
  sb::Net n;
  n.view_version = version;
  n.inputs = sb::kNetInputs;
  sb::NetLayer l;
  l.inputs = sb::kNetInputs;
  l.outputs = sb::kNetOutputs;
  l.weights.assign(static_cast<size_t>(sb::kNetInputs) * sb::kNetOutputs, 0.0f);
  l.biases.assign(sb::kNetOutputs, 0.0f);
  n.layers.push_back(l);
  const std::vector<uint8_t> bytes = sb::write_net(n);
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
}

}  // namespace

TEST(sv_botnet_reads_a_net_under_the_game_folder) {
  const fs::path root = fs::temp_directory_path() / "se_bot_net_test";
  fs::create_directories(root / "id1" / "nets");
  write(root / "id1" / "nets" / "good.genet", sb::kNetViewVersion);
  write(root / "id1" / "nets" / "old.genet", sb::kNetViewVersion + 100);
  ge::server::ServerConfig c;
  c.root = root.string();
  std::string said;
  CHECK(bt::bot_net_open(c, "id1", said) == nullptr && said.empty());  // unset: the pilot
  c.rules["sv_botnet"] = "nets/missing.genet";
  CHECK(bt::bot_net_open(c, "id1", said) == nullptr &&
        said.find("does not open") != std::string::npos);
  c.rules["sv_botnet"] = "nets/old.genet";
  CHECK(bt::bot_net_open(c, "id1", said) == nullptr &&
        said.find("another version") != std::string::npos);
  c.rules["sv_botnet"] = "nets/good.genet";
  const auto net = bt::bot_net_open(c, "id1", said);
  CHECK(net != nullptr && net->outputs() == static_cast<uint32_t>(sb::kNetOutputs));
  CHECK(bt::is_bot_net_rule("sv_botnet") && !bt::is_bot_net_rule("sv_bots"));
  // The where head: a move net is not one.
  c.rules["sv_botwhere"] = "nets/good.genet";
  CHECK(bt::bot_where_open(c, "id1", said) == nullptr &&
        said.find("another version") != std::string::npos);
  CHECK(bt::is_bot_net_rule("sv_botwhere"));
  fs::remove_all(root);
}
