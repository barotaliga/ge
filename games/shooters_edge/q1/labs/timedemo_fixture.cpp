// THE TIMED DEMO'S FIXTURE, written with Quake's recordings (labs/timedemo_fixture.hpp).
//
// ge:summary The se-timedemo lab's fixture pack: the halls and a Quake recording of a walk round
// ge:keywords lab se-timedemo fixture timedemo-fixture halls demo-pack
// ge:skill labs shooter
#include "shooters_edge/labs/timedemo_fixture.hpp"

#include "brush/write.hpp"
#include "shooters_edge/q1/client/q1_demo_write.hpp"
#include "vfs/pak.hpp"

namespace shooters_edge::labs {

namespace cl = shooters_edge::client;

bool timedemo_fixture_pack(const std::string& format, std::vector<uint8_t>& out,
                           std::string& error) {
  std::vector<uint8_t> bsp;
  if (!ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bsp, &error))
    return false;
  const cl::DemoScript s = cl::loop_script("halls", {256, 192, 24}, 120, 600);
  std::vector<uint8_t> demo = format == "client"      ? cl::write_client_demo(s)
                              : format == "multiview" ? cl::write_multiview_demo(s)
                              : format == "match" ? cl::write_multiview_match(cl::highlight_match())
                                                  : cl::write_single_demo(s);
  return ge::vfs::write_pak({{"maps/halls.bsp", bsp}, {"demo1.dem", demo}}, &out, &error);
}

}  // namespace shooters_edge::labs
