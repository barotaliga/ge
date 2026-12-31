// engine/server/process.cpp: a program started for work beside a game runs at the lowest priority.
//
// ge:summary Tests that a program started idle has the lowest priority and one started plainly not
// ge:keywords test spawn_detached idle low-priority background-program
// ge:skill net testing
#ifndef _WIN32
#include <sys/resource.h>
#endif

#include <filesystem>
#include <string>

#include "check.hpp"
#include "server/process.hpp"

TEST(a_program_started_idle_runs_at_the_lowest_priority) {
#ifdef _WIN32
  ge::test::skip("reads the priority with getpriority, which Windows does not have");
#else
  const std::string log =
      (std::filesystem::temp_directory_path() / "ge_server_process_idle.log").string();
  for (const bool idle : {false, true}) {
    long pid = 0;
    std::string error;
    CHECK_MSG(ge::server::spawn_detached({"/bin/sleep", "30"}, "", log, pid, error, idle), error);
    const int now = getpriority(PRIO_PROCESS, static_cast<id_t>(pid));
    CHECK(idle ? now == 19 : now == getpriority(PRIO_PROCESS, 0));
    CHECK(ge::server::process_stop(pid, 2000, error));
  }
#endif
}
