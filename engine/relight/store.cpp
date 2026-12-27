// The field's bytes: a head (the mark, the version, the grid's constants, the body's length and
// checksum), then the parts in Field's order, each after its count. Little-endian.
//
// ge:summary Defines write_field and read_field, and the light and link-weight packing
// ge:keywords relight write_field read_field bytes varint checksum bounds-check pack_light
// ge:skill render
// ge:test tests/relight_store_test.cpp
#include "relight/store.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "save/xxh64.hpp"

namespace ge::relight {

namespace {

static_assert(std::endian::native == std::endian::little, "the parts are copied as they lie");

constexpr uint32_t kMark = 0x444c4647;  // "GFLD"
constexpr uint32_t kShape =
    kCells | kPoints << 5 | kRestPoints << 10 | kSlots << 15 | kPageLamps << 20;
constexpr size_t kHead = 32;

class Out {
 public:
  std::vector<uint8_t> bytes;

  template <class T>
  void one(const T& v) {
    run(&v, 1);
  }
  template <class T>
  void run(const T* v, size_t n) {
    const size_t at = bytes.size();
    bytes.resize(at + n * sizeof(T));
    if (n > 0) std::memcpy(&bytes[at], v, n * sizeof(T));
  }
  template <class T>
  void list(const std::vector<T>& v) {
    one<uint64_t>(v.size());
    run(v.data(), v.size());
  }
  void varint(uint32_t v) {
    for (; v >= 128; v >>= 7) bytes.push_back(static_cast<uint8_t>(v | 128));
    bytes.push_back(static_cast<uint8_t>(v));
  }
};

class In {
 public:
  explicit In(std::span<const uint8_t> bytes) : left_(bytes) {}
  bool ok = true;

  template <class T>
  void one(T& v) {
    run(&v, 1);
  }
  template <class T>
  void run(T* v, size_t n) {
    ok = ok && n <= left_.size() / sizeof(T);
    if (!ok || n == 0) return;
    std::memcpy(v, left_.data(), n * sizeof(T));
    left_ = left_.subspan(n * sizeof(T));
  }
  // A count of things at least `each` bytes long: one the bytes left cannot hold is refused before
  // any room is made for it.
  size_t count(size_t each) {
    uint64_t n = 0;
    one(n);
    ok = ok && n <= left_.size() / each;
    return ok ? static_cast<size_t>(n) : 0;
  }
  template <class T>
  void list(std::vector<T>& v) {
    v.resize(count(sizeof(T)));
    run(v.data(), v.size());
  }
  uint32_t varint() {
    uint32_t v = 0;
    for (unsigned shift = 0; shift < 35; shift += 7) {
      uint8_t b = 0;
      one(b);
      v |= static_cast<uint32_t>(b & 127) << shift;
      if (b < 128) return v;
    }
    ok = false;
    return 0;
  }
  bool done() const { return ok && left_.empty(); }

