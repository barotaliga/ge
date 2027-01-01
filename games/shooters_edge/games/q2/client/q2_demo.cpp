// Quake II's client recordings on the replay file version 2 (q2_demo.hpp): the walk over a
// recording's messages, the predictions, packing and unpacking a chunk. The fixture is in
// q2_demo_fixture.cpp.
//
// ge:summary Quake II's .dm2 face: the walk, the predictions, pack and unpack
// ge:keywords q2 dm2 walk predict residual entity-delta playerinfo
// ge:skill replay shooter
// ge:test tests/shooters_edge_q2_demo_test.cpp
#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"
#include "shooters_edge/games/q2/client/q2_demo_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q2_demo;

struct Q2Face {
  Mem mem;
  std::unique_ptr<Models> m;  // made by `restart`
  void restart() {
    mem = Mem{};
    m = std::make_unique<Models>();
  }
};

Q2Coder::Q2Coder() : face(std::make_unique<Q2Face>()) { face->restart(); }
Q2Coder::~Q2Coder() = default;
Q2Coder::Q2Coder(Q2Coder&&) noexcept = default;
Q2Coder& Q2Coder::operator=(Q2Coder&&) noexcept = default;

namespace detail::q2_demo {

// THE IOS. The walk asks each for a field's value: the packer reads it from the block and codes
// it (or, probing, only reads it), the unpacker decodes it and writes its bytes.

struct Src {
  std::span<const uint8_t> b;
  size_t at = 0;
  bool bad = false;
  uint32_t take(int n) {
    const auto un = static_cast<size_t>(n);
    if (at > b.size() || b.size() - at < un) {
      bad = true;
      at = b.size();
      return 0;
    }
    uint32_t v = 0;
    for (size_t i = 0; i < un; i++) v |= static_cast<uint32_t>(b[at + i]) << (8 * i);
    at += un;
    return v;
  }
};

struct PackIo {
  static constexpr bool kPack = true;
  Src s;
  gr::RangeWriter* w = nullptr;  // null: a probe that only reads
  bool ok() const { return !s.bad; }
  void fail() { s.bad = true; }
  bool at_end() const { return s.at >= s.b.size(); }
  // A field of `n` bytes in the block, coded against `pred`.
  uint32_t u(gr::IntModel& m, int n, uint32_t pred) {
    const uint32_t v = s.take(n);
    if (w != nullptr) gr::put_int(*w, m, wrap(v - pred, n));
    return v;
  }
  uint8_t b(gr::ByteModel& m, uint8_t ctx) {
    const auto v = static_cast<uint8_t>(s.take(1));
    if (w != nullptr) gr::put_byte(*w, m, ctx, v);
    return v;
  }
  // A value the walk already read (`v`), coded against `pred`.
  int32_t val(gr::IntModel& m, int32_t pred, int32_t v) {
    if (w != nullptr)
      gr::put_int(*w, m,
                  static_cast<int32_t>(static_cast<uint32_t>(v) - static_cast<uint32_t>(pred)));
    return v;
  }
  uint8_t bval(gr::ByteModel& m, uint8_t ctx, uint8_t v) {
    if (w != nullptr) gr::put_byte(*w, m, ctx, v);
    return v;
  }
  bool flag(gr::Prob& p, bool v) {
    if (w != nullptr) gr::put_bit(*w, p, v ? 1 : 0);
    return v;
  }
  void emit(int, uint32_t) {}
};

struct UnpackIo {
  static constexpr bool kPack = false;
  gr::RangeReader* r = nullptr;
  std::vector<uint8_t>* out = nullptr;
  bool bad = false;
  bool ok() const { return !bad && !r->bad && out->size() < (size_t{1} << 26); }
  void fail() { bad = true; }
  bool at_end() const { return false; }
  uint32_t take(int) { return 0; }
  void emit(int n, uint32_t v) {
    for (int i = 0; i < n; i++) out->push_back(static_cast<uint8_t>(v >> (8 * i)));
  }
  uint32_t u(gr::IntModel& m, int n, uint32_t pred) {
    const uint32_t v = (pred + static_cast<uint32_t>(gr::get_int(*r, m))) & mask_of(n);
    emit(n, v);
    return v;
  }
  uint8_t b(gr::ByteModel& m, uint8_t ctx) {
    const uint8_t v = gr::get_byte(*r, m, ctx);
    out->push_back(v);
    return v;
  }
  int32_t val(gr::IntModel& m, int32_t pred, int32_t) {
    return static_cast<int32_t>(static_cast<uint32_t>(pred) +
                                static_cast<uint32_t>(gr::get_int(*r, m)));
  }
  uint8_t bval(gr::ByteModel& m, uint8_t ctx, uint8_t) { return gr::get_byte(*r, m, ctx); }
  bool flag(gr::Prob& p, bool) { return gr::get_bit(*r, p) != 0; }
};

// A string through the text model, its ending 0 too.
template <class Io>
void str(Io& io, Models& m) {
  uint8_t prev = 0;
  for (int i = 0; i < 4096; i++) {
    const uint8_t c = io.b(m.text, prev);
    if (c == 0 || !io.ok()) return;
    prev = c;
  }
  io.fail();
}

template <class Io>
void pos(Io& io, Ints<3>& m, std::array<uint32_t, 3>& last) {
  for (int k = 0; k < 3; k++) last[k] = io.u(m[k], 2, last[k]);
}

// A temporary entity's payload by its kind (the kinds Quake II's player reads).
template <class Io>
void temp_entity(Io& io, Q2Face& f) {
  Models& m = *f.m;
  Mem& mem = f.mem;
  const uint8_t kind = io.b(m.temp, mem.temp);
  mem.temp = kind;
  auto p = [&] { pos(io, m.tpos, mem.tpos); };
  auto d = [&] { io.b(m.dir, kind); };
  auto by = [&] { io.b(m.tbyte, kind); };
  auto sh = [&] { mem.tshort = io.u(m.tshort, 2, mem.tshort); };
  switch (kind) {
    case 0:
    case 1:
    case 2:
    case 4:
    case 9:
    case 12:
    case 13:
    case 14:
    case 26:
    case 30:
    case 42:
    case 43:
    case 44:
    case 46:
    case 55:
      p();
      d();
      break;
    case 3:
    case 11:
    case 23:
    case 27:
    case 34:
    case 41:
      p();
      p();
      break;
    case 5:
    case 6:
    case 7:
    case 8:
    case 17:
    case 18:
    case 20:
    case 21:
    case 22:
    case 28:
    case 35:
    case 45:
    case 47:
    case 48:
    case 49:
    case 51:
    case 52:
    case 53:
    case 54:
      p();
      break;
    case 10:
    case 15:
    case 25:
    case 29:
      by();
      p();
      d();
      by();
      break;
    case 16:
    case 19:
    case 38:
    case 39:
      sh();
      p();
      p();
      break;
    case 24:
      sh();
      p();
      p();
      p();
      break;
    case 33:
      sh();
      sh();
      p();
      p();
      break;
    case 36:
      p();
      sh();
      break;
    case 37:
      p();
      p();
      by();
      break;
    case 40: {
      const uint32_t id = io.u(m.tshort, 2, 0xFFFFu);
      by();
      p();
      d();
      by();
      sh();
      if (id != 0xFFFFu) io.u(m.tlong, 4, 0);
      break;
    }
    case 50:
      sh();
      p();
      break;
    default:
      io.fail();  // a kind the player refuses (31, 32, past 55)
  }
}

// Bits `lo` and `hi` of `flags` pick a byte, a short or a long.
int size_of(uint32_t flags, uint32_t lo, uint32_t hi) {
  const bool l = (flags & lo) != 0, h = (flags & hi) != 0;
  return l && h ? 4 : h ? 2 : l ? 1 : 0;
}

// One entity delta: a baseline's, or an entry of a frame's list (`list`: the entry may be the
// list's end). Its number is coded before its flag bytes, so they are learned per entity. False at
// the list's end.
template <class Io>
bool entity(Io& io, Q2Face& f, bool list, uint32_t& prev) {
  Models& m = *f.m;
  Mem& mem = f.mem;
  uint32_t flags = 0, number = 0;
  if constexpr (Io::kPack) {
    flags = io.s.take(1);
    if ((flags & kMore1) != 0) flags |= io.s.take(1) << 8;
    if ((flags & kMore2) != 0) flags |= io.s.take(1) << 16;
    if ((flags & kMore3) != 0) flags |= io.s.take(1) << 24;
    number = io.s.take((flags & kNum16) != 0 ? 2 : 1);
  }
  const bool end = list && io.flag(m.list_end, number == 0);
  std::array<uint8_t, 4> fb{};
  auto flag_bytes = [&](const std::array<uint8_t, 4>& ctx, gr::ByteModel* models) {
    for (int k = 0; k < 4; k++) {
      if (k > 0 && (fb[static_cast<size_t>(k) - 1] & 0x80) == 0) break;
      fb[static_cast<size_t>(k)] =
          io.bval(models[k], ctx[static_cast<size_t>(k)], static_cast<uint8_t>(flags >> (8 * k)));
    }
    flags = static_cast<uint32_t>(fb[0]) | static_cast<uint32_t>(fb[1]) << 8 |
            static_cast<uint32_t>(fb[2]) << 16 | static_cast<uint32_t>(fb[3]) << 24;
  };
  auto emit_head = [&] {
    if constexpr (!Io::kPack) {
      io.emit(1, fb[0]);
      for (int k = 1; k < 4 && (fb[static_cast<size_t>(k) - 1] & 0x80) != 0; k++)
        io.emit(1, fb[static_cast<size_t>(k)]);
      io.emit((flags & kNum16) != 0 ? 2 : 1, number);
    }
  };
  if (end) {
    for (int k = 0; k < 4; k++) {
      if (k > 0 && (fb[static_cast<size_t>(k) - 1] & 0x80) == 0) break;
      fb[static_cast<size_t>(k)] =
          io.bval(m.end_flags, static_cast<uint8_t>(k), static_cast<uint8_t>(flags >> (8 * k)));
    }
    flags = static_cast<uint32_t>(fb[0]) | static_cast<uint32_t>(fb[1]) << 8 |
            static_cast<uint32_t>(fb[2]) << 16 | static_cast<uint32_t>(fb[3]) << 24;
    number = 0;
    emit_head();
    return false;
  }
  number =
      static_cast<uint32_t>(io.val(list ? m.number : m.base_number, static_cast<int32_t>(prev + 1),
                                   static_cast<int32_t>(number)));
  if (number == 0 || number >= static_cast<uint32_t>(kEntities)) {
    io.fail();
    return false;
  }
  prev = number;
  Ent& e = mem.ents[number];
  flag_bytes(e.fb, m.flag);
  if ((flags & kNum16) == 0 && number > 255) {
    io.fail();
    return false;
  }
  emit_head();
  e.fb = fb;
  if ((flags & kRemove) != 0) return true;  // nothing follows a removal
  if ((flags & kModel) != 0) e.model[0] = io.b(m.model, e.model[0]);
  if ((flags & kModel2) != 0) e.model[1] = io.b(m.model, e.model[1]);
  if ((flags & kModel3) != 0) e.model[2] = io.b(m.model, e.model[2]);
  if ((flags & kModel4) != 0) e.model[3] = io.b(m.model, e.model[3]);
  if ((flags & kFrame8) != 0) e.frame = io.u(m.frame, 1, e.frame + 1);
  if ((flags & kFrame16) != 0) e.frame = io.u(m.frame, 2, e.frame + 1);
  if (const int n = size_of(flags, kSkin8, kSkin16); n > 0) e.skin = io.u(m.efx, n, e.skin);
  if (const int n = size_of(flags, kFx8, kFx16); n > 0) e.fx = io.u(m.efx, n, e.fx);
  if (const int n = size_of(flags, kRfx8, kRfx16); n > 0) e.rfx = io.u(m.efx, n, e.rfx);
  const uint32_t axes[3] = {kOx, kOy, kOz};
  for (int k = 0; k < 3; k++) {
    if ((flags & axes[k]) == 0) continue;
    const uint32_t v = io.u(m.eo[k], 2, linear(e.o[k], e.po[k]));
    e.po[k] = e.o[k];
    e.o[k] = v;
  }
  const uint32_t angles[3] = {kA1, kA2, kA3};
  for (int k = 0; k < 3; k++)
    if ((flags & angles[k]) != 0) e.a[k] = io.b(m.ebyte, e.a[k]);
  if ((flags & kOld) != 0) {
    for (int k = 0; k < 3; k++) io.u(m.old[k], 2, e.po[k]);
  }
  if ((flags & kSnd) != 0) e.sound = io.b(m.ebyte, e.sound);
  if ((flags & kEvent) != 0) e.event = io.b(m.ebyte, e.event);
  if ((flags & kSolid) != 0) e.solid = io.u(m.solid, 2, e.solid);
  return true;
}

template <class Io>
void player(Io& io, Q2Face& f) {
  Models& m = *f.m;
  Pl& p = f.mem.pl;
  std::array<uint8_t, 2> fb{};
  for (int k = 0; k < 2; k++)
    fb[static_cast<size_t>(k)] = io.b(m.pflag, p.fb[static_cast<size_t>(k)]);
  p.fb[0] = fb[0];
  p.fb[1] = fb[1];
  const uint32_t flags = static_cast<uint32_t>(fb[0]) | static_cast<uint32_t>(fb[1]) << 8;
  if ((flags & kPmType) != 0) p.pm = io.b(m.pbyte, p.pm);
  if ((flags & kPOrigin) != 0)
    for (int k = 0; k < 3; k++) {
      const uint32_t v = io.u(m.po[k], 2, linear(p.o[k], p.po[k]));
      p.po[k] = p.o[k];
      p.o[k] = v;
    }
  if ((flags & kPVel) != 0)
    for (int k = 0; k < 3; k++) p.v[k] = io.u(m.pv[k], 2, p.v[k]);
  if ((flags & kPmTime) != 0) p.time = io.b(m.pbyte, p.time);
  if ((flags & kPmFlags) != 0) p.pmf = io.b(m.pbyte, p.pmf);
  if ((flags & kGrav) != 0) p.grav = io.u(m.grav, 2, p.grav);
  if ((flags & kDelta) != 0)
    for (int k = 0; k < 3; k++) p.d[k] = io.u(m.pd[k], 2, p.d[k]);
  if ((flags & kVOfs) != 0)
    for (auto& v : p.vo) v = io.b(m.pbyte, v);
  if ((flags & kVAng) != 0)
    for (int k = 0; k < 3; k++) {
      const uint32_t v = io.u(m.pa[k], 2, linear(p.a[k], p.pa[k]));
      p.pa[k] = p.a[k];
      p.a[k] = v;
    }
  if ((flags & kKick) != 0)
    for (auto& v : p.ka) v = io.b(m.pbyte, v);
  if ((flags & kGun) != 0) p.gun = io.b(m.pbyte, p.gun);
  if ((flags & kGunFrame) != 0) {
    p.gframe = static_cast<uint8_t>(io.u(m.gframe, 1, p.gframe + 1u));
    for (auto& v : p.go) v = io.b(m.pbyte, v);
    for (auto& v : p.ga) v = io.b(m.pbyte, v);
  }
  if ((flags & kBlend) != 0)
    for (auto& v : p.blend) v = io.b(m.pbyte, v);
  if ((flags & kFov) != 0) p.fov = io.b(m.pbyte, p.fov);
  if ((flags & kRdFlags) != 0) p.rd = io.b(m.pbyte, p.rd);
  uint32_t mask = 0;
  for (int k = 0; k < 4; k++) {
    p.mask[static_cast<size_t>(k)] = io.b(m.misc, p.mask[static_cast<size_t>(k)]);
    mask |= static_cast<uint32_t>(p.mask[static_cast<size_t>(k)]) << (8 * k);
  }
  for (int i = 0; i < 32; i++)
    if ((mask & (1u << i)) != 0)
      p.stats[static_cast<size_t>(i)] = io.u(m.stat, 2, p.stats[static_cast<size_t>(i)]);
}

template <class Io>
void frame(Io& io, Q2Face& f) {
  Models& m = *f.m;
  Mem& mem = f.mem;
  mem.sframe = io.u(m.sframe, 4, mem.sframe + 1);
  io.u(m.dframe, 4, mem.sframe - 1);
  mem.suppress = io.b(m.misc, mem.suppress);
  mem.arealen = io.b(m.misc, mem.arealen);
  for (int i = 0; i < mem.arealen; i++)
    mem.area[static_cast<size_t>(i) & 31] = io.b(m.area, mem.area[static_cast<size_t>(i) & 31]);
}

template <class Io>
void sound(Io& io, Q2Face& f) {
  Models& m = *f.m;
  Mem& mem = f.mem;
  const uint8_t flags = io.b(m.sflags, mem.sflags);
  mem.sflags = flags;
  mem.sidx = io.b(m.sidx, mem.sidx);
  if ((flags & 1) != 0) io.b(m.sbyte, 1);
  if ((flags & 2) != 0) io.b(m.sbyte, 2);
  if ((flags & 16) != 0) io.b(m.sbyte, 16);
  if ((flags & 8) != 0) mem.sent = io.u(m.sound_ent, 2, mem.sent);
  if ((flags & 4) != 0) {
    const uint32_t e = (mem.sent & 0xFFFFu) >> 3;
    std::array<uint32_t, 3> pred = mem.spos;
    if ((flags & 8) != 0 && e < static_cast<uint32_t>(kEntities)) pred = mem.ents[e].o;
    for (int k = 0; k < 3; k++) mem.spos[k] = io.u(m.spos[k], 2, pred[k]);
  }
}

// One block's messages. False when it does not walk whole (the packer keeps such a block as its
// bytes).
template <class Io>
bool walk(Io& io, Q2Face& f, size_t* messages) {
  Models& m = *f.m;
  Mem& mem = f.mem;
  uint8_t prev = 0;
  for (int count = 0; count < 2048; count++) {
    bool done = false;
    if constexpr (Io::kPack) done = io.at_end();
    if (io.flag(m.end[prev & 31u], done)) return io.ok();
    const uint8_t id = io.b(m.id, prev);
    prev = id;
    if (messages != nullptr) (*messages)++;
    switch (id) {
      case kMuzzle:
        mem.mz = io.u(m.ent16, 2, mem.mz);
        io.b(m.misc, 100);
        break;
      case kMuzzle2:
        mem.mz2 = io.u(m.ent16, 2, mem.mz2);
        io.b(m.misc, 101);
        break;
      case kTemp:
        temp_entity(io, f);
        break;
      case kLayout:
      case kStuff:
      case kCenter:
        str(io, m);
        break;
      case kInventory:
        for (auto& v : mem.inv) v = static_cast<int16_t>(io.u(m.inv, 2, static_cast<uint16_t>(v)));
        break;
      case kNop:
      case kDisconnect:
      case kReconnect:
        break;
      case kSound:
        sound(io, f);
        break;
      case kPrint:
        io.b(m.misc, 102);
        str(io, m);
        break;
      case kServerData:
        io.u(m.egeneric, 4, 34);
        io.u(m.egeneric, 4, 0);
        io.b(m.misc, 103);
        str(io, m);
        io.u(m.egeneric, 2, 0);
        str(io, m);
        break;
      case kConfig:
        mem.cs = io.u(m.cs, 2, mem.cs + 1);
        str(io, m);
        break;
      case kBaseline:
        entity(io, f, false, mem.base);
        break;
      case kPlayer:
        player(io, f);
        break;
      case kEntitiesMsg: {
        uint32_t last = 0;
        for (int n = 0; n < 2 * kEntities && io.ok(); n++)
          if (!entity(io, f, true, last)) break;
        break;
      }
      case kFrame:
        frame(io, f);
        break;
      default:
        io.fail();
    }
    if (!io.ok()) return false;
  }
  io.fail();
  return false;
}

}  // namespace detail::q2_demo

