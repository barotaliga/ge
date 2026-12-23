// The whole file asked of the system in one read. A C++ stream is not used: one of the standard
// libraries in use fills a stream's read 4 KB at a time whatever its size, half the speed of this.
//
// ge:summary A whole file's bytes read in one call, past the standard library's buffers
// ge:keywords read_file whole file bytes load fread unbuffered pipe
// ge:skill write-code
// ge:test tests/core_read_file_test.cpp
#include "core/read_file.hpp"

#include <cstdio>
#include <limits>
#include <memory>
#include <system_error>

namespace ge::core {

namespace {

struct Close {
  void operator()(std::FILE* f) const { std::fclose(f); }
};
using File = std::unique_ptr<std::FILE, Close>;

File open_unbuffered(const std::filesystem::path& path) {
#ifdef _WIN32
  std::FILE* f = nullptr;
  if (_wfopen_s(&f, path.c_str(), L"rb") != 0) f = nullptr;
#else
  std::FILE* f = std::fopen(path.c_str(), "rb");
#endif
  if (f != nullptr) std::setvbuf(f, nullptr, _IONBF, 0);
  return File(f);
}

}  // namespace

bool read_file(const std::filesystem::path& path, std::vector<uint8_t>& out) {
  out.clear();
  // Some systems open a folder as a file.
  std::error_code none;
  if (std::filesystem::is_directory(path, none)) return false;
  const File in = open_unbuffered(path);
  if (!in) return false;
  const std::uintmax_t size = std::filesystem::file_size(path, none);
  if (!none && size > 0) {
    if (size > std::uintmax_t{(std::numeric_limits<std::ptrdiff_t>::max)()}) return false;
    out.resize(static_cast<size_t>(size));
    if (std::fread(out.data(), 1, out.size(), in.get()) == out.size()) return true;
    out.clear();
    return false;
  }
  // No size to read by (a pipe, a file the system makes up as it is read): a block at a time.
  constexpr size_t kBlock = size_t{1} << 16;
  for (size_t have = 0;;) {
    out.resize(have + kBlock);
    const size_t got = std::fread(out.data() + have, 1, kBlock, in.get());
    out.resize(have += got);
    if (got < kBlock) break;
  }
  if (std::ferror(in.get()) == 0) return true;
  out.clear();
  return false;
}

}  // namespace ge::core
