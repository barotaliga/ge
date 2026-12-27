// AMF0, THE VALUES RTMP'S COMMANDS ARE MADE OF (Adobe's Action Message Format 0): numbers,
// booleans, strings, null, objects, the "ECMA array" metadata comes in and the strict array of the
// codecs a client offers. A writer that appends to bytes and a reader that gives one value at a
// time as a small tree, refusing what is cut short or nested past any command's depth.
//
// ge:summary AMF0 values written and read: numbers, strings, objects, arrays
// ge:keywords amf0 amf rtmp command object ecma-array strict-array metadata wire
// ge:skill replay net
// ge:test tests/broadcast_rtmp_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ge::broadcast {

struct Amf {
  enum class Kind : uint8_t { kNumber, kBool, kString, kNull, kObject, kEcmaArray, kArray };
  Kind kind = Kind::kNull;
  double number = 0;
  bool yes = false;
  std::string text;
  std::vector<std::string> names;  // an object's or an ECMA array's keys, one for each item
  std::vector<Amf> items;          // their values, or a strict array's

  static Amf of(double v);
  static Amf of(bool v);
  static Amf of(std::string_view v);
  static Amf of(const char* v) { return of(std::string_view(v)); }
  static Amf null() { return {}; }
  static Amf object(std::vector<std::pair<std::string, Amf>> fields);
  static Amf ecma(std::vector<std::pair<std::string, Amf>> fields);
  static Amf array(std::vector<Amf> items);

  // One field more, of an object or an ECMA array.
  void add(std::string name, Amf value);
  // A field's value; null when there is none.
  const Amf* find(std::string_view name) const;
  // A text field, or "".
  std::string_view words(std::string_view name) const;
};

void amf_write(std::vector<uint8_t>& out, const Amf& v);
// The value at `at`, which moves past it; false when the bytes hold none.
bool amf_read(std::span<const uint8_t> in, size_t& at, Amf& out);
// Every value to the end; false when one does not read.
bool amf_read_all(std::span<const uint8_t> in, std::vector<Amf>& out);

}  // namespace ge::broadcast
