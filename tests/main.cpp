// Runs the TESTs registered in this executable, prints one line per test. A module's test files
// share one executable: `--file=<topic>_test` runs only the TESTs of tests/<topic>_test.cpp (each
// file is its own CTest case), `--list` prints every file and TEST it holds, and no argument runs
// them all. Exit 0 all passed, 1 any failed, 77 skipped (ge::test::skip: the machine cannot run
// it). A test that throws fails with the exception's words and the rest still run; each line is
// flushed as it is printed, so a test that kills the process leaves the names of those before it in
// the log.
//
// ge:summary Runs every TEST registered in a test executable
// ge:keywords test runner main ctest exception file-filter list one-executable-a-module
// ge:skill testing
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <string_view>

#include "check.hpp"
#include "lab/own_caches.hpp"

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

#if defined(_WIN32)
// On Windows a crash (a bad pointer, an abort) names the test it happened in; elsewhere the
// sanitizers' own handlers report it with a stack. Only plain stdio: the process is broken.
extern "C" void on_crash(int sig) {
  const char* what = sig == SIGSEGV   ? "a memory access the process may not make"
                     : sig == SIGABRT ? "an abort"
                                      : "a fatal signal";
  std::fputs("FAIL ", stderr);
  std::fputs(*g_running != '\0' ? g_running : "(before the first test)", stderr);
  std::fputs(": the process crashed: ", stderr);
  std::fputs(what, stderr);
  std::fputs("\n", stderr);
  std::fflush(stderr);
  std::_Exit(3);
}
#endif

// A test file's topic from its path: "tests/core_math_test.cpp" is "core_math_test".
std::string_view stem_of(std::string_view path) {
  const size_t slash = path.find_last_of("/\\");
  if (slash != std::string_view::npos) path.remove_prefix(slash + 1);
  const size_t dot = path.rfind('.');
  return dot == std::string_view::npos ? path : path.substr(0, dot);
}

}  // namespace

int main(int argc, char** argv) {
  std::string_view only;  // "": every file
  for (int i = 1; i < argc; i++) {
    const std::string_view a = argv[i];
    if (a == "--list") {
      for (ge::test::Case* c = ge::test::cases(); c; c = c->next)
        std::printf("%.*s %s\n", static_cast<int>(stem_of(c->file).size()), stem_of(c->file).data(),
                    c->name);
      return 0;
    }
    if (a.starts_with("--file=")) {
      only = a.substr(7);
      continue;
    }
    std::fprintf(stderr,
                 "unknown argument '%s': the test runner takes --file=<topic>_test (one test "
                 "file's TESTs) or --list\n",
                 argv[i]);
    return 2;
  }
  ge::lab::own_caches(GE_TEST_CACHE_DIR);
  std::set_terminate(on_terminate);
#if defined(_WIN32)
  std::signal(SIGSEGV, on_crash);
  std::signal(SIGABRT, on_crash);
#endif
#if defined(_MSC_VER)
  _set_invalid_parameter_handler(on_bad_argument);
#endif
  int ran = 0;
  for (ge::test::Case* c = ge::test::cases(); c; c = c->next) {
    if (!only.empty() && stem_of(c->file) != only) continue;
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
  if (ran == 0 && !only.empty()) {
    std::fprintf(stderr,
                 "no TEST of tests/%.*s.cpp in this executable: --list names the files it holds\n",
                 static_cast<int>(only.size()), only.data());
    return 1;
  }
  std::printf("%d tests, %d failures\n", ran, ge::test::failures());
  if (ge::test::failures() != 0) return 1;
  return ge::test::skipped() ? 77 : 0;  // 77: CTest's SKIP_RETURN_CODE for gpu_ and platform_
}
