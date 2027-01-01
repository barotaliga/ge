// What a process and the machine use, by platform.
//
// ge:summary process_use and machine_size on Linux, macOS and Windows
// ge:keywords server scaling measure proc cgroup proc_pid_rusage getprocesstimes
// ge:skill net perf
// ge:test tests/server_scale_measure_test.cpp
#include "server/scale_measure.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// After windows.h, whose types it uses.
#include <psapi.h>
#elif defined(__APPLE__)
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <sys/sysctl.h>
#include <unistd.h>
#else
#include <unistd.h>
#endif

namespace ge::server {

namespace {
constexpr double kMb = 1024.0 * 1024.0;
}  // namespace

#if defined(_WIN32)

bool process_use(long pid, ProcessUse& out) {
  HANDLE p =
      OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
  if (p == nullptr) return false;
  FILETIME made, ended, kernel, user;
  PROCESS_MEMORY_COUNTERS_EX m{};
  m.cb = sizeof m;
  const bool ok =
      GetProcessTimes(p, &made, &ended, &kernel, &user) != 0 &&
      K32GetProcessMemoryInfo(p, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m) != 0;
  CloseHandle(p);
  if (!ok) return false;
  const auto ticks = [](const FILETIME& t) {
    return static_cast<double>((static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime);
  };
  out.cpu_s = (ticks(kernel) + ticks(user)) / 1e7;
  out.memory_mb = static_cast<double>(m.PrivateUsage) / kMb;
  return true;
}

long own_process() { return static_cast<long>(GetCurrentProcessId()); }

MachineSize machine_size() {
  MachineSize s;
  s.cores = std::max(1.0, static_cast<double>(std::thread::hardware_concurrency()));
  MEMORYSTATUSEX m{};
  m.dwLength = sizeof m;
  if (GlobalMemoryStatusEx(&m) != 0) {
    s.memory_mb = static_cast<double>(m.ullTotalPhys) / kMb;
    s.free_mb = static_cast<double>(m.ullAvailPhys) / kMb;
  }
  return s;
}

#elif defined(__APPLE__)

bool process_use(long pid, ProcessUse& out) {
  rusage_info_v2 r{};
  if (proc_pid_rusage(static_cast<int>(pid), RUSAGE_INFO_V2,
                      reinterpret_cast<rusage_info_t*>(&r)) != 0)
    return false;
  // Counted in the machine's ticks, which are not nanoseconds on every Mac.
  static const double tick_ns = [] {
    mach_timebase_info_data_t t{};
    return mach_timebase_info(&t) == KERN_SUCCESS && t.denom != 0
               ? static_cast<double>(t.numer) / static_cast<double>(t.denom)
               : 1.0;
  }();
  out.cpu_s = static_cast<double>(r.ri_user_time + r.ri_system_time) * tick_ns / 1e9;
  out.memory_mb = static_cast<double>(r.ri_phys_footprint) / kMb;
  return true;
}

long own_process() { return static_cast<long>(getpid()); }

MachineSize machine_size() {
  MachineSize s;
  s.cores = std::max(1.0, static_cast<double>(std::thread::hardware_concurrency()));
  uint64_t all = 0;
  size_t size = sizeof all;
  if (sysctlbyname("hw.memsize", &all, &size, nullptr, 0) == 0)
    s.memory_mb = static_cast<double>(all) / kMb;
  vm_statistics64_data_t v{};
  mach_msg_type_number_t n = HOST_VM_INFO64_COUNT;
  const mach_port_t host = mach_host_self();
  if (host_statistics64(host, HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&v), &n) ==
      KERN_SUCCESS)
    s.free_mb = static_cast<double>(static_cast<uint64_t>(v.free_count) + v.inactive_count +
                                    v.purgeable_count) *
                static_cast<double>(getpagesize()) / kMb;
  return s;
}

#else

namespace {

// The number after `key` in a file of "key   123 kB" lines; -1 when it is not there.
double field_kb(const std::string& path, const std::string& key) {
  std::ifstream in(path);
  std::string word;
  while (in >> word) {
    if (word == key) {
      double v = 0;
      return in >> v ? v : -1;
    }
    std::getline(in, word);
  }
  return -1;
}

// A control group file's first number; -1 for "max" or no file.
double group_number(const char* name) {
  std::ifstream in(std::string("/sys/fs/cgroup/") + name);
  double v = -1;
  return in >> v ? v : -1;
}

}  // namespace

bool process_use(long pid, ProcessUse& out) {
  const std::string at = "/proc/" + std::to_string(pid);
  std::ifstream in(at + "/stat");
  std::string line;
  if (!std::getline(in, line)) return false;
  // The name stands in brackets and may hold spaces: the fields are counted from its end.
  const size_t end = line.rfind(')');
  if (end == std::string::npos) return false;
  std::istringstream rest(line.substr(end + 1));
  std::string skip;
  for (int i = 0; i < 11; i++) rest >> skip;
  double user = 0, system = 0;
  if (!(rest >> user >> system)) return false;
  out.cpu_s = (user + system) / static_cast<double>(sysconf(_SC_CLK_TCK));
  double kb = field_kb(at + "/status", "RssAnon:");
  if (kb < 0) kb = field_kb(at + "/status", "VmRSS:");
  out.memory_mb = std::max(kb, 0.0) / 1024;
  return true;
}

long own_process() { return static_cast<long>(getpid()); }

MachineSize machine_size() {
  MachineSize s;
  s.cores = std::max(1.0, static_cast<double>(std::thread::hardware_concurrency()));
  {
    std::ifstream in("/sys/fs/cgroup/cpu.max");
    double quota = 0, period = 0;
    if (in >> quota >> period && quota > 0 && period > 0)
      s.cores = std::min(s.cores, quota / period);
  }
  s.memory_mb = std::max(field_kb("/proc/meminfo", "MemTotal:"), 0.0) / 1024;
  s.free_mb = std::max(field_kb("/proc/meminfo", "MemAvailable:"), 0.0) / 1024;
  if (const double most = group_number("memory.max"); most > 0) {
    const double used = std::max(group_number("memory.current"), 0.0);
    s.memory_mb = std::min(s.memory_mb, most / kMb);
    s.free_mb = std::min(s.free_mb, std::max(most - used, 0.0) / kMb);
  }
  return s;
}

#endif

}  // namespace ge::server
