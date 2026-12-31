// A server's finished recording appended to its map's hot spots
// (games/shooters_edge/client/demos/hot_append.hpp): the first match makes `hotspots/<map>.hot`, a
// second match grows it, the same recording handed over again adds nothing, a file that does not
// read is refused by name, and the server's hook does nothing until `sv_hotspots` is on.
//
// ge:summary Tests: sv_hotspots: recordings appended to a map's hot file once each; the rule
// ge:keywords test hotspots sv_hotspots append_hotspots hot_recorded is_hot_rule append twice
// ge:skill shooterbots testing
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooterbots/hotspots.hpp"
#include "shooters_edge/client/demos/hot_append.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sb = ge::shooterbots;
namespace fs = std::filesystem;

namespace {

fs::path scratch(const char* name) {
  const fs::path dir = fs::temp_directory_path() / "ge_hot_append_test" / name;
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  return dir;
}

fs::path recording(const fs::path& dir, const char* name) {
  const std::vector<uint8_t> bytes = cl::write_multiview_match(cl::highlight_match());
  const fs::path p = dir / name;
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  return p;
}

sb::HotSpots file(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  sb::HotSpots h;
  std::string error;
  CHECK_MSG(sb::read_hotspots(text, h, error), error.c_str());
  return h;
}

}  // namespace

TEST(each_recording_grows_the_maps_file_once) {
  const fs::path dir = scratch("grow");
  const fs::path first = recording(dir, "halls-1.mvd"), second = recording(dir, "halls-2.mvd");
  cl::HotAppend got;
  std::string error;
  CHECK_MSG(cl::append_hotspots(first, dir / "hotspots", got, error), error.c_str());
  CHECK(got.maps == 1 && got.added == 1 && got.events > 0);
  const sb::HotSpots one = file(dir / "hotspots" / "halls.hot");
  CHECK(one.sources.size() == 1 && one.sources[0].name == "halls-1.mvd");
  CHECK(static_cast<int>(one.events.size()) == got.events);

  CHECK_MSG(cl::append_hotspots(second, dir / "hotspots", got, error), error.c_str());
  const sb::HotSpots two = file(dir / "hotspots" / "halls.hot");
  CHECK(two.sources.size() == 2 && two.events.size() == 2 * one.events.size());

  // The same recording again: nothing added, the file as it was.
  CHECK(cl::append_hotspots(first, dir / "hotspots", got, error));
  CHECK(got.maps == 1 && got.added == 0 && got.files.empty());
  CHECK(file(dir / "hotspots" / "halls.hot").events.size() == two.events.size());
}

TEST(a_damaged_file_and_a_missing_recording_are_refused_by_name) {
  const fs::path dir = scratch("refuse");
  const fs::path rec = recording(dir, "halls.mvd");
  fs::create_directories(dir / "hotspots");
  std::ofstream(dir / "hotspots" / "halls.hot") << "not a hot file\n";
  cl::HotAppend got;
  std::string error;
  CHECK(!cl::append_hotspots(rec, dir / "hotspots", got, error));
  CHECK_MSG(error.find("halls.hot") != std::string::npos, error.c_str());
  error.clear();
  CHECK(!cl::append_hotspots(dir / "none.mvd", dir / "hotspots", got, error));
  CHECK_MSG(error.find("none.mvd") != std::string::npos, error.c_str());
}

TEST(the_servers_hook_waits_for_the_rule) {
  const fs::path dir = scratch("hook");
  fs::create_directories(dir / "game" / "demos");
  const fs::path rec = recording(dir / "game" / "demos", "halls.mvd");
  ge::server::ServerConfig c;
  c.root = dir.string();
  CHECK(cl::hot_recorded(c, "game", rec.string()).empty());  // unset: off
  c.rules["sv_hotspots"] = "0";
  CHECK(cl::hot_recorded(c, "game", rec.string()).empty());
  CHECK(cl::hot_wait().empty());
  CHECK(!fs::exists(dir / "game" / "hotspots"));
  // On: the bytes are taken at once and a worker reads them, so the file may go meanwhile (a
  // match that joins a series); the same match twice is read one after the other.
  c.rules["sv_hotspots"] = "1";
  CHECK(cl::hot_recorded(c, "game", rec.string()).empty());
  CHECK(cl::hot_recorded(c, "game", rec.string()).empty());
  fs::remove(rec);
  const std::vector<std::string> said = cl::hot_wait();
  CHECK(said.size() == 2);
  if (said.size() == 2) {
    CHECK_MSG(said[0].find("added to") != std::string::npos, said[0].c_str());
    CHECK_MSG(said[1].find("read before") != std::string::npos, said[1].c_str());
  }
  CHECK(fs::exists(dir / "game" / "hotspots" / "halls.hot"));
  CHECK(cl::hot_recorded(c, "game", rec.string()).find("cannot read") != std::string::npos);
  CHECK(cl::is_hot_rule("sv_hotspots") && !cl::is_hot_rule("sv_autorecord"));
}
