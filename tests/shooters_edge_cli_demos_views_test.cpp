// A match asked for by one player's recording is watched through everybody's
// (games/shooters_edge/cli/demo_views.cpp): what lies beside it at its source is fetched, told
// from another match by what it says, and handed to the window together.
//
// ge:summary Tests: secli demos play fetches and joins a match's every view, or one when asked
// ge:keywords test secli demos-play match-views whole-match beside demos-tried one each
// ge:skill replay agent-interface testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/export.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge_cli_demos_desk.hpp"

namespace fs = std::filesystem;
namespace sc = shooters_edge::client;
namespace rp = ge::replay;
using shooters_edge::test::Desk;
using shooters_edge::test::Site;

namespace {

// Each player's own recording of one match.
std::vector<std::string> own_views(const std::string& map) {
  std::vector<uint8_t> ged;
  std::string error;
  CHECK_MSG(sc::pack_demo(sc::write_multiview_match(sc::highlight_match(map)), ged, error), error);
  rp::ExportResult made;
  CHECK_MSG(rp::export_demos(ged, {}, shooters_edge::cli::se_demo_formats(), made, error), error);
  std::vector<std::string> out;
  out.reserve(made.files.size());
  for (const rp::ExportFile& f : made.files) out.emplace_back(f.bytes.begin(), f.bytes.end());
  return out;
}

}  // namespace

TEST(a_match_asked_for_by_one_view_is_played_through_every_one) {
  Site site;
  if (!site.open()) return;
  Desk d{"ge_secli_demos_views"};
  std::ofstream(d.root / "q1" / "id1" / "maps" / "halls.bsp") << "a map";
  const std::vector<std::string> views = own_views("halls"), other = own_views("dm3");
  CHECK_MSG(views.size() >= 3 && !other.empty(), std::to_string(views.size()));
  if (views.size() < 3 || other.empty()) return;
  std::string rows;
  int at = 0;  // they began to record a minute apart
  const auto add = [&](const std::string& id, const std::string& map, const std::string& bytes,
                       bool there) {
    rows += (rows.empty() ? "" : ",") + std::string(R"({"id":")") + id +
            R"(","kind":"demo","plays":"q1","map":")" + map + R"(","mode":"ffa","start":)" +
            std::to_string(903124800 + 60 * ++at) + R"(,"size":)" + std::to_string(bytes.size()) +
            R"(,"file":"/d/)" + id + R"(.qwd","server":"arena","players":[{"name":")" + id +
            R"("}]})";
    if (there) site.files["d/" + id + ".qwd"] = bytes;
  };
  add("first", "halls", views[0], true);
  add("second", "halls", views[1], true);
  add("third", "halls", views[2], true);
  add("lost", "halls", views[2], false);
  add("elsewhere", "dm3", other[0], true);
  site.files["v1/demos"] = R"({"total":5,"page":1,"pages":1,"demos":[)" + rows + "]}";
  CHECK_MSG(d.run({"demos", "sources", "add", site.address(), "--game=quake"}) == 0, d.out);

  // Shown first: the one is fetched to be read, what more there is only counted.
  CHECK_MSG(d.run({"demos", "find", "--player=first"}) == 0 && d.number("found") == 1, d.out);
  CHECK_MSG(d.run({"demos", "play", "1", "--dry-run", "--one"}) == 0, d.out);
  CHECK_MSG(d.number("beside.recordings") == 0 && d.j.count("result.views.1") == 0, d.out);
  CHECK_MSG(d.run({"demos", "play", "1", "--dry-run"}) == 0, d.out);
  CHECK_MSG(d.number("beside.recordings") == 3 && d.number("beside.bytes") > 0, d.out);
  CHECK_MSG(d.j.count("result.views.1") == 0, d.out);

  // Without the window's program nothing is fetched for it.
  CHECK_MSG(d.run({"demos", "play", "1"}) == 1, d.out);
  CHECK_MSG(d.run({"demos", "play", "1", "--dry-run"}) == 0, d.out);
  CHECK_MSG(d.number("beside.recordings") == 3, d.out);
  // Played: all three, the picked one first; the other map's is left where it is. What stands for
  // the window here is no program, so whether it starts is the system's to say.
  for (const char* name : {"se", "se.exe"}) std::ofstream(d.root / "bin" / name) << "none";
  d.run({"demos", "play", "1"});
  CHECK_MSG(d.run({"demos", "play", "1", "--dry-run"}) == 0, d.out);
  CHECK_MSG(d.j.count("result.views.2") == 1 && d.j.count("result.views.3") == 0, d.out);
  CHECK_MSG(d.text("views.0") == d.text("file"), d.out);
  CHECK_MSG(d.number("beside.recordings") == 0, d.out);
  const std::string line = d.text("command");
  size_t asked = 0;
  for (size_t from = line.find("-playdemo"); from != std::string::npos;
       from = line.find("-playdemo", from + 1))
    asked++;
  CHECK_MSG(asked == 3, line);
  CHECK_MSG(line.find("elsewhere") == std::string::npos, line);
  const bool one_only = d.run({"demos", "play", "1", "--dry-run", "--one"}) == 0;
  CHECK_MSG(one_only && d.j.count("result.views.1") == 0, d.out);

  // One match is one answer, and every recording by itself when asked.
  CHECK_MSG(d.run({"demos", "find", "halls", "--here"}) == 0 && d.number("found") == 1, d.out);
  CHECK_MSG(d.j.count("result.demos.0.views.2") == 1, d.out);
  CHECK_MSG(d.run({"demos", "find", "halls", "--here", "--each"}) == 0 && d.number("found") == 3,
            d.out);
}
