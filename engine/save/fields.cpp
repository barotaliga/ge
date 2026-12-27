// The checksum after a run of fields: eight bytes, little-endian.
//
// ge:summary Fields sealed with a checksum and held to it
// ge:keywords fields seal checksum xxh64
// ge:skill save
// ge:test tests/save_fields_test.cpp
#include "save/fields.hpp"

#include "save/xxh64.hpp"

namespace ge::save {

namespace {
constexpr size_t kSum = 8;
}

void FieldOut::seal() {
  uint64_t sum = xxh64(bytes.data(), bytes.size());
  for (size_t i = 0; i < kSum; i++, sum >>= 8) bytes.push_back(static_cast<uint8_t>(sum));
}

bool sealed_body(std::span<const uint8_t> bytes, std::span<const uint8_t>& body) {
  if (bytes.size() < kSum) return false;
  body = bytes.first(bytes.size() - kSum);
  uint64_t sum = 0;
  for (size_t i = 0; i < kSum; i++) sum |= uint64_t{bytes[body.size() + i]} << (8 * i);
  return sum == xxh64(body.data(), body.size());
}

}  // namespace ge::save
