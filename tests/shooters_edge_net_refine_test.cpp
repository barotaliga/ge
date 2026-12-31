// A server's finished recordings refining its bots' where head
// (games/shooters_edge/client/demos/net_refine.hpp): the rows store's round trip and a damaged one
// refused, a refinement kept only when it does better on the held-back newest recording, a first
// recording only starting the store, and the server's hook doing nothing until `sv_botnets` is on.
//
// ge:summary Tests: sv_botnets: the rows store, refine_net held back and kept or not, the hook
// ge:keywords test sv_botnets net-refine refine_net rows-store held-back net_recorded
// ge:skill shooterbots testing
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/where.hpp"
#include "shooters_edge/client/demos/net_refine.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sb = ge::shooterbots;
namespace fs = std::filesystem;

namespace {

fs::path scratch(const char* name) {
  const fs::path dir = fs::temp_directory_path() / "ge_net_refine_test" / name;
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  return dir;
}

// A recording's rows: a player near the red armour, roaming, whose label is always `label`.
cl::NetRowsBlock block(const std::string& name, uint16_t label, int rows) {
  cl::NetRowsBlock k;
  k.name = name;
  k.rows.inputs = sb::kWhereInputs;
  sb::WhereSeen seen;
  seen.distance.fill(-1);
  seen.distance[0] = 300;
  seen.within[0] = true;
  float in[sb::kWhereInputs];
  for (int i = 0; i < rows; ++i) {
    seen.distance[4] = static_cast<float>(400 + 7 * i);  // the quad's distance varies
    sb::where_view(seen, in);
    k.rows.add(in, label);
  }
  return k;
}

sb::Net shipped() {
  sb::Net n;
  std::string error;
  CHECK(sb::read_net(sb::where_net_shipped(), n, error));
  CHECK(sb::where_net_fits(n));
  return n;
}

TEST(the_rows_store_reads_back_and_refuses_damage) {
  const std::vector<cl::NetRowsBlock> blocks = {block("a.mvd", 0, 5), block("b.mvd", 4, 3)};
  const std::vector<uint8_t> bytes = cl::write_net_rows(blocks);
  std::vector<cl::NetRowsBlock> back;
  std::string error;
  CHECK(cl::read_net_rows(bytes, back, error));
  CHECK(back.size() == size_t{2});
  CHECK(back[1].name == std::string("b.mvd"));
  CHECK(back[1].rows.size() == size_t{3} && back[1].rows.label[2] == 4);
  CHECK(back[0].rows.x == blocks[0].rows.x);
  std::vector<uint8_t> cut(bytes.begin(), bytes.end() - 3);
  CHECK(!cl::read_net_rows(cut, back, error));
  CHECK(error.find("ends early") != std::string::npos);
  CHECK(!cl::read_net_rows(std::vector<uint8_t>{'x', 'y'}, back, error));
}

TEST(a_refinement_is_kept_only_when_it_does_better_on_the_newest) {
  // Every recording says the player goes for the quad: the newest held back agrees, so training
  // on the others helps there and the new net is kept.
  sb::Net net = shipped();
  const sb::Net before = net;
  std::vector<cl::NetRowsBlock> blocks = {block("1", 4, 200), block("2", 4, 200),
                                          block("3", 4, 100)};
  sb::NetTrainOptions o;
  o.epochs = 3;
  o.rate = 3e-4f;
  cl::NetRefine got;
  CHECK(cl::refine_net(net, blocks, o, got));
  CHECK(got.trained_rows == 400 && got.held_rows == 100 && got.recordings == 3);
  CHECK(got.kept);
  CHECK(got.after.loss < got.before.loss);
  CHECK(net.layers[0].weights != before.layers[0].weights);
  // The newest says what the shipped net already answers, and training pulled toward another
  // kind: the net it would replace stays.
  sb::Net same = shipped();
  sb::NetScratch scratch;
  sb::net_prepare(same, scratch);
  sb::WhereSeen seen;
  seen.distance.fill(-1);
  seen.distance[0] = 300;
  seen.within[0] = true;
  seen.distance[4] = 400;
  const int own = sb::where_pick(same, seen, scratch);
  CHECK(own != 4);
  blocks.back() = block("4", static_cast<uint16_t>(own), 100);
  CHECK(cl::refine_net(same, blocks, o, got));
  CHECK(!got.kept);
  CHECK(same.layers[0].weights == before.layers[0].weights);
  // One recording: nothing to hold back against.
  CHECK(!cl::refine_net(same, {block("only", 4, 50)}, o, got));
}

TEST(the_servers_hook_waits_for_the_rule) {
  const fs::path dir = scratch("hook");
  fs::create_directories(dir / "game" / "demos");
  const std::vector<uint8_t> bytes = cl::write_multiview_match(cl::highlight_match());
  const fs::path rec = dir / "game" / "demos" / "halls.mvd";
  std::ofstream(rec, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  CHECK(cl::is_net_rule("sv_botnets"));
  CHECK(!cl::is_net_rule("sv_hotspots"));
  ge::server::ServerConfig c;
  c.root = dir.string();
  CHECK(cl::net_recorded(c, "game", rec.string()).empty());  // unset: off
  c.rules["sv_botnets"] = "0";
  CHECK(cl::net_recorded(c, "game", rec.string()).empty());
  CHECK(cl::net_wait().empty());
  // On: a worker reads it; here the map's file is missing from the game's folders, said so.
  c.rules["sv_botnets"] = "1";
  CHECK(cl::net_recorded(c, "game", rec.string()).empty());
  const std::vector<std::string> said = cl::net_wait();
  CHECK(said.size() == size_t{1});
  if (said.size() == 1) CHECK_MSG(said[0].find("maps/") != std::string::npos, said[0].c_str());
  CHECK(!fs::exists(dir / "game" / "nets" / "where.genet"));
  CHECK(!cl::net_recorded(c, "game", (dir / "none.mvd").string()).empty());
}

}  // namespace
