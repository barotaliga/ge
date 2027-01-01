// WHAT A PROCESS AND THE MACHINE USE (docs/servers.md § Servers that start as they are needed): a
// process's processor time and memory, the machine's cores and free memory, as the operating
// system counts them. A container's own limits (Linux control groups) count as the machine's.
//
// Memory is what the process alone holds (its private pages), so ten servers of one program do not
// count the program ten times.
//
// ge:summary A process's processor time and private memory; the machine's cores and free memory
// ge:keywords server scaling measure cpu-time memory private-memory rss cgroup container proc
// ge:keywords process_use machine_size
// ge:skill net perf
// ge:test tests/server_scale_measure_test.cpp
#pragma once

namespace ge::server {

struct ProcessUse {
  double cpu_s = 0;  // the processor time it has used so far
  double memory_mb = 0;
};
// False when the system does not know the process.
bool process_use(long pid, ProcessUse& out);
// This process's own id.
long own_process();

struct MachineSize {
  double cores = 1;
  double memory_mb = 0;  // in all
  double free_mb = 0;    // what can still be given out
};
MachineSize machine_size();

}  // namespace ge::server
