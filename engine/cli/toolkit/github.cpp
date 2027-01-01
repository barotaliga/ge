// GitHub through its own command line, `gh`, so a report is the player's own and no key is ever in
// our hands. The request's body and the answer pass through two files only the player's folder
// holds, never through a shell.
//
// ge:summary GitHub's REST API asked through the player's own gh
// ge:keywords github gh api issue rest signed-in ask_gh
// ge:skill agent-interface
// ge:test tests/toolkit_bug_test.cpp
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "cli/toolkit/bug.hpp"
#include "server/process.hpp"

namespace ge::toolkit {

namespace fs = std::filesystem;

GithubAnswer ask_gh(const std::string& scratch, const std::string& method, const std::string& path,
                    const std::string& body) {
  GithubAnswer a;
  std::error_code ec;
  fs::create_directories(scratch, ec);
  const std::string stem =
      (fs::path(scratch) /
       ("ask-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
          .string();
  const std::string in = stem + ".json", out = stem + ".out";
  std::vector<std::string> argv = {"gh", "api", "--hostname", "github.com", "-X", method, path};
  if (!body.empty()) {
    std::ofstream(in, std::ios::binary) << body;
    argv.insert(argv.end(), {"--input", in});
  }
  int code = 0;
  std::string error;
  const bool ran = server::run_wait(argv, out, code, error);
  std::ifstream f(out, std::ios::binary);
  a.text.assign(std::istreambuf_iterator<char>(f), {});
  f.close();
  fs::remove(in, ec);
  fs::remove(out, ec);
  if (!ran || code == 127) {
    a.why = "GitHub's command line, gh, is not installed";
  } else if (code == 4 || a.text.find("gh auth login") != a.text.npos) {
    a.why = "gh is not signed in to GitHub (gh auth login signs in)";
  } else if (code != 0) {
    a.why = "GitHub refused: " + a.text.substr(0, 300);
  } else {
    a.ok = true;
  }
  return a;
}

}  // namespace ge::toolkit
