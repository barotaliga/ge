// server/scale_measure.hpp: this process's own processor time grows with work, its memory with
// what it holds, and the machine's size is sane.
//
// ge:summary Test: a process's processor time and memory, the machine's size
// ge:keywords test server scaling measure process_use machine_size
// ge:skill net testing
#include "server/scale_measure.hpp"

#include <string>
#include <vector>

#include "check.hpp"

using namespace ge::server;

TEST(scale_measure_sees_work_and_memory) {
  ProcessUse a, b;
  CHECK(process_use(own_process(), a));
  std::vector<unsigned char> held(64u << 20, 1);
  volatile double x = 0;
  for (int i = 0; i < 30'000'000; i++) x = x + held[static_cast<size_t>(i)];
  CHECK(process_use(own_process(), b));
  CHECK_MSG(b.cpu_s > a.cpu_s, std::to_string(a.cpu_s) + " then " + std::to_string(b.cpu_s));
  CHECK_MSG(b.memory_mb > a.memory_mb + 40, std::to_string(b.memory_mb - a.memory_mb));
  CHECK(!process_use(0x3ffffff0, a));
}

TEST(scale_measure_sees_the_machine) {
  const MachineSize m = machine_size();
  CHECK(m.cores > 0 && m.cores < 4096);
  CHECK_MSG(m.memory_mb > 100 && m.free_mb > 0 && m.free_mb <= m.memory_mb,
            std::to_string(m.memory_mb) + " " + std::to_string(m.free_mb));
}
