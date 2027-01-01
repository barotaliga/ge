// The running mark: held while its object lives, by several at once, and not by a file left behind.
//
// ge:summary Tests the running mark: held, shared, moved, dropped, and a file left behind
// ge:keywords test running-mark is_running lock-file
// ge:skill write-code testing
#include <filesystem>
#include <utility>

#include "check.hpp"
#include "core/running_mark.hpp"

using ge::core::is_running;
using ge::core::RunningMark;

TEST(a_mark_is_held_as_long_as_it_lives) {
  const auto file = std::filesystem::temp_directory_path() / "ge_running_mark.lock";
  std::error_code ec;
  std::filesystem::remove(file, ec);
  CHECK(!is_running(file));
  CHECK(!std::filesystem::exists(file));  // asking makes no file
  {
    RunningMark a(file);
    CHECK(a.held() && is_running(file));
    RunningMark b(file);
    CHECK(b.held());
    a = std::move(b);
    CHECK(a.held() && is_running(file));
  }
  CHECK(std::filesystem::exists(file) && !is_running(file));  // the file left says nothing
  CHECK(!RunningMark(file.parent_path() / "ge_no_such_folder" / "x.lock").held());
  std::filesystem::remove(file, ec);
}
