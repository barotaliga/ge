// THE TEST HARNESS: no dependency, one header. A test file is a list of
// TEST(name) blocks; CHECK records a failure and carries on, so one run
// names every broken case. A module's test files share one executable, and each
// file is its own CTest case run as `<executable> --file=<topic>_test`
// (tests/CMakeLists.txt); exit code 1 on any failure.
//
// ge:summary The test harness: TEST blocks, CHECK, CHECK_BITS, skip
// ge:keywords test harness check check-bits assert skip
// ge:skill testing
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace ge::test {

struct Case {
  const char* name;
  void (*fn)();
  Case* next;
  const char* file;  // the test file's path (__FILE__), whose stem `--file=` picks
};

inline Case*& cases() {
  static Case* head = nullptr;
  return head;
}
inline int& failures() {
  static int n = 0;
  return n;
}

struct Register {
  Case node;
  Register(const char* name, void (*fn)(), const char* file) : node{name, fn, cases(), file} {
    cases() = &node;
  }
};

inline uint64_t bits(double v) {
  uint64_t u;
  std::memcpy(&u, &v, sizeof u);
  return u;
}

// A test executable that cannot run here (no GPU adapter, no display) skips: main() exits 77,
// which CTest reports as skipped rather than passed.
inline bool& skipped() {
  static bool s = false;
  return s;
}
inline void skip(const std::string& why) {
  if (!skipped()) std::fprintf(stderr, "SKIP %s\n", why.c_str());
  skipped() = true;
}

inline void fail(const char* file, int line, const std::string& what) {
  ++failures();
  std::fprintf(stderr, "%s:%d: FAIL %s\n", file, line, what.c_str());
}

// The project root, so a test can open tests/golden/* from any build dir.
inline std::string root_path(const char* rel) { return std::string(GE_SOURCE_DIR) + "/" + rel; }

// The body of CHECK_BITS / CHECK_BITS_ANY_NAN: a function, so a long expression never truncates.
inline void check_bits(double got, double want, bool any_nan, const char* expr, const char* file,
                       int line) {
  if (any_nan && got != got && want != want) return;
  if (bits(got) == bits(want)) return;
  char m[128];
  std::snprintf(m, sizeof m, ": got %.17g (%016llx) want %.17g (%016llx)", got,
                static_cast<unsigned long long>(bits(got)), want,
                static_cast<unsigned long long>(bits(want)));
  fail(file, line, std::string(expr) + m);
}

}  // namespace ge::test

#define GE_CAT2(a, b) a##b
#define GE_CAT(a, b) GE_CAT2(a, b)
#define TEST(name)                                                                       \
  static void GE_CAT(test_, name)();                                                     \
  static ::ge::test::Register GE_CAT(reg_, name)(#name, &GE_CAT(test_, name), __FILE__); \
  static void GE_CAT(test_, name)()

#define CHECK(cond) ((cond) ? (void)0 : ::ge::test::fail(__FILE__, __LINE__, "CHECK(" #cond ")"))

// CHECK with the failure said in words: what failed, where, and what to read next. The message
// is built only when the check fails.
#define CHECK_MSG(cond, msg) ((cond) ? (void)0 : ::ge::test::fail(__FILE__, __LINE__, (msg)))

// Bit equality of two doubles — the determinism contract is bits, not closeness.
#define CHECK_BITS(got, want) ::ge::test::check_bits((got), (want), false, #got, __FILE__, __LINE__)

// CHECK_BITS with every NaN equal to every NaN: the determinism contract has one NaN, and its
// payload and sign are not part of it. Use it wherever a golden row may hold a NaN.
#define CHECK_BITS_ANY_NAN(got, want) \
  ::ge::test::check_bits((got), (want), true, #got, __FILE__, __LINE__)
