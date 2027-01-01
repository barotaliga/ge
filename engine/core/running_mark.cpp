// The running mark, defined: flock on POSIX, LockFileEx on Windows.
//
// ge:summary The running mark's definitions: flock on POSIX, LockFileEx on Windows
// ge:keywords running-mark is_running RunningMark flock lockfileex
// ge:skill write-code
// ge:test tests/core_running_mark_test.cpp
#include "core/running_mark.hpp"

#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace ge::core {

namespace {

#ifdef _WIN32

intptr_t open_file(const std::filesystem::path& file, bool make) {
  const HANDLE h = CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                               make ? OPEN_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  return h == INVALID_HANDLE_VALUE ? -1 : reinterpret_cast<intptr_t>(h);
}
bool lock_file(intptr_t h, bool alone) {
  OVERLAPPED at{};
  const DWORD how = LOCKFILE_FAIL_IMMEDIATELY | (alone ? LOCKFILE_EXCLUSIVE_LOCK : 0);
  return LockFileEx(reinterpret_cast<HANDLE>(h), how, 0, 1, 0, &at) != 0;
}
void close_file(intptr_t h) { CloseHandle(reinterpret_cast<HANDLE>(h)); }

#else

intptr_t open_file(const std::filesystem::path& file, bool make) {
  // Not handed to the programs this one starts, which would hold the mark after it ended.
  return ::open(file.c_str(), O_RDWR | O_CLOEXEC | (make ? O_CREAT : 0), 0644);
}
bool lock_file(intptr_t h, bool alone) {
  return ::flock(static_cast<int>(h), (alone ? LOCK_EX : LOCK_SH) | LOCK_NB) == 0;
}
void close_file(intptr_t h) { ::close(static_cast<int>(h)); }

#endif

}  // namespace

RunningMark::RunningMark(const std::filesystem::path& file) : handle_(open_file(file, true)) {
  if (handle_ != -1 && !lock_file(handle_, false)) drop();
}

RunningMark::~RunningMark() { drop(); }

RunningMark::RunningMark(RunningMark&& o) noexcept : handle_(std::exchange(o.handle_, -1)) {}

RunningMark& RunningMark::operator=(RunningMark&& o) noexcept {
  if (this != &o) {
    drop();
    handle_ = std::exchange(o.handle_, -1);
  }
  return *this;
}

void RunningMark::drop() {
  if (handle_ != -1) close_file(handle_);
  handle_ = -1;
}

bool is_running(const std::filesystem::path& file) {
  const intptr_t h = open_file(file, false);
  if (h == -1) return false;
  const bool free = lock_file(h, true);
  close_file(h);
  return !free;
}

}  // namespace ge::core
