// A console fed by a file, defined (commands_file.hpp).
//
// ge:summary A console fed by a file, defined: the lines appended since the last look
// ge:keywords commands-file commands_added commands_file_open
// ge:skill console
// ge:test tests/console_commands_file_test.cpp
#include "console/commands_file.hpp"

#include <filesystem>
#include <fstream>
#include <system_error>

#include "console/console.hpp"

namespace ge::console {

namespace {

std::streamoff file_size(const std::string& path) {
  std::error_code ec;
  const auto n = std::filesystem::file_size(path, ec);
  return ec ? 0 : static_cast<std::streamoff>(n);
}

}  // namespace

CommandsFile commands_file_open(const std::string& path) {
  return {path, path.empty() ? 0 : file_size(path)};
}

std::string commands_added(CommandsFile& f) {
  if (f.path.empty()) return {};
  const std::streamoff size = file_size(f.path);
  if (size < f.seen) f.seen = 0;
  if (size == f.seen) return {};
  std::ifstream in(f.path, std::ios::binary);
  in.seekg(f.seen);
  std::string text(static_cast<size_t>(size - f.seen), '\0');
  in.read(text.data(), static_cast<std::streamsize>(text.size()));
  text.resize(static_cast<size_t>(in.gcount()));
  const size_t end = text.rfind('\n');
  if (end == std::string::npos) return {};
  text.resize(end + 1);
  f.seen += static_cast<std::streamoff>(text.size());
  return text;
}

void CommandsFeed::feed(Console& con, uint64_t now_ns) {
  if (file.path.empty() || now_ns < next_ns) return;
  next_ns = now_ns + 250'000'000;
  if (const std::string lines = commands_added(file); !lines.empty()) con.execute(lines);
}

}  // namespace ge::console