 private:
  std::span<const uint8_t> left_;
};

// A sheet's, a tile's and a node's parts, the same way in and out (T is const on the way out).
template <class Io, class T>
void sheet_parts(Io& io, T& s) {
  io.run(s.u, 3);
  io.run(s.v, 3);
  io.run(s.n, 3);
  io.one(s.d);
  io.one(s.tx);
  io.one(s.ty);
  io.one(s.w);
  io.one(s.h);
  io.one(s.first);
}
constexpr size_t kSheetBytes = 10 * 8 + 5 * 4;

template <class Io, class T>
void tile_parts(Io& io, T& t) {
  io.run(t.lamps, kSlots);
  io.one(t.partial);
  io.one(t.named);
  io.run(t.page, 2);
  io.run(t.node, 4);
  io.run(t.share, kSlots);
  io.run(t.albedo, 3);
  io.run(t.gain, 4);
  io.one(t.sheet);
  io.one(t.x);
  io.one(t.y);
  io.run(t.centre, 3);
  io.one(t.radius);
  io.run(t.used, 3);
}
constexpr size_t kTileBytes = kSlots * 2 + 2 + (2 + 4 + kSlots + 3 + 4 + 3 + 4 + 3) * 4;

template <class Io, class T>
void node_parts(Io& io, T& n) {
  io.run(n.p, 3);
  io.run(n.n, 3);
  io.one(n.count);
  io.run(n.light, 3);
}
constexpr size_t kNodeBytes = 10 * sizeof(float);

uint32_t zigzag(uint32_t from, uint32_t to) {
  const auto d = static_cast<int32_t>(to - from);
  return static_cast<uint32_t>(d) << 1 ^ static_cast<uint32_t>(d >> 31);
}
uint32_t unzigzag(uint32_t from, uint32_t z) { return from + (z >> 1 ^ (0u - (z & 1))); }

// Every number that names another part names one there is.
bool holds(const Field& f, const bake::Scene& scene) {
  const size_t tiles = f.tiles.size(), page = size_t{kPoints} * kPoints * kPageLamps,
               spots = tiles * kRestPoints * kRestPoints;
  if (f.tri_sheet.size() != scene.triangles() || f.pages.size() % page != 0 ||
      f.rest.size() != spots * 3 || f.lean.size() != spots * 4)
    return false;
  const auto within = [](uint32_t i, size_t n) { return i == kNone || i < n; };
  for (const uint32_t s : f.tri_sheet)
    if (!within(s, f.sheets.size())) return false;
  for (const uint32_t t : f.table)
    if (!within(t, tiles)) return false;
  for (const Sheet& s : f.sheets)
    if (uint64_t{s.w} * s.h > f.table.size() || s.first > f.table.size() - uint64_t{s.w} * s.h)
      return false;
  for (const Tile& t : f.tiles) {
    if (t.sheet >= f.sheets.size() || t.named > kSlots || t.partial > t.named) return false;
    for (const uint32_t p : t.page)
      if (!within(p, f.page_count())) return false;
    for (const uint32_t n : t.node)
      if (n >= f.nodes.size()) return false;
    for (int k = 0; k < t.named; k++)
      if (t.lamps[k] >= scene.lights.size()) return false;
  }
  for (const Link& l : f.links)
    if (l.tile >= f.senders() + f.through.size()) return false;
  const auto opens = [&](uint32_t gate) {
    for (const uint32_t d : {gate & 0xffffu, gate >> 16})
      if (d != kNoDoor && d >= f.doors.size()) return false;
    return true;
  };
  for (const Through& t : f.through)
    if (!within(t.tile, f.senders()) || !opens(t.gate)) return false;
  for (const DoorLamp& d : f.door_lamps)
    if (d.tile >= tiles || d.lamp >= scene.lights.size() || !opens(d.gate)) return false;
  for (const Glow& g : f.glows)
    if (g.material >= scene.materials.size()) return false;
  return true;
}

}  // namespace

uint32_t pack_light(const float c[3]) {
  const float most = std::clamp(std::max({c[0], c[1], c[2]}), 0.0f, 65408.0f);
  if (most < 1e-8f) return 0;
  int e = 0;
  static_cast<void>(std::frexp(most, &e));  // only the exponent; MSVC's frexp is [[nodiscard]]
  e = std::max(e, -15);
  float scale = std::ldexp(1.0f, 9 - e);
  if (most * scale + 0.5f >= 512.0f) {
    e++;
    scale *= 0.5f;
  }
  uint32_t out = static_cast<uint32_t>(e + 15) << 27;
  for (int k = 0; k < 3; k++)
    out |= std::min(static_cast<uint32_t>(std::lround(std::max(c[k], 0.0f) * scale)), 511u)
           << (9 * k);
  return out;
}

void unpack_light(uint32_t packed, float c[3]) {
  const float step = std::ldexp(1.0f, static_cast<int>(packed >> 27) - 24);
  for (int k = 0; k < 3; k++) c[k] = static_cast<float>(packed >> (9 * k) & 511) * step;
}

uint32_t pack_link_weight(float weight) {
  return static_cast<uint32_t>(std::lround(std::min(weight * 2, 1.0f) * 1023));
}
float unpack_link_weight(uint32_t packed) { return static_cast<float>(packed) / 2046.0f; }

std::vector<uint8_t> write_field(const Field& field) {
  Out o;
  o.bytes.resize(kHead);
  o.one(field.spacing);
  o.one<uint64_t>(field.sheets.size());
  for (const Sheet& s : field.sheets) sheet_parts(o, s);
  o.list(field.tri_sheet);
  o.list(field.table);
  o.one<uint64_t>(field.tiles.size());
  for (const Tile& t : field.tiles) tile_parts(o, t);
  o.list(field.pages);
  o.one<uint64_t>(field.rest.size() / 3);
  for (size_t i = 0; i + 2 < field.rest.size(); i += 3) o.one(pack_light(&field.rest[i]));
  o.list(field.lean);
  o.one<uint64_t>(field.nodes.size());
  for (const Node& n : field.nodes) node_parts(o, n);
  // A node's links in order, each tile as its step from the one before.
  o.one<uint64_t>(field.links.size());
  uint32_t last = 0;
  for (const Link& l : field.links) {
    o.varint(zigzag(last, l.tile));
    o.one(static_cast<uint16_t>(pack_link_weight(l.weight)));
    last = l.tile;
  }
  o.list(field.glows);
  o.one<uint8_t>(field.dome ? 1 : 0);
  if (field.dome) o.one(*field.dome);
  o.list(field.doors);
  o.list(field.through);
  o.list(field.door_lamps);
  o.one<uint8_t>(field.sent_held ? 1 : 0);
  o.list(field.fixtures);
  o.one<uint64_t>(field.learnt.lamps.size());
  for (const LearntLamp& l : field.learnt.lamps) {
    for (const double x : l.colour) o.one(static_cast<float>(x));
    o.one(static_cast<float>(l.core));
    o.one(static_cast<float>(l.reach));
  }
  for (const double x : field.learnt.sky) o.one(static_cast<float>(x));
  const uint64_t length = o.bytes.size() - kHead,
                 sum = save::xxh64(o.bytes.data() + kHead, o.bytes.size() - kHead);
  const uint32_t head[4] = {kMark, kFieldVersion, kShape, 0};
  std::memcpy(o.bytes.data(), head, sizeof head);
  std::memcpy(o.bytes.data() + 16, &length, 8);
  std::memcpy(o.bytes.data() + 24, &sum, 8);
  return std::move(o.bytes);
}

bool read_field(std::span<const uint8_t> bytes, const bake::Scene& scene, Field& field,
                std::string& why) {
  field = {};
  const auto refuse = [&](const std::string& what) {
    field = {};
    why = "a kept light field was refused: " + what +
          "; next: delete it and build_field again (docs/rendering.md, The living light)";
    return false;
  };
  uint32_t head[4] = {};
  uint64_t length = 0, sum = 0;
  if (bytes.size() < kHead) return refuse(std::to_string(bytes.size()) + " bytes hold no head");
  std::memcpy(head, bytes.data(), sizeof head);
  std::memcpy(&length, bytes.data() + 16, 8);
  std::memcpy(&sum, bytes.data() + 24, 8);
  if (head[0] != kMark) return refuse("these bytes are not a light field");
  if (head[1] != kFieldVersion || head[2] != kShape)
    return refuse("it is version " + std::to_string(head[1]) + ", this build reads version " +
                  std::to_string(kFieldVersion));
  const std::span<const uint8_t> body = bytes.subspan(kHead);
  if (body.size() != length)
    return refuse("it is " + std::to_string(body.size()) + " bytes long where its head says " +
                  std::to_string(length));
  if (save::xxh64(body.data(), body.size()) != sum) return refuse("its checksum does not match");

  In in(body);
  in.one(field.spacing);
  field.sheets.resize(in.count(kSheetBytes));
  for (Sheet& s : field.sheets) sheet_parts(in, s);
  in.list(field.tri_sheet);
  in.list(field.table);
  field.tiles.resize(in.count(kTileBytes));
  for (Tile& t : field.tiles) tile_parts(in, t);
  in.list(field.pages);
  field.rest.resize(in.count(4) * 3);
  for (size_t i = 0; i + 2 < field.rest.size() && in.ok; i += 3) {
    uint32_t packed = 0;
    in.one(packed);
    unpack_light(packed, &field.rest[i]);
  }
  in.list(field.lean);
  field.nodes.resize(in.count(kNodeBytes));
  uint64_t first = 0;
  for (Node& n : field.nodes) {
    node_parts(in, n);
    n.first = static_cast<uint32_t>(first);
    first += n.count;
  }
  field.links.resize(in.count(3));
  uint32_t last = 0;
  for (size_t i = 0; i < field.links.size() && in.ok; i++) {
    uint16_t weight = 0;
    last = unzigzag(last, in.varint());
    in.one(weight);
    field.links[i] = {last, unpack_link_weight(weight)};
  }
  in.list(field.glows);
  uint8_t domed = 0;
  in.one(domed);
  if (domed != 0) in.one(field.dome.emplace());
  const auto number = [&](double& x) {
    float f = 0;
    in.one(f);
    x = f;
  };
  in.list(field.doors);
  in.list(field.through);
  in.list(field.door_lamps);
  uint8_t held = 0;
  in.one(held);
  field.sent_held = held != 0;
  in.list(field.fixtures);
  field.learnt.lamps.resize(in.count(20));
  for (LearntLamp& l : field.learnt.lamps) {
    for (double& x : l.colour) number(x);
    number(l.core);
    number(l.reach);
  }
  for (double& x : field.learnt.sky) number(x);
  if (!in.done() || first != field.links.size() || !holds(field, scene) ||
      field.fixtures.size() != scene.lights.size() ||
      (!field.learnt.lamps.empty() && field.learnt.lamps.size() != scene.lights.size()))
    return refuse("its parts do not fit together or are not this scene's (" +
                  std::to_string(scene.triangles()) + " triangles, " +
                  std::to_string(scene.lights.size()) + " lamps)");
  return true;
}

}  // namespace ge::relight
