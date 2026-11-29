// Tests: the server's recordings folder (engine/server/demo_folder.hpp): the folder in the game's
// folder and a name with .. refused, the prefix and suffix round a name, the size cap, and the
// folder's cap with its oldest recordings removed or the new one refused.
//
// ge:summary Tests: the recordings folder, its names, the size cap and the oldest cleared
// ge:keywords test demo-folder sv_demo_dir sv_demo_maxdirsize sv_demo_clearold demo_room
// ge:skill replay testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "server/demo_folder.hpp"
#include "server/server.hpp"

namespace fs = std::filesystem;
namespace gs = ge::server;

namespace {

fs::path fresh_dir(const char* name) {
  const fs::path d = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(d, ec);
  fs::create_directories(d);
  return d;
}

// A recording of `kib` kilobytes, written `age_s` seconds ago.
void put(const fs::path& p, int kib, int age_s) {
  std::ofstream(p, std::ios::binary) << std::string(static_cast<size_t>(kib) * 1024, 'x');
  fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::seconds(age_s));
}

}  // namespace

TEST(the_settings_name_the_folder_and_the_recordings) {
  gs::ServerConfig c;
  c.demo_prefix = "cup_";
  c.demo_suffix = "_final";
  c.demo_max_kib = 2;
  const gs::DemoFolder f = gs::demo_folder(c);
  CHECK(f.dir == "demos");
  CHECK(gs::demo_name(f, "dm4-20261129-120000") == "cup_dm4-20261129-120000_final");
  CHECK(!gs::demo_full(f, 2048) && gs::demo_full(f, 2049));
  fs::path out;
  std::string said;
  CHECK(gs::demo_dir("game", f, out, said) && out == fs::path("game") / "demos");
  gs::DemoFolder up = f;
  up.dir = "../elsewhere";
  CHECK(!gs::demo_dir("game", up, out, said));
  CHECK_MSG(said.find("leaves the game's folder") != std::string::npos, said);
}

TEST(a_full_folder_loses_its_oldest_recordings_or_refuses) {
  const fs::path d = fresh_dir("ge_demo_folder_test");
  put(d / "old.ged", 4, 300);
  put(d / "older.geds", 4, 600);
  put(d / "new.ged", 4, 10);
  put(d / "notes.txt", 1, 900);  // not a recording: counted, never removed
  gs::DemoFolder f;
  f.max_dir_bytes = int64_t{20} * 1024;
  std::string said;
  CHECK(gs::demo_room(d, f, said) && said.empty());  // 13 KiB under 20
  f.max_dir_bytes = int64_t{6} * 1024;
  CHECK(!gs::demo_room(d, f, said));  // nothing may be removed
  CHECK_MSG(said.find("sv_demo_clearold") != std::string::npos, said);
  CHECK(fs::exists(d / "older.geds"));
  f.clear_old = 2;
  CHECK_MSG(gs::demo_room(d, f, said), said);  // the two oldest go: 5 KiB left
  CHECK(!fs::exists(d / "older.geds") && !fs::exists(d / "old.ged"));
  CHECK(fs::exists(d / "new.ged") && fs::exists(d / "notes.txt"));
  CHECK_MSG(said.find("older.geds") != std::string::npos, said);
  std::error_code ec;
  fs::remove_all(d, ec);
}
