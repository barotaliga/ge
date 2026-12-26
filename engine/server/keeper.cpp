// The keeper per platform: a watcher process at the end of a pipe, or a job object (keeper.hpp).
//
// ge:summary The keeper's watcher process (POSIX) and job object (Windows)
// ge:keywords server process keeper watcher fork pipe job-object kill-on-close
// ge:skill net
// ge:test tests/server_keeper_test.cpp
#include "server/keeper.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <cerrno>
#endif

namespace ge::server {

#ifdef _WIN32

bool keeper_open(Keeper& k, std::string& error) {
  keeper_close(k);
  HANDLE job = CreateJobObjectA(nullptr, nullptr);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
  info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  if (job == nullptr ||
      !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof info)) {
    error = "no job object (error " + std::to_string(GetLastError()) + ")";
    if (job != nullptr) CloseHandle(job);
    return false;
  }
  k.handle = reinterpret_cast<intptr_t>(job);
  return true;
}

void keeper_add(Keeper& k, long pid) {
  if (k.handle == -1) return;
  HANDLE h = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
  if (h == nullptr) return;
  AssignProcessToJobObject(reinterpret_cast<HANDLE>(k.handle), h);
  CloseHandle(h);
}

void keeper_drop(Keeper&, long) {}  // a job forgets a process that ended

void keeper_close(Keeper& k) {
  if (k.handle != -1) CloseHandle(reinterpret_cast<HANDLE>(k.handle));
  k = Keeper{};
}

#else

namespace {

constexpr int kMost = 256;           // helpers a watcher remembers
constexpr int kGraceMs = 2000;       // between asking a helper to stop and making it
constexpr int kMostFiles = 1 << 16;  // descriptors closed in the watcher at most

// The watcher's whole life. It is a fork of a process that may have threads, so it calls only
// what is safe there: no allocation, no locks, no output.
[[noreturn]] void watch(int from) {
  ::setsid();  // Ctrl-C at the terminal ends the parent, not the watcher
  for (const int s : {SIGINT, SIGTERM, SIGHUP}) ::signal(s, SIG_IGN);
  const long files = ::sysconf(_SC_OPEN_MAX);
  const int last = files > 0 && files < kMostFiles ? static_cast<int>(files) : kMostFiles;
  for (int fd = 0; fd < last; fd++) {
    if (fd != from) ::close(fd);
  }
  long kept[kMost];
  int count = 0;
  for (;;) {
    long told = 0;  // a helper's id, or minus it when it is gone; one write of a pipe is whole
    const ssize_t n = ::read(from, &told, sizeof told);
    if (n < 0 && errno == EINTR) continue;
    if (n != static_cast<ssize_t>(sizeof told)) break;
    if (told > 0 && count < kMost) kept[count++] = told;
    for (int i = 0; told < 0 && i < count; i++) {
      if (kept[i] != -told) continue;
      kept[i] = kept[--count];
      break;
    }
  }
  for (int i = 0; i < count; i++) ::kill(static_cast<pid_t>(kept[i]), SIGTERM);
  for (int waited = 0; count > 0 && waited < kGraceMs; waited += 50) {
    const timespec nap{0, 50'000'000};
    ::nanosleep(&nap, nullptr);
    for (int i = count - 1; i >= 0; i--) {
      if (::kill(static_cast<pid_t>(kept[i]), 0) != 0) kept[i] = kept[--count];
    }
  }
  for (int i = 0; i < count; i++) ::kill(static_cast<pid_t>(kept[i]), SIGKILL);
  ::_exit(0);
}

void tell(const Keeper& k, long what) {
  if (k.handle == -1) return;
  while (::write(static_cast<int>(k.handle), &what, sizeof what) < 0 && errno == EINTR) {
  }
}

}  // namespace

bool keeper_open(Keeper& k, std::string& error) {
  keeper_close(k);
  int ends[2];
  if (::pipe(ends) != 0) {
    error = "no pipe (error " + std::to_string(errno) + ")";
    return false;
  }
  const pid_t child = ::fork();
  if (child == 0) watch(ends[0]);
  ::close(ends[0]);
  if (child < 0) {
    error = "no second process (error " + std::to_string(errno) + ")";
    ::close(ends[1]);
    return false;
  }
  ::fcntl(ends[1], F_SETFD, FD_CLOEXEC);  // a helper that held it would keep the watcher waiting
  k.handle = ends[1];
  k.watcher = static_cast<long>(child);
  return true;
}

void keeper_add(Keeper& k, long pid) {
  if (pid > 0) tell(k, pid);
}

void keeper_drop(Keeper& k, long pid) {
  if (pid > 0) tell(k, -pid);
}

void keeper_close(Keeper& k) {
  if (k.handle != -1) {
    ::close(static_cast<int>(k.handle));
    int status = 0;
    while (::waitpid(static_cast<pid_t>(k.watcher), &status, 0) < 0 && errno == EINTR) {
    }
  }
  k = Keeper{};
}

#endif

}  // namespace ge::server
