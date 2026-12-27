// AMF0 values (amf0.hpp).
//
// ge:summary AMF0's markers and big-endian values, written and read
// ge:keywords amf0 rtmp big-endian marker object-end depth-limit
// ge:skill replay net
// ge:test tests/broadcast_rtmp_test.cpp
#include "broadcast/amf0.hpp"

#include <algorithm>
#include <bit>

namespace ge::broadcast {

namespace {

enum Marker : uint8_t {
  kNumberMark = 0,
  kBoolMark = 1,
  kStringMark = 2,
  kObjectMark = 3,
  kNullMark = 5,
  kUndefinedMark = 6,
  kEcmaMark = 8,
  kEndMark = 9,
  kArrayMark = 10,
  kLongStringMark = 12,
};
constexpr int kDeepest = 8;

void big(std::vector<uint8_t>& out, uint64_t v, int bytes) {
  for (int i = bytes - 1; i >= 0; i--) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

void name(std::vector<uint8_t>& out, std::string_view s) {
  s = s.substr(0, 0xFFFF);
  big(out, s.size(), 2);
  out.insert(out.end(), s.begin(), s.end());
}

bool read_big(std::span<const uint8_t> in, size_t& at, int bytes, uint64_t& v) {
  if (in.size() - at < static_cast<size_t>(bytes)) return false;
  v = 0;
  for (int i = 0; i < bytes; i++) v = v << 8 | in[at++];
  return true;
}

bool read_text(std::span<const uint8_t> in, size_t& at, int length_bytes, std::string& s) {
  uint64_t n = 0;
  if (!read_big(in, at, length_bytes, n) || in.size() - at < n) return false;
  s.assign(reinterpret_cast<const char*>(in.data() + at), static_cast<size_t>(n));
  at += static_cast<size_t>(n);
  return true;
}

bool read(std::span<const uint8_t> in, size_t& at, Amf& out, int depth);

bool read_fields(std::span<const uint8_t> in, size_t& at, Amf& out, int depth) {
  for (;;) {
    std::string key;
    if (!read_text(in, at, 2, key)) return false;
    if (key.empty() && at < in.size() && in[at] == kEndMark) {
      at++;
      return true;
    }
    Amf value;
    if (!read(in, at, value, depth + 1)) return false;
    out.add(std::move(key), std::move(value));
  }
}

bool read(std::span<const uint8_t> in, size_t& at, Amf& out, int depth) {
  out = {};
  if (at >= in.size() || depth > kDeepest) return false;
  uint64_t v = 0;
  switch (in[at++]) {
    case kNumberMark:
      out.kind = Amf::Kind::kNumber;
      if (!read_big(in, at, 8, v)) return false;
      out.number = std::bit_cast<double>(v);
      return true;
    case kBoolMark:
      out.kind = Amf::Kind::kBool;
      if (!read_big(in, at, 1, v)) return false;
      out.yes = v != 0;
      return true;
    case kStringMark:
      out.kind = Amf::Kind::kString;
      return read_text(in, at, 2, out.text);
    case kLongStringMark:
      out.kind = Amf::Kind::kString;
      return read_text(in, at, 4, out.text);
    case kNullMark:
    case kUndefinedMark:
      return true;
    case kObjectMark:
      out.kind = Amf::Kind::kObject;
      return read_fields(in, at, out, depth);
    case kEcmaMark:
      out.kind = Amf::Kind::kEcmaArray;
      // The count is a hint; the end marker ends it.
      return read_big(in, at, 4, v) && read_fields(in, at, out, depth);
    case kArrayMark:
      out.kind = Amf::Kind::kArray;
      if (!read_big(in, at, 4, v) || v > in.size() - at) return false;
      out.items.resize(static_cast<size_t>(v));
      return std::all_of(out.items.begin(), out.items.end(),
                         [&](Amf& item) { return read(in, at, item, depth + 1); });
    default:
      return false;
  }
}

}  // namespace

Amf Amf::of(double v) {
  Amf a;
  a.kind = Kind::kNumber;
  a.number = v;
  return a;
}
Amf Amf::of(bool v) {
  Amf a;
  a.kind = Kind::kBool;
  a.yes = v;
  return a;
}
Amf Amf::of(std::string_view v) {
  Amf a;
  a.kind = Kind::kString;
  a.text = std::string(v);
  return a;
}
Amf Amf::object(std::vector<std::pair<std::string, Amf>> fields) {
  Amf a;
  a.kind = Kind::kObject;
  for (auto& [key, value] : fields) a.add(std::move(key), std::move(value));
  return a;
}
Amf Amf::ecma(std::vector<std::pair<std::string, Amf>> fields) {
  Amf a = object(std::move(fields));
  a.kind = Kind::kEcmaArray;
  return a;
}
Amf Amf::array(std::vector<Amf> items) {
  Amf a;
  a.kind = Kind::kArray;
  a.items = std::move(items);
  return a;
}

void Amf::add(std::string key, Amf value) {
  names.push_back(std::move(key));
  items.push_back(std::move(value));
}

const Amf* Amf::find(std::string_view field) const {
  for (size_t i = 0; i < names.size(); i++) {
    if (names[i] == field) return &items[i];
  }
  return nullptr;
}

std::string_view Amf::words(std::string_view field) const {
  const Amf* v = find(field);
  return v && v->kind == Kind::kString ? std::string_view(v->text) : std::string_view();
}

void amf_write(std::vector<uint8_t>& out, const Amf& v) {
  switch (v.kind) {
    case Amf::Kind::kNumber:
      out.push_back(kNumberMark);
      big(out, std::bit_cast<uint64_t>(v.number), 8);
      break;
    case Amf::Kind::kBool:
      out.push_back(kBoolMark);
      out.push_back(v.yes ? 1 : 0);
      break;
    case Amf::Kind::kString:
      if (v.text.size() > 0xFFFF) {
        out.push_back(kLongStringMark);
        big(out, v.text.size(), 4);
        out.insert(out.end(), v.text.begin(), v.text.end());
      } else {
        out.push_back(kStringMark);
        name(out, v.text);
      }
      break;
    case Amf::Kind::kNull:
      out.push_back(kNullMark);
      break;
    case Amf::Kind::kObject:
    case Amf::Kind::kEcmaArray:
      out.push_back(v.kind == Amf::Kind::kObject ? kObjectMark : kEcmaMark);
      if (v.kind == Amf::Kind::kEcmaArray) big(out, v.names.size(), 4);
      for (size_t i = 0; i < v.names.size(); i++) {
        name(out, v.names[i]);
        amf_write(out, v.items[i]);
      }
      name(out, "");
      out.push_back(kEndMark);
      break;
    case Amf::Kind::kArray:
      out.push_back(kArrayMark);
      big(out, v.items.size(), 4);
      for (const Amf& i : v.items) amf_write(out, i);
      break;
  }
}

bool amf_read(std::span<const uint8_t> in, size_t& at, Amf& out) { return read(in, at, out, 0); }

bool amf_read_all(std::span<const uint8_t> in, std::vector<Amf>& out) {
  out.clear();
  for (size_t at = 0; at < in.size();) {
    Amf v;
    if (!amf_read(in, at, v)) return false;
    out.push_back(std::move(v));
  }
  return true;
}

}  // namespace ge::broadcast
