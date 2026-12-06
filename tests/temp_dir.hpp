// A test's scratch folder cleared: every file and folder under it removed, the folder too. A
// file still open (a stream the test reads at its end, a recording a server holds, a virus
// scanner looking at a file just written) cannot be removed on Windows, so a removal that fails
// is tried again for up to half a second and then left: a scratch folder left behind fails no
// test, and the next run clears it.
//
// ge:summary Clears a test's scratch folder, past a file Windows still holds open
// ge:keywords test temp scratch folder remove-all clear-dir windows open-file
// ge:skill testing
#pragma once

#include <chrono>
#include <filesystem>
#include <system_error>
#include <thread>

namespace ge::test {

inline void clear_dir(const std::filesystem::path& dir) {
  for (int i = 0; i < 10; i++) {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    if (!ec) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
}

}  // namespace ge::test
