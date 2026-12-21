// The trained nets a sebot squad plays with (bot/brain/nets.hpp): a missing file, a net of another
// view and a good one, each read as `sebot --net` and `--where` read them; the where head shipped
// with sebot.
//
// ge:summary Tests: sebot's move net and where head files: missing, wrong view, good
// ge:keywords trained-net where-head genet sebot test open_move_net open_where_net
// ge:skill bots shooterbots
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "bot/brain/nets.hpp"
#include "check.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"

namespace sb = ge::shooterbots;
namespace sn = shooters_edge::net;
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

TEST(sebot_reads_its_move_net_and_where_head_from_their_files) {
  const fs::path root = fs::temp_directory_path() / "bot_nets_test";
  fs::create_directories(root);
  write(root / "good.genet", sb::kNetViewVersion);
  write(root / "old.genet", sb::kNetViewVersion + 100);
  std::string said;
  CHECK(sn::open_move_net((root / "missing.genet").string(), said) == nullptr &&
        said.find("does not open") != std::string::npos);
  CHECK(sn::open_move_net((root / "old.genet").string(), said) == nullptr &&
        said.find("another version") != std::string::npos);
  const auto net = sn::open_move_net((root / "good.genet").string(), said);
  CHECK(net != nullptr && net->outputs() == static_cast<uint32_t>(sb::kNetOutputs));
  CHECK_MSG(said.find("move with the net") != std::string::npos, said);
  CHECK(sn::move_net_from({}, "empty", said) == nullptr);
  // A move net is not a where head.
  CHECK(sn::open_where_net((root / "good.genet").string(), said) == nullptr &&
        said.find("another version") != std::string::npos);
  fs::remove_all(root);
}

// The where head that ships with sebot is compiled in and fits the head its brain reads: a head
// retrained for another view must be shipped with the brain that reads it.
TEST(sebot_ships_a_where_head_that_fits) {
  std::string said;
  const auto net = sn::built_in_where_net(said);
  CHECK_MSG(net != nullptr, said);
  CHECK_MSG(said.find("hold with the head") != std::string::npos, said);
}
