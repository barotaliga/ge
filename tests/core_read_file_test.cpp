// engine/core/read_file: a file's bytes come back whole, an empty one is read as empty, and a path
// that is not there, or is a folder, is refused with nothing left in the buffer.
//
// ge:summary Test: a whole file read, an empty one, a missing one
// ge:keywords test read_file whole empty missing
// ge:skill testing
#include "core/read_file.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

#include "check.hpp"

namespace {

namespace fs = std::filesystem;

TEST(a_whole_file_is_read) {
  const fs::path dir = fs::temp_directory_path() / "ge_core_read_file_test";
  fs::create_directories(dir);
  std::vector<uint8_t> wrote(200'003);
  for (size_t i = 0; i < wrote.size(); ++i) wrote[i] = static_cast<uint8_t>(i * 31 + i / 256);
  std::ofstream(dir / "full", std::ios::binary)
      .write(reinterpret_cast<const char*>(wrote.data()),
             static_cast<std::streamsize>(wrote.size()));
  std::ofstream(dir / "empty", std::ios::binary).flush();

  std::vector<uint8_t> got{1, 2, 3};
  CHECK(ge::core::read_file(dir / "full", got));
  CHECK(got == wrote);
  CHECK(ge::core::read_file(dir / "empty", got));
  CHECK(got.empty());
  got = {1, 2, 3};
  CHECK(!ge::core::read_file(dir / "missing", got));
  CHECK(got.empty());
  CHECK(!ge::core::read_file(dir, got));
  fs::remove_all(dir);
}

#ifdef __linux__
TEST(a_file_with_no_size_is_read_to_its_end) {
  std::vector<uint8_t> got;
  CHECK(ge::core::read_file("/proc/self/maps", got));
  CHECK(!got.empty());
  CHECK(got.back() == '\n');
}
#endif

}  // namespace
