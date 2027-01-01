// THE READER UNDER `.qwz` (qwz.hpp): one arithmetic-coded number the length of the file, taken
// apart symbol by symbol. Each symbol is read against a list of BOUNDS, where each symbol's share
// of 2^32 ends (qizmo_files.hpp); which list is the caller's to know, and nothing learns as it
// goes.
//
// A file's last symbols may need a byte or two past its end, which read as zeros; `overrun()` says
// when more than that was asked for, so the file is cut short or is not what it says.
//
// ge:summary The arithmetic decoder of .qwz recordings: a symbol off fixed bounds, and its overrun
// ge:keywords qwz range-coder arithmetic-coding static-model symbol bounds
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_qwz_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace shooters_edge::net::qwz {

class SymbolReader {
 public:
  explicit SymbolReader(std::span<const uint8_t> file) : file_(file) {
    for (int i = 0; i < 4; i++) shift();
    low_ = 0;
    high_ = 0xffffffffu;
  }

  uint32_t symbol(std::span<const uint32_t> bounds) {
    while (high_ - low_ < (1u << 24)) shift();
    const uint64_t width = high_ - low_;
    const uint64_t point = (uint64_t{code_ - low_} << 32 | 0xffffffffu) / width;
    const auto past = std::ranges::upper_bound(bounds, static_cast<uint32_t>(point));
    const size_t s = std::min<size_t>(past - bounds.begin(), bounds.size() - 1);
    const uint32_t from = low_;
    high_ = from + static_cast<uint32_t>(bounds[s] * width >> 32) - 1;
    if (s > 0) low_ = from + static_cast<uint32_t>(bounds[s - 1] * width >> 32);
    return static_cast<uint32_t>(s);
  }

  // Whether more was read than the file's own ending asks for.
  bool overrun() const { return at_ > file_.size() + 4; }
  size_t at() const { return at_; }

 private:
  void shift() {
    low_ <<= 8;
    high_ = high_ << 8 | 0xff;
    code_ = code_ << 8 | (at_ < file_.size() ? file_[at_] : 0u);
    at_++;
  }

  std::span<const uint8_t> file_;
  size_t at_ = 0;
  uint32_t low_ = 0, high_ = 0xffffffffu, code_ = 0;
};

}  // namespace shooters_edge::net::qwz
