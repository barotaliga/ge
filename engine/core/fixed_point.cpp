// Fixed-point numbers as text, in integers only: a step is 152587890625 / 10^16 exactly, so every
// fraction prints in at most 16 places, and no locale or floating-point parser has a say.
//
// ge:summary Fixed-point numbers printed and read as decimals without loss
// ge:keywords fixed fixed-point to_string read_fixed decimal text parse lossless
// ge:skill determinism
// ge:test tests/core_fixed_point_test.cpp
#include "core/fixed_point.hpp"

namespace ge::core {

namespace {
constexpr int kPlaces = 16;
constexpr uint64_t kStep = 152587890625ull;  // 10^16 / 2^16
}  // namespace

std::string to_string(Fixed a) {
  const int64_t wide = a.raw;
  const uint64_t size = static_cast<uint64_t>(wide < 0 ? -wide : wide);
  std::string out = wide < 0 ? "-" : "";
  out += std::to_string(size >> kFixedBits);
  const uint64_t fraction = (size & 0xffffu) * kStep;
  if (fraction == 0) return out;
  const std::string digits = std::to_string(fraction);
  out += '.';
  out.append(static_cast<size_t>(kPlaces) - digits.size(), '0');
  out += digits;
  out.erase(out.find_last_not_of('0') + 1);
  return out;
}

bool read_fixed(std::string_view text, Fixed& out) {
  const bool negative = !text.empty() && text.front() == '-';
  if (negative) text.remove_prefix(1);
  uint64_t whole = 0, fraction = 0;
  int places = 0;
  bool point = false, any = false;
  for (const char c : text) {
    if (c == '.' && !point) {
      point = true;
      continue;
    }
    if (c < '0' || c > '9') return false;
    any = true;
    const uint64_t digit = static_cast<uint64_t>(c - '0');
    if (!point) {
      whole = whole * 10 + digit;
      if (whole > 32768) return false;
    } else if (places < kPlaces) {
      fraction = fraction * 10 + digit;
      places++;
    }
  }
  if (!any) return false;
  for (; places < kPlaces; places++) fraction *= 10;
  const uint64_t size = (whole << kFixedBits) + (fraction + kStep / 2) / kStep;
  if (size > (negative ? 0x80000000ull : 0x7fffffffull)) return false;
  const int64_t steps = static_cast<int64_t>(size);
  out = fixed_fit(negative ? -steps : steps, Over::wrap);
  return true;
}

}  // namespace ge::core
