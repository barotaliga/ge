// A progs file read from a path, with its line table beside it (progs_path.hpp).
//
// ge:summary A progs file read from a path with its line table beside it, refused with the reason
// ge:keywords progs-path load_progs_path sv_progs lines-file
// ge:skill quakec shooter
// ge:test tests/shooters_edge_mod_match_test.cpp
#include "shooters_edge/server/progs_path.hpp"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <sstream>
#include <vector>

namespace shooters_edge::server {

bool load_progs_path(const std::string& path, ge::quakec::Progs& out, std::string& error) {
  std::ifstream f(path, std::ios::binary);
  if (!f) {
    error = "load_mod: cannot read the progs " + path +
            ". Check the path (relative to where the game runs), or leave --progs and "
            "sv_progs empty for the test mod.";
    return false;
  }
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),
                                   std::istreambuf_iterator<char>());
  if (!ge::quakec::load_progs(bytes.data(), bytes.size(), out, error)) {
    error = "the mod " + path + " can't be loaded: " + error;
    return false;
  }
  std::ifstream lf(path + ".lines");
  if (!lf) return true;
  std::stringstream ss;
  ss << lf.rdbuf();
  std::vector<int32_t> lines;
  if (!ge::quakec::parse_lines(ss.str(), lines, error) ||
      !ge::quakec::set_lines(out, std::move(lines), error)) {
    error = "load_mod: " + path + ".lines: " + error +
            " (write the line table again beside the progs, or delete it)";
    return false;
  }
  return true;
}

}  // namespace shooters_edge::server
