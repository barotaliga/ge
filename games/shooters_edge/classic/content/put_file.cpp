// ge:summary Writes a file through a temporary one of its own and moves it into place
// ge:keywords put-file write-file atomic rename temporary part two-windows
// ge:skill classic vfs
// ge:test tests/classic_content_import_test.cpp
#include "shooters_edge/classic/content/put_file.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

#include "net/local_pipe.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

namespace {

// How long a move over a file is tried again. Windows refuses one while another writer is moving
// its own copy there or a program has the file open, both over in a moment; elsewhere a move
// takes its place whatever the others do, so its first answer stands.
#if defined(_WIN32)
constexpr std::chrono::milliseconds kMoveFor{2000};
#else
constexpr std::chrono::milliseconds kMoveFor{0};
#endif

std::error_code move_over(const fs::path& from, const fs::path& to) {
  const auto until = std::chrono::steady_clock::now() + kMoveFor;
  for (std::chrono::milliseconds rest{1};;
       rest = std::min(rest * 2, std::chrono::milliseconds{32})) {
    std::error_code ec;
    fs::rename(from, to, ec);
    if (!ec || std::chrono::steady_clock::now() >= until) return ec;
    std::this_thread::sleep_for(rest);
  }
}

bool holds(const fs::path& file, std::span<const uint8_t> bytes) {
  std::error_code ec;
  if (fs::file_size(file, ec) != bytes.size() || ec) return false;
  std::ifstream in(file, std::ios::binary);
  return in && std::equal(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>(),
                          bytes.begin(), bytes.end(),
                          [](char a, uint8_t b) { return static_cast<uint8_t>(a) == b; });
}

}  // namespace

std::error_code put_file(const fs::path& to, std::span<const uint8_t> bytes,
                         const BytesTold& told) {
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
    for (size_t at = 0; at < bytes.size() && file;) {
      const std::span<const uint8_t> piece =
          bytes.subspan(at, std::min<size_t>(kToldEvery, bytes.size() - at));
      file.write(reinterpret_cast<const char*>(piece.data()), std::streamsize(piece.size()));
      at += piece.size();
      if (told && at < bytes.size()) told(at);
    }
    file.close();
    if (!file) {
      fs::remove(part, ignored);
      return std::make_error_code(std::errc::io_error);
    }
  }
  ec = move_over(part, to);
  if (!ec) return ec;
  fs::remove(part, ignored);
  // Another window wrote the same bytes first and has the file open.
  return holds(to, bytes) ? std::error_code() : ec;
}

std::error_code put_file(const fs::path& to, std::string_view text) {
  return put_file(to, std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
}

}  // namespace ge::classic::content
