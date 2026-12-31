// The replay v2 face's walk: every message of a record's body, field by field, written once over
// the three IOs (demo_v2_io.hpp), with the predictions each field is coded against.
//
// ge:summary The replay v2 face's walk: each message's fields over probe, packer and unpacker, with
// ge:summary the predictions
// ge:keywords replay-v2 face field-codec multiview walk message entity player delta sound
// ge:keywords temp-entity predict
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_v2_test.cpp
#include "shooters_edge/client/demos/demo_v2_io.hpp"

namespace shooters_edge::client::detail::demo_v2 {

// THE WALK.

template <class IO>
size_t text(IO& io, Face& f) {
  const double t0 = io.mark();
  const size_t n = io.string(f);
  io.part(DemoPart::text, t0);
  return n;
}

// A coordinate (a point's, or an origin when `origin`): eighths of a unit either way.
template <class IO>
int32_t coord(IO& io, Face& f, const Shape& sh, gr::IntModel& m, int32_t pred, bool origin) {
  if (origin ? sh.float_origins() : sh.float_coords()) return io.fcoord(m, f.m->float_raw, pred);
  return wrap(io.num(m, 2, static_cast<uint32_t>(pred)), 2);
}

template <class IO>
uint32_t angle(IO& io, const Shape& sh, gr::IntModel& m, uint32_t pred) {
  return io.num(m, sh.float_coords() ? 2 : 1, pred);
}

template <class IO>
void point(IO& io, Face& f, const Shape& sh, const std::array<int32_t, 3>& pred) {
  for (size_t i = 0; i < 3; i++) {
    const int32_t v = coord(io, f, sh, f.m->point[i], pred[i], false);
    if constexpr (IO::kLive) f.point[i] = v;
  }
}

// An entity delta's flags after its word, the number with its high bits.
template <class IO>
uint32_t delta_flags(IO& io, Face& f, const Shape& sh, uint32_t word, uint32_t& n) {
  Models& m = *f.m;
  const uint32_t n9 = word & 511u;
  uint32_t bits = word & ~511u;
  Ent& memo = f.ents[n9];
  if ((bits & kMoreBits) != 0) {
    bits |= io.byte(m.ent_more, memo.more);
    if constexpr (IO::kLive) memo.more = static_cast<uint8_t>(bits);
  }
  if (sh.fte != 0 && (bits & kEvenMore) != 0) bits |= io.byte(m.ent_byte, 0) << 16;
  if (sh.fte != 0 && (bits & kYetMore) != 0) bits |= io.byte(m.ent_byte, 1) << 24;
  if constexpr (IO::kLive) memo.hi = static_cast<uint8_t>(word >> 9);
  n = n9 + ((bits & kPlus512) != 0 ? 512u : 0u) + ((bits & kPlus1024) != 0 ? 1024u : 0u);
  return bits;
}

template <class IO>
void delta_fields(IO& io, Face& f, const Shape& sh, uint32_t bits, Ent& e) {
  Models& m = *f.m;
  double t0 = io.mark();
  if ((bits & kModel) != 0) {
    const uint32_t v = io.num(m.ent_model, (bits & kModelDbl) != 0 ? 2 : 1, e.model);
    if constexpr (IO::kLive) e.model = v;
  } else if ((bits & kModelDbl) != 0) {
    io.byte(m.ent_byte, 2);
  }
  if ((bits & kFrame) != 0) {
    const uint32_t v = io.num(m.ent_frame, 1, e.frame);
    if constexpr (IO::kLive) e.frame = v;
  }
  if ((bits & kColormap) != 0) {
    const uint32_t v = io.byte(m.ent_byte, e.colormap);
    if constexpr (IO::kLive) e.colormap = static_cast<uint8_t>(v);
  }
  if ((bits & kSkin) != 0) {
    const uint32_t v = io.byte(m.ent_skin, e.skin);
    if constexpr (IO::kLive) e.skin = static_cast<uint8_t>(v);
  }
  if ((bits & kEffects) != 0) {
    const uint32_t v = io.byte(m.ent_fx, e.effects);
    if constexpr (IO::kLive) e.effects = static_cast<uint8_t>(v);
  }
  constexpr std::array<uint32_t, 3> kOrigins = {kOrigin1, kOrigin2, kOrigin3};
  constexpr std::array<uint32_t, 3> kAngles = {kAngle1, kAngle2, kAngle3};
  io.part(DemoPart::entity_other, t0);
  for (size_t i = 0; i < 3; i++) {
    if ((bits & kOrigins[i]) != 0) {
      t0 = io.mark();
      const int32_t pred = f.coder >= 2
                               ? static_cast<int32_t>(e.o[i] + ahead(int64_t{e.o[i]} - e.po[i],
                                                                     e.ot[i], e.pot[i], f.clock))
                               : linear(e.o[i], e.po[i]);
      const int32_t v = coord(io, f, sh, m.ent_o[i][e.oc[i]], pred, true);
      if constexpr (IO::kLive) {
        e.oc[i] =
            size_ctx(static_cast<int32_t>(static_cast<uint32_t>(v) - static_cast<uint32_t>(pred)));
        e.po[i] = e.o[i];
        e.o[i] = v;
        e.pot[i] = e.ot[i];
        e.ot[i] = f.clock;
      }
      io.part(DemoPart::entity_origin, t0);
    }
    if ((bits & kAngles[i]) != 0) {
      t0 = io.mark();
      const uint32_t v = angle(io, sh, m.ent_angle, e.a[i]);
      if constexpr (IO::kLive) e.a[i] = v;
      io.part(DemoPart::entity_angles, t0);
    }
  }
  if ((bits & kTrans) != 0) io.byte(m.ent_byte, 3);
  if ((bits & kColourMod) != 0) bytes(io, m.misc, 3);
}

template <class IO>
void packet_entities(IO& io, Face& f, const Shape& sh, bool delta) {
  Models& m = *f.m;
  if (delta) {  // the sequence: one on from the last list's
    const uint32_t seq = io.num(m.seq, 1, f.seq + 1);
    if constexpr (IO::kLive) f.seq = seq;
  }
  // Each word is first guessed as the last list's next one (the same entities change the same
  // fields frame after frame), and written in full only when the guess misses.
  int32_t prev = -1;
  size_t at = 0, run = 0;
  std::vector<ListWord> list;
  while (io.ok()) {
    const double t0 = io.mark();
    const uint32_t guess = at < f.list.size() ? f.list[at].word : 0;
    uint32_t word = io.guess16(m.word_same[std::min<size_t>(run, 3)], guess);
    if (word == guess) {
      run++;
    } else {
      run = 0;
      word = io.pair16(m.ent_n, prev + 1, m.ent_hi, [&](uint32_t n9) { return f.ents[n9].hi; });
    }
    if (word == 0) break;
    prev = static_cast<int32_t>(word & 511u);
    uint32_t n = 0;
    const uint32_t bits = delta_flags(io, f, sh, word, n);
    if constexpr (IO::kLive) list.push_back({word, n});
    while (at < f.list.size() && f.list[at].n <= n) at++;
    io.part(DemoPart::entity_word, t0);
    if ((bits & kRemove) != 0) continue;
    delta_fields(io, f, sh, bits, f.ents[n & 2047u]);
  }
  if constexpr (IO::kLive) f.list = std::move(list);
}

template <class IO>
void spawn(IO& io, Face& f, const Shape& sh) {
  Models& m = *f.m;
  for (uint8_t i = 0; i < 4; i++) io.byte(m.ent_byte, static_cast<uint8_t>(8 + i));
  for (size_t i = 0; i < 3; i++) {
    coord(io, f, sh, m.ent_o[i][0], f.point[i], true);
    angle(io, sh, m.ent_angle, 0);
  }
}

template <class IO>
void multiview_player(IO& io, Face& f, const Shape& sh) {
  Models& m = *f.m;
  double t0 = io.mark();
  const uint32_t slot = io.byte(m.slot, f.slot);
  Pl& p = f.pl[slot & 31u];
  const uint32_t lo = io.byte(m.pl_lo, p.lo);
  const uint32_t hi = io.byte(m.pl_hi, p.hi);
  const uint32_t bits = lo | hi << 8;
  io.part(DemoPart::player_head, t0);
  t0 = io.mark();
  const uint32_t frame = io.num(m.pl_frame[f.coder >= 2 ? p.fc : 0], 1, p.frame);
  io.part(DemoPart::player_frame, t0);
  t0 = io.mark();
  if constexpr (IO::kLive) {
    f.slot = static_cast<uint8_t>(slot);
    p.lo = static_cast<uint8_t>(lo);
    p.hi = static_cast<uint8_t>(hi);
    p.fc = step_kind(p.frame, frame);
    p.frame = frame;
  }
  for (size_t i = 0; i < 3; i++) {
    if ((bits & (1u << i)) == 0) continue;
    const auto pred =
        static_cast<int32_t>(p.o[i] + ahead(int64_t{p.o[i]} - p.po[i], p.ot[i], p.pot[i], f.clock));
    const int32_t v = coord(io, f, sh, m.pl_o[i][p.oc[i]], pred, true);
    if constexpr (IO::kLive) {
      p.oc[i] =
          size_ctx(static_cast<int32_t>(static_cast<uint32_t>(v) - static_cast<uint32_t>(pred)));
      p.po[i] = p.o[i];
      p.o[i] = v;
      p.pot[i] = p.ot[i];
      p.ot[i] = f.clock;
    }
  }
  io.part(DemoPart::player_origin, t0);
  t0 = io.mark();
  for (size_t i = 0; i < 3; i++) {
    if ((bits & (8u << i)) == 0) continue;
    const auto pred =
        static_cast<uint32_t>((p.a[i] + static_cast<uint32_t>(ahead(wrap(p.a[i] - p.pa[i], 2),
                                                                    p.at[i], p.pat[i], f.clock))) &
                              0xFFFFu);
    const uint32_t v = io.num(m.pl_a[i][p.ac[i]], 2, pred);
    if constexpr (IO::kLive) {
      p.ac[i] = size_ctx(wrap(v - pred, 2));
      p.pa[i] = p.a[i];
      p.a[i] = v;
      p.pat[i] = p.at[i];
      p.at[i] = f.clock;
    }
  }
  io.part(DemoPart::player_angles, t0);
  t0 = io.mark();
  if ((bits & 2048u) != 0) {
    const uint32_t v = io.byte(m.pl_byte, p.model);
    if constexpr (IO::kLive) p.model = static_cast<uint8_t>(v);
  }
  if ((bits & 128u) != 0) {
    const uint32_t v = io.byte(m.pl_byte, static_cast<uint8_t>(p.skin ^ 0x55u));
    if constexpr (IO::kLive) p.skin = static_cast<uint8_t>(v);
  }
  if ((bits & 64u) != 0) {
    const uint32_t v = io.byte(m.ent_fx, p.effects);
    if constexpr (IO::kLive) p.effects = static_cast<uint8_t>(v);
  }
  if ((bits & 1024u) != 0) {
    const uint32_t v = io.num(m.pl_wframe, 1, p.wframe);
    if constexpr (IO::kLive) p.wframe = v;
  }
  io.part(DemoPart::player_other, t0);
}

// Where a sound's entity stands: a player's origin for 1..32, else the entity's.
std::array<int32_t, 3> origin_of(const Face& f, uint32_t ent) {
  if (ent >= 1 && ent <= 32) return f.pl[ent - 1].o;
  return f.ents[ent & 2047u].o;
}

template <class IO>
void sound(IO& io, Face& f, const Shape& sh) {
  Models& m = *f.m;
  const uint32_t lo = io.byte(m.sound, 0);
  const uint32_t hi = io.byte(m.sound, static_cast<uint8_t>(1 + (lo & 7u)));
  if ((hi & 0x80u) != 0) io.byte(m.sound, 10);
  if ((hi & 0x40u) != 0) io.byte(m.sound, 11);
  // The sound's number by its channel (coder 2): a weapon, a voice and a pickup each keep to a few.
  io.byte(m.sound, f.coder >= 2 ? static_cast<uint8_t>(32u + (lo & 7u)) : uint8_t{12});
  point(io, f, sh, origin_of(f, ((lo | hi << 8) >> 3) & 1023u));
}

template <class IO>
void sound_extended(IO& io, Face& f, const Shape& sh) {
  Models& m = *f.m;
  const uint32_t flags = io.byte(m.sound, 20);
  if ((flags & 1u) != 0) io.byte(m.sound, 10);
  if ((flags & 2u) != 0) io.byte(m.sound, 11);
  uint32_t ent = 0;
  if ((flags & 8u) != 0) {
    ent = io.num(m.number, 2, 0);
    io.byte(m.sound, 21);
  } else {
    ent = io.num(m.number, 2, 0) >> 3;
  }
  if ((flags & 0x10u) != 0)
    io.num(m.number, 2, 0);
  else
    io.byte(m.sound, 12);
  point(io, f, sh, origin_of(f, ent));
}

template <class IO>
bool temp_entity(IO& io, Face& f, const Shape& sh) {
  Models& m = *f.m;
  const uint32_t code = io.byte(m.temp, 0);
  bool beam = false;
  switch (code) {
    case 2:
    case 12:
      io.byte(m.temp, 1);
      break;
    case 0:
    case 1:
    case 3:
    case 4:
    case 7:
    case 8:
    case 10:
    case 11:
    case 13:
      break;
    case 5:
    case 6:
    case 9:
      io.num(m.number, 2, 0);
      beam = true;
      break;
    default:
      return false;
  }
  point(io, f, sh, f.point);
  if (beam) point(io, f, sh, f.point);
  return true;
}

template <class IO>
void name_list(IO& io, Face& f, bool wide) {
  Models& m = *f.m;
  if (wide)
    io.num(m.number, 2, 0);
  else
    io.byte(m.misc, 45);
  while (io.ok() && text(io, f) != 0) {
  }
  io.byte(m.misc, 46);
}

template <class IO>
bool message_fields(IO& io, Face& f, Shape& sh, uint32_t id, uint32_t target);

// A message's fields, counted by part where the part is the message's.
template <class IO>
bool message(IO& io, Face& f, Shape& sh, uint32_t id, uint32_t target) {
  const double t0 = io.mark();
  const bool ok = message_fields(io, f, sh, id, target);
  if (id == 6 || id == 55) io.part(DemoPart::sound, t0);
  if (id == 3 || id == 38 || id == 14 || id == 36) io.part(DemoPart::stat, t0);
  return ok;
}

template <class IO>
bool message_fields(IO& io, Face& f, Shape& sh, uint32_t id, uint32_t target) {
  Models& m = *f.m;
  auto& stats = f.stats[target & 31u];
  switch (id) {
    case 1:
    case 2:
    case 27:
    case 28:
    case 33:
    case 34:
    case 35:
      return true;
    case 3:
    case 38: {  // a stat: the key, the value against the last one written for it
      const uint32_t k = io.byte(m.stat_key, f.stat_key);
      const uint32_t v = io.num(m.stat, id == 3 ? 1 : 4, stats[k & 255u]);
      if constexpr (IO::kLive) {
        f.stat_key = static_cast<uint8_t>(k);
        stats[k & 255u] = v;
      }
      return true;
    }
    case 6:
      sound(io, f, sh);
      return true;
    case 55:
      sound_extended(io, f, sh);
      return true;
    case 8:
      io.byte(m.misc, 8);
      text(io, f);
      return true;
    case 9:
    case 26:
    case 31:
      text(io, f);
      return true;
    case 10:
      io.byte(m.slot, 255);
      if ((sh.mvd & kMvdHighLagTeleport) != 0) io.byte(m.misc, 10);
      for (int i = 0; i < 3; i++) angle(io, sh, m.ent_angle, 0);
      return true;
    case 11: {  // the server data: the extension families, then the protocol and the rest
      sh.fte = sh.mvd = 0;
      uint32_t v = io.raw(4);
      for (int i = 0; i < 8 && io.ok(); i++, v = io.raw(4)) {
        if (v == kFamilyFte)
          sh.fte = io.raw(4);
        else if (v == kFamilyMvd)
          sh.mvd = io.raw(4);
        else if (v == kFamilyFte2)
          io.raw(4);
        else
          break;
      }
      io.raw(4);  // the spawn count
      text(io, f);
      io.raw(4);  // the server's time
      text(io, f);
      for (int i = 0; i < 10; i++) io.raw(4);
      return true;
    }
    case 12:
      io.byte(m.misc, 12);
      text(io, f);
      return true;
    case 14: {
      const uint32_t slot = io.byte(m.slot, 254);
      Pl& p = f.pl[slot & 31u];
      const uint32_t v = io.num(m.frags, 2, p.frags);
      if constexpr (IO::kLive) p.frags = v;
      return true;
    }
    case 16:
      io.num(m.number, 2, 0);
      return true;
    case 19:
      bytes(io, m.misc, 2);
      point(io, f, sh, f.point);
      return true;
    case 20:
      spawn(io, f, sh);
      return true;
    case 21:
    case 66: {
      Ent scratch;
      const uint32_t word = io.num(m.number, 2, 0);
      uint32_t n = 0;
      const uint32_t bits = delta_flags(io, f, sh, word, n);
      delta_fields(io, f, sh, bits, scratch);
      return true;
    }
    case 22:
      io.num(m.number, 2, 0);
      spawn(io, f, sh);
      return true;
    case 23:
      return temp_entity(io, f, sh);
    case 24:
    case 32:
    case 44:
      io.byte(m.misc, static_cast<uint8_t>(id));
      return true;
    case 29:
      point(io, f, sh, f.point);
      bytes(io, m.misc, 3);
      return true;
    case 30:
      point(io, f, sh, f.point);
      for (int i = 0; i < 3; i++) angle(io, sh, m.ent_angle, 0);
      return true;
    case 36: {
      const uint32_t slot = io.byte(m.slot, 253);
      Pl& p = f.pl[slot & 31u];
      const uint32_t v = io.num(m.ping, 2, p.ping);
      if constexpr (IO::kLive) p.ping = v;
      return true;
    }
    case 37:
      io.byte(m.slot, 252);
      io.raw(4);
      return true;
    case 39:
      io.num(m.number, 2, 0);
      return true;
    case 40:
      io.byte(m.slot, 251);
      io.raw(4);
      text(io, f);
      return true;
    case 41:
      if ((sh.fte & kFteChunkedDownloads) != 0) {
        if (static_cast<int32_t>(io.raw(4)) < 0) {
          io.raw(4);
          text(io, f);
        } else {
          bytes(io, m.raw, 1024);
        }
      } else {
        const int32_t size = wrap(io.num(m.number, 2, 0), 2);
        io.byte(m.misc, 41);
        if (size > 0) bytes(io, m.raw, static_cast<size_t>(size));
      }
      return true;
    case 42:
      multiview_player(io, f, sh);
      return true;
    case 43:
      bytes(io, m.misc, size_t{io.byte(m.misc, 43)} * 6);
      return true;
    case 54:
      bytes(io, m.misc, size_t{io.byte(m.misc, 54)} * 7);
      return true;
    case 45:
    case 46:
      name_list(io, f, false);
      return true;
    case 56:
    case 60:
      name_list(io, f, true);
      return true;
    case 47:
    case 48:
      packet_entities(io, f, sh, id == 48);
      return true;
    case 49:
    case 50:
      io.raw(4);
      return true;
    case 51:
      io.byte(m.slot, 250);
      text(io, f);
      text(io, f);
      return true;
    case 52:
      text(io, f);
      text(io, f);
      return true;
    case 53:
      io.byte(m.slot, 249);
      io.byte(m.misc, 53);
      return true;
    case 84:
      bytes(io, m.misc, 3);
      bytes(io, m.raw, io.num(m.number, 2, 0));
      return true;
    case 78:
      io.byte(m.stat_key, 0);
      text(io, f);
      return true;
    case 79:
      io.byte(m.stat_key, 0);
      io.raw(4);
      return true;
    default:
      return false;
  }
}

template <class IO>
bool walk_body(IO& io, Face& f, uint32_t type) {
  Shape& sh = io.shape(f);
  const uint32_t target = type >> 3;
  Models& m = *f.m;
  uint32_t prev = 0;
  // The first message under the record's kind and player (what a record holds is mostly its
  // kind's), the others under the message before.
  for (bool first = true;; first = false) {
    double from = io.mark();
    const bool end = io.body_end(first ? m.end_first[type & 255u] : m.end[prev]);
    io.part(DemoPart::message_id, from);
    if (end) break;
    from = io.mark();
    const uint32_t id = first ? io.byte(m.first_id, static_cast<uint8_t>(type))
                              : io.byte(m.id, static_cast<uint8_t>(prev));
    io.part(DemoPart::message_id, from);
    if (!message(io, f, sh, id, target) || !io.ok()) return false;
    io.spend(id, from);
    prev = id;
  }
  return io.ok();
}

template bool walk_body(Probe& io, Face& f, uint32_t type);
template bool walk_body(Pack& io, Face& f, uint32_t type);
template bool walk_body(Unpack& io, Face& f, uint32_t type);

}  // namespace shooters_edge::client::detail::demo_v2
