// engine/save/fields.hpp: fields there and back at their ends, a seal broken, lengths that lie.
//
// ge:summary Test: fields as bytes: the ends of every kind, the seal, lengths past the end
// ge:keywords test fields varint checksum damaged
// ge:skill testing save
#include "save/fields.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "check.hpp"

namespace {

using namespace ge::save;

TEST(every_kind_there_and_back) {
  enum class Kind : uint8_t { a, b };
  FieldOut out;
  field(out, std::numeric_limits<uint64_t>::max());
  field(out, std::numeric_limits<int64_t>::min());
  field(out, -1);
  field(out, Kind::b);
  field(out, true);
  field(out, std::string("a\0b", 3));
  FieldIn in{out.bytes};
  uint64_t most = 0;
  int64_t least = 0;
  int minus = 0;
  Kind kind = Kind::a;
  bool yes = false;
  std::string text;
  field(in, most);
  field(in, least);
  field(in, minus);
  field(in, kind);
  field(in, yes);
  field(in, text);
  CHECK(in.good && in.at == out.bytes.size());
  CHECK(most == std::numeric_limits<uint64_t>::max());
  CHECK(least == std::numeric_limits<int64_t>::min());
  CHECK(minus == -1 && kind == Kind::b && yes && text.size() == 3);
}

TEST(damage_is_seen) {
  FieldOut out;
  out.text("hello");
  out.seal();
  std::span<const uint8_t> body;
  CHECK(sealed_body(out.bytes, body) && body.size() == 6);
  out.bytes[2] ^= 1;
  CHECK(!sealed_body(out.bytes, body));
  CHECK(!sealed_body(std::vector<uint8_t>(3), body));
}

TEST(a_length_that_lies_reads_nothing) {
  const std::vector<uint8_t> bytes = {0xff, 0xff, 0xff, 0x7f, 'a'};
  FieldIn text{bytes}, list{bytes};
  CHECK(text.text().empty() && !text.good);
  std::vector<int> v;
  many(list, v);
  CHECK(v.empty() && !list.good);
}

}  // namespace