bool is_q2_recording(std::span<const uint8_t> bytes) {
  size_t at = 0;
  int blocks = 0;
  while (at + 4 <= bytes.size()) {
    const auto len = static_cast<int32_t>(
        static_cast<uint32_t>(bytes[at]) | static_cast<uint32_t>(bytes[at + 1]) << 8 |
        static_cast<uint32_t>(bytes[at + 2]) << 16 | static_cast<uint32_t>(bytes[at + 3]) << 24);
    at += 4;
    if (len == -1) return blocks > 0 && at == bytes.size();
    if (len <= 0 || len > kMostBlock || bytes.size() - at < static_cast<size_t>(len)) return false;
    if (blocks == 0 &&
        q2_server_data_at(bytes.subspan(at, static_cast<size_t>(len))) == kNoServerData)
      return false;
    at += static_cast<size_t>(len);
    blocks++;
  }
  return false;
}

std::vector<std::span<const uint8_t>> q2_blocks(std::span<const uint8_t> recording) {
  std::vector<std::span<const uint8_t>> out;
  size_t at = 0;
  while (at + 4 <= recording.size()) {
    const auto len = static_cast<int32_t>(static_cast<uint32_t>(recording[at]) |
                                          static_cast<uint32_t>(recording[at + 1]) << 8 |
                                          static_cast<uint32_t>(recording[at + 2]) << 16 |
                                          static_cast<uint32_t>(recording[at + 3]) << 24);
    at += 4;
    if (len <= 0 || recording.size() - at < static_cast<size_t>(len)) break;
    out.push_back(recording.subspan(at, static_cast<size_t>(len)));
    at += static_cast<size_t>(len);
  }
  return out;
}

