// Runs every TEST registered in this executable, prints one line per test. Exit 0 all
// passed, 1 any failed, 77 skipped (ge::test::skip: the machine cannot run it). A test that
// throws fails with the exception's words and the rest still run; each line is flushed as it is
// printed, so a test that kills the process leaves the names of those before it in the log.
//
// ge:summary Runs every TEST registered in a test executable
// ge:keywords test runner main ctest exception
// ge:skill testing
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#include "check.hpp"

#if defined(_MSC_VER)
#include <stdlib.h>
#endif

namespace {

const char* g_running = "";  // the test running, for a process that dies inside it

#if defined(_MSC_VER)
// Windows' C library ends the process on a bad argument (a format it does not know, a null where
// a string goes) with no word; this names it and the test before the process ends.
void on_bad_argument(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t) {
  std::fprintf(stderr, "FAIL %s: a C library call was given an argument it refuses\n", g_running);
  std::fflush(stderr);
  std::_Exit(3);
}
#endif

// An exception no test caught (thrown on another thread) names the test before the process ends.
[[noreturn]] void on_terminate() {
  std::fprintf(stderr, "FAIL %s: the process was ended (an exception thrown on another thread?)\n",
               g_running);
  std::fflush(stderr);
  std::_Exit(3);
}

}  // namespace

int main() {
  std::set_terminate(on_terminate);
#if defined(_MSC_VER)
  _set_invalid_parameter_handler(on_bad_argument);
#endif
  int ran = 0;
  for (ge::test::Case* c = ge::test::cases(); c; c = c->next) {
    const int before = ge::test::failures();
    g_running = c->name;
    try {
      c->fn();
    } catch (const std::exception& e) {
      ge::test::fail(c->name, 0, std::string("threw: ") + e.what());
    } catch (...) {
      ge::test::fail(c->name, 0, "threw something that is no std::exception");
    }
    ++ran;
    std::printf("%s %s\n", ge::test::failures() == before ? "ok  " : "FAIL", c->name);
    std::fflush(stdout);
  }
  std::printf("%d tests, %d failures\n", ran, ge::test::failures());
  if (ge::test::failures() != 0) return 1;
  return ge::test::skipped() ? 77 : 0;  // 77: CTest's SKIP_RETURN_CODE for gpu_ and platform_
}
