// `secli hotspots` (games/shooters_edge/cli/hotspots.hpp) on scripted matches written to a
// folder: `maps` tells each recording's map off its first frames, `build` writes the map's file
// with the match's kills and reads the folder again without counting it twice, `--map` of
// another map reads nothing, a missing folder and a file that is no hot spot file are refused
// with the next step.
//
// ge:summary Tests secli hotspots: maps, build into a .hot file, read once, --map, refusals
// ge:keywords test secli hotspots build maps draw hot-file already-there refused
// ge:skill agent-interface bots testing
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "shooterbots/hotspots.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;

namespace {

int secli(const std::vector<std::string>& args, std::string& out) {
  out.clear();
  return gc::run(shooters_edge::cli::spec(), args, out, fs::temp_directory_path().string());
}

// A fresh folder with the scripted match in it twice under two names (one moved a little).
fs::path folder() {
  const fs::path dir = fs::temp_directory_path() / "ge_cli_hotspots_test";
  ge::test::clear_dir(dir);
  fs::create_directories(dir / "demos");
  cl::MatchScript s = cl::highlight_match();
  for (const char* name : {"first.mvd", "second.mvd"}) {
    const std::vector<uint8_t> bytes = cl::write_multiview_match(s);
    std::ofstream(dir / "demos" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    for (cl::MatchPlayer& p : s.players)
      for (ge::shooter::Vec3f& o : p.origins) o.x += 8;
  }
  std::ofstream(dir / "demos" / "readme.txt") << "not a recording\n";
  return dir;
}

}  // namespace

TEST(maps_tells_each_recordings_map) {
  const fs::path dir = folder();
  std::string out;
  CHECK_MSG(secli({"hotspots", "maps", (dir / "demos").string(), "--json"}, out) == 0, out);
  CHECK_MSG(out.find("\"map\":\"halls\"") != std::string::npos, out);
  CHECK_MSG(out.find("halls 2") != std::string::npos, out);
}

TEST(build_writes_the_maps_file_and_reads_a_recording_once) {
  const fs::path dir = folder();
  const std::string demos = (dir / "demos").string(), to = "--out=" + (dir / "hot").string();
  std::string out;
  CHECK_MSG(secli({"hotspots", "build", demos, to, "--no-pictures", "--json"}, out) == 0, out);
  CHECK_MSG(out.find("\"read\":2") != std::string::npos, out);
  CHECK_MSG(out.find("\"kills\":16") != std::string::npos, out);
  CHECK_MSG(out.find("readme.txt") != std::string::npos, out);  // skipped, and said so
  std::ifstream in(dir / "hot" / "halls.hot");
  const std::string text((std::istreambuf_iterator<char>(in)), {});
  ge::shooterbots::HotSpots h;
  std::string error;
  CHECK_MSG(ge::shooterbots::read_hotspots(text, h, error), error);
  CHECK(h.map == "halls" && h.sources.size() == 2);
  // Again: nothing new.
  CHECK_MSG(secli({"hotspots", "build", demos, to, "--no-pictures", "--json"}, out) == 0, out);
  CHECK_MSG(out.find("\"already_there\":2") != std::string::npos, out);
  CHECK_MSG(out.find("\"kills\":16") != std::string::npos, out);
}

TEST(another_map_and_bad_files_are_refused) {
  const fs::path dir = folder();
  std::string out;
  CHECK(secli({"hotspots", "build", (dir / "demos").string(), "--map=dm3",
               "--out=" + (dir / "hot2").string(), "--no-pictures"},
              out) == 1);
  CHECK_MSG(out.find("hotspots maps") != std::string::npos, out);
  CHECK(secli({"hotspots", "build", (dir / "nowhere").string()}, out) == 1);
  CHECK(secli({"hotspots", "build"}, out) == 2);
  CHECK(secli({"hotspots", "draw", (dir / "demos" / "readme.txt").string()}, out) == 1);
  CHECK_MSG(out.find("ge-hotspots") != std::string::npos, out);
}