void pack_q2_chunk(Q2Coder& c, const std::vector<std::span<const uint8_t>>& blocks, bool keyframe,
                   std::vector<uint8_t>& chunk, Q2PackReport* report) {
  Q2Face& f = *c.face;
  if (keyframe) f.restart();
  Models& m = *f.m;
  chunk.clear();
  gr::RangeWriter w;
  gr::rc_begin(w, chunk);
  gr::put_int(w, m.count, static_cast<int32_t>(blocks.size()));
  for (const std::span<const uint8_t> b : blocks) {
    // A probe first, on a copy of the predictions: does the block walk whole?
    Q2Face probe;
    probe.mem = f.mem;
    probe.m.swap(f.m);
    PackIo pi;
    pi.s.b = b;
    const bool whole = walk(pi, probe, nullptr) && pi.s.at == b.size();
    f.m.swap(probe.m);
    gr::put_bit(w, m.raw_block, whole ? 0 : 1);
    if (whole) {
      PackIo io;
      io.s.b = b;
      io.w = &w;
      walk(io, f, report != nullptr ? &report->messages : nullptr);
    } else {
      gr::put_int(w, m.rawlen, static_cast<int32_t>(b.size()));
      uint8_t prev = 0;
      for (const uint8_t x : b) {
        gr::put_byte(w, m.raw, prev, x);
        prev = x;
      }
    }
    if (report != nullptr) {
      report->blocks++;
      (whole ? report->walked : report->kept)++;
    }
  }
  gr::rc_end(w);
  if (report != nullptr) {
    report->chunks++;
    if (keyframe) report->keyframes++;
  }
}

