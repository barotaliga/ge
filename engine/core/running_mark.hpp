// WHETHER A PROGRAM RUNS, told through a file: the program holds a MARK on it from its start to
// its end, and another asks whether anybody does (a player's CLI asks before it changes a config
// the game would write over as it quits). The mark is the system's own lock on the file, so a
// program that crashed holds none, and the file's being there says nothing.
//
//   core::RunningMark mark(folder / core::kRunningFile);   // kept as long as the program runs
//   if (core::is_running(folder / core::kRunningFile)) ...
//
// Several programs may hold one mark at a time.
//
// ge:summary Whether a program runs: a lock held on a file for its lifetime, asked by another
// ge:keywords running-mark is_running RunningMark lock-file flock lockfileex program-running
// ge:skill write-code
// ge:test tests/core_running_mark_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <string_view>

namespace ge::core {

inline constexpr std::string_view kRunningFile = "running.lock";

class RunningMark {
 public:
  RunningMark() = default;
  // The file is made when missing (its folder must exist). Holding nothing where that fails.
  explicit RunningMark(const std::filesystem::path& file);
  ~RunningMark();
  RunningMark(RunningMark&& o) noexcept;
  RunningMark& operator=(RunningMark&& o) noexcept;
  RunningMark(const RunningMark&) = delete;
  RunningMark& operator=(const RunningMark&) = delete;
  bool held() const { return handle_ != -1; }

 private:
  void drop();
  intptr_t handle_ = -1;
};

// Whether a program holds the mark on `file` now; false where there is no such file.
bool is_running(const std::filesystem::path& file);

}  // namespace ge::core
