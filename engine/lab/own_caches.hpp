// Where a test's process and a lab's smoke run keep what a game would put in the player's cache
// folder: a folder of the build's own, so a run neither fills the player's caches nor reads what a
// game he played left there. The programs they start inherit it. A folder already named in the
// environment wins.
//
// ge:summary Keeps the caches of tests and smoke runs in the build's folder, not the player's
// ge:keywords test lab smoke cache folder pipelines living-light environment player-files isolation
// ge:skill testing
#pragma once

#include <cstdlib>
#include <string>

namespace ge::lab {

// Call it first in main, before a thread starts. `dir` is a folder of the build.
inline void own_caches(const std::string& dir) {
  struct Cache {
    const char* variable;  // the setting that names the cache's folder
    const char* folder;
  };
  static constexpr Cache kCaches[] = {{"GE_GPU_CACHE", "/pipelines"},
                                      {"GE_CLASSIC_CACHE", "/classic"}};
  for (const Cache& c : kCaches) {
    const char* set = std::getenv(c.variable);  // NOLINT(concurrency-mt-unsafe): no thread yet
    if (set && *set) continue;
#if defined(_WIN32)
    _putenv_s(c.variable, (dir + c.folder).c_str());
#else
    setenv(c.variable, (dir + c.folder).c_str(), 1);  // NOLINT(concurrency-mt-unsafe)
#endif
  }
}

}  // namespace ge::lab
