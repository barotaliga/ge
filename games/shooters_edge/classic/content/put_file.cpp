// ge:summary Writes a file through a temporary one of its own and moves it into place
// ge:keywords put-file write-file atomic rename temporary part two-windows
// ge:skill classic vfs
// ge:test tests/classic_content_import_test.cpp
#include "shooters_edge/classic/content/put_file.hpp"

#include <atomic>
#include <fstream>
#include <string>

#include "net/local_pipe.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

std::error_code put_file(const fs::path& to, std::span<const uint8_t> bytes) {
  static std::atomic<uint32_t> count{0};
  std::error_code ec;
  if (to.has_parent_path()) {
    fs::create_directories(to.parent_path(), ec);
    if (ec) return ec;
  }
  fs::path part = to;
  part +=
      ".part" + std::to_string(net::local_process_id()) + "-" + std::to_string(count.fetch_add(1));
  std::error_code ignored;
  {
    std::ofstream file(part, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    file.close();
    if (!file) {
      fs::remove(part, ignored);
      return std::make_error_code(std::errc::io_error);
    }
  }
  fs::rename(part, to, ec);
  if (ec) fs::remove(part, ignored);
  return ec;
}

std::error_code put_file(const fs::path& to, std::string_view text) {
  return put_file(to, std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
}

}  // namespace ge::classic::content