bool unpack_q2_chunk(Q2Coder& c, std::span<const uint8_t> chunk, bool keyframe,
                     std::vector<uint8_t>& out, std::string& error) {
  Q2Face& f = *c.face;
  if (keyframe) f.restart();
  Models& m = *f.m;
  gr::RangeReader r;
  gr::rc_begin(r, chunk.data(), chunk.size());
  const int32_t count = gr::get_int(r, m.count);
  if (count < 0 || count > 10000) {
    error = "a Quake II chunk says it holds " + std::to_string(count) + " blocks: it is damaged";
    return false;
  }
  std::vector<uint8_t> block;
  for (int32_t i = 0; i < count; i++) {
    block.clear();
    if (gr::get_bit(r, m.raw_block) != 0) {
      const int32_t n = gr::get_int(r, m.rawlen);
      if (n <= 0 || n > 1 << 20) {
        error = "a Quake II chunk's kept block says it is " + std::to_string(n) + " bytes: damaged";
        return false;
      }
      uint8_t prev = 0;
      for (int32_t k = 0; k < n; k++) {
        prev = gr::get_byte(r, m.raw, prev);
        block.push_back(prev);
      }
    } else {
      UnpackIo io;
      io.r = &r;
      io.out = &block;
      if (!walk(io, f, nullptr)) {
        error = "a Quake II chunk's block " + std::to_string(i) + " did not decode: damaged";
        return false;
      }
    }
    if (r.bad) {
      error = "a Quake II chunk ended inside its block " + std::to_string(i) + ": it is cut short";
      return false;
    }
    const auto n = static_cast<uint32_t>(block.size());
    for (int k = 0; k < 4; k++) out.push_back(static_cast<uint8_t>(n >> (8 * k)));
    out.insert(out.end(), block.begin(), block.end());
  }
  return true;
}

}  // namespace shooters_edge::client
