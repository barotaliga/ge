// Tags between frames, models hung on them, and the packed normal's table (tags.hpp).
//
// ge:summary The tag blend, the hang and the packed normal's sine table
// ge:keywords tag tag_between hung_on unpack_normal pack_normal sine-table md3 third-family
// ge:skill morph
// ge:test tests/morph_tags_test.cpp
#include "morph/tags.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::morph {

namespace {

constexpr int kTurn = 1024;  // the table's steps; a packed byte is four of them

// The sine of step `i`: 1023 steps span the whole turn, so the last step closes the circle.
const std::array<float, kTurn>& turn_sines() {
  static const std::array<float, kTurn> table = [] {
    std::array<float, kTurn> t{};
    for (int i = 0; i < kTurn; ++i) {
      const float degrees = float(i) * 360.0f / float(kTurn - 1);
      t[size_t(i)] = float(core::libm::sin(double(degrees) * 3.14159265358979323846 / 180.0));
    }
    return t;
  }();
  return table;
}

float sine_at(int step) { return turn_sines()[size_t(step & (kTurn - 1))]; }
float cosine_at(int step) { return sine_at(step + kTurn / 4); }

using Axes = std::array<std::array<float, 3>, 3>;

// One direction, given by its parts along a frame's three axes, in the space the frame's axes
// are written in.
std::array<float, 3> out_of(const std::array<float, 3>& parts, const Axes& frame) {
  std::array<float, 3> sum{};
  for (size_t k = 0; k < 3; ++k) sum[k] = parts[0] * frame[0][k] + parts[1] * frame[1][k];
  for (size_t k = 0; k < 3; ++k) sum[k] += parts[2] * frame[2][k];
  return sum;
}

// `a` turned by `b`: each of a's axes carried out of b's frame.
void turned(const Axes& a, const Axes& b, Axes& out) {
  std::transform(a.begin(), a.end(), out.begin(),
                 [&b](const std::array<float, 3>& axis) { return out_of(axis, b); });
}

// An axis brought to unit length by one over its length (left alone when it has none).
void to_unit(std::array<float, 3>& axis) {
  const float squares = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
  const auto length = float(std::sqrt(double(squares)));
  if (length == 0) return;
  const float shrink = 1 / length;
  for (float& v : axis) v *= shrink;
}

}  // namespace

void unpack_normal(uint16_t packed, float out[3]) {
  const int about = ((packed >> 8) & 0xff) * (kTurn / 256);
  const int tip = (packed & 0xff) * (kTurn / 256);
  out[0] = cosine_at(about) * sine_at(tip);
  out[1] = sine_at(about) * sine_at(tip);
  out[2] = cosine_at(tip);
}

uint16_t pack_normal(const float n[3]) {
  // The tip whose height is nearest, then the turn about the up axis that points nearest.
  int tip = 0, about = 0;
  for (int k = 1; k <= 128; ++k) {
    if (std::fabs(cosine_at(k * 4) - n[2]) < std::fabs(cosine_at(tip * 4) - n[2])) tip = k;
  }
  const auto along = [&](int k) { return cosine_at(k * 4) * n[0] + sine_at(k * 4) * n[1]; };
  for (int k = 1; k < 256; ++k) {
    if (along(k) > along(about)) about = k;
  }
  return uint16_t((about << 8) | tip);
}

int tag_index(const Model& m, std::string_view name) {
  const auto it = std::find(m.tag_names.begin(), m.tag_names.end(), name);
  return it == m.tag_names.end() ? -1 : int(it - m.tag_names.begin());
}

bool tag_between(const Model& m, std::string_view name, int from, int to, float part,
                 TagPose* out) {
  *out = TagPose{};
  const int tag = tag_index(m, name);
  if (tag < 0 || m.frames.empty()) return false;
  const int last = int(m.frames.size()) - 1;
  const Frame& first = m.frames[size_t(std::clamp(from, 0, last))];
  const Frame& second = m.frames[size_t(std::clamp(to, 0, last))];
  if (size_t(tag) >= first.tags.size() || size_t(tag) >= second.tags.size()) return false;
  const TagPose& a = first.tags[size_t(tag)];
  const TagPose& b = second.tags[size_t(tag)];
  const float rest = 1.0f - part;
  for (size_t k = 0; k < 3; ++k) {
    out->origin[k] = a.origin[k] * rest + b.origin[k] * part;
    for (size_t axis = 0; axis < 3; ++axis)
      out->axis[axis][k] = a.axis[axis][k] * rest + b.axis[axis][k] * part;
  }
  for (auto& axis : out->axis) to_unit(axis);
  return true;
}

TagPose hung_on(const TagPose& parent, const TagPose& tag) {
  TagPose child;
  child.origin = parent.origin;
  for (size_t i = 0; i < 3; ++i) {
    for (size_t k = 0; k < 3; ++k) child.origin[k] += parent.axis[i][k] * tag.origin[i];
  }
  turned(tag.axis, parent.axis, child.axis);
  return child;
}

TagPose hung_on(const TagPose& parent, const TagPose& tag, const TagPose& own) {
  TagPose child = hung_on(parent, tag);
  std::array<std::array<float, 3>, 3> first{};
  turned(own.axis, tag.axis, first);
  turned(first, parent.axis, child.axis);
  return child;
}

}  // namespace ge::morph
