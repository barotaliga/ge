// A whole file read into memory in one call. A stream iterator takes a file a byte at a time,
// which on a folder of pictures was a quarter of a map's load (docs/perf.md).
//
// ge:summary A whole file's bytes read in one call
// ge:keywords read_file whole file bytes load ifstream size
// ge:skill write-code
// ge:test tests/core_read_file_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <vector>

namespace ge::core {

// The bytes of the file at `path` in `out`; false, and `out` empty, where it cannot be opened or
// read to its end.
inline bool read_file(const std::filesystem::path& path, std::vector<uint8_t>& out) {
  out.clear();
  // Some systems open a folder as a file and give it no true size.
  std::error_code none;
  if (std::filesystem::is_directory(path, none)) return false;
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  in.seekg(0, std::ios::end);
  const std::streamoff size = in.tellg();
  in.clear();
  in.seekg(0, std::ios::beg);
  if (size > 0) {
    out.resize(static_cast<size_t>(size));
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size));
    out.resize(static_cast<size_t>(in.gcount()));
    if (in.gcount() == size) return true;
    out.clear();
    return false;
  }
  // No size to read by (a pipe, a file the system makes up as it is read): byte by byte to its end.
  in.clear();
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  if (!in.bad()) return true;
  out.clear();
  return false;
}

}  // namespace ge::core
