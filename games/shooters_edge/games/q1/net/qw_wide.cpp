// The wide multiview stream read as the classic one (qw_wide.hpp).
//
// ge:summary Wide multiview records read field by field and written as the classic recorder's
// ge:keywords multiview wide replacement-deltas wide_feed wide_recording entity-fields playerinfo
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_wide_test.cpp
#include "shooters_edge/games/q1/net/qw_wide.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

#include "shooters_edge/games/q1/net/qw_mv_state.hpp"
#include "shooters_edge/games/q1/net/qw_svc.hpp"
#include "shooters_edge/games/q1/net/qw_wire.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace {

constexpr int kPlayers = 32, kClassicEntities = 2048, kMostNumber = 32768;
constexpr uint8_t kWideEntities = 86;
constexpr size_t kListCut = 4000;  // an entity list goes on in the next message past this, bytes

// What a field's place in the flags means.
enum class Field : uint8_t {
  frame,
  place_xy,
  place_z,
  turn_xz,
  turn_y,
  effects,
  motion,
  more1,
  reset,
  wide,
  model,
  skin,
  colormap,
  box,
  render,
  more2,
  alpha,
  size,
  bones,
  draw,
  tag,
  light,
  trail,
  more3,
  tint,
  glow,
  fat,
  model2,
  down,
  effects2,
  spare,
  more4,
};
constexpr uint32_t bit(Field f) { return 1u << static_cast<int>(f); }
// Nothing says how long these are, so a record with one cannot be read past.
constexpr uint32_t kUnread = bit(Field::bones) | bit(Field::spare) | bit(Field::more4);

// The player's block's own flags, in the order its fields come.
constexpr int kHeading = 1 | 2 | 4, kMoveType = 8, kSpeedXY = 16, kSpeedZ = 32, kMsec = 64,
              kWeaponFrame = 128;
constexpr int kTypeOnly = 63, kTypeTossed = 6, kTypeBouncing = 10;  // the two a dead body moves by

// The recorder's player bits (a place's and a turn's first axis, the next two above it).
constexpr int kSayPlace = 1, kSayTurn = 8, kSayEffects = 64, kSaySkin = 128, kSayDead = 256,
              kSayWeaponFrame = 1024, kSayModel = 2048;

void skip(gn::Reader& r, int bytes) { gn::read_view(r, static_cast<size_t>(bytes)); }

int word(gn::Reader& r) { return read_short(r) & 0xffff; }

// An entity named in a message of another kind.
int entity_reference(gn::Reader& r) {
  const int w = word(r);
  return (w & 0x8000) == 0 ? w : (w & 0x7fff) << 8 | read_byte(r);
}

// The flag bytes of a record: each after the first is there when the one before says so.
uint32_t read_flags(gn::Reader& r) {
  uint32_t flags = static_cast<uint32_t>(read_byte(r));
  for (int shift = 8; shift < 32 && (flags >> (shift - 1) & 1u) != 0; shift += 8)
    flags |= static_cast<uint32_t>(read_byte(r)) << shift;
  return flags;
}

void read_motion(gn::Reader& r, WideEntity& e) {
  const int has = read_byte(r);
  for (int axis = 1; axis < kMoveType; axis <<= 1)
    if ((has & kHeading & axis) != 0) skip(r, 2);
  if ((has & kMoveType) != 0) e.motion = read_byte(r);
  if ((has & kSpeedXY) != 0) skip(r, 4);
  if ((has & kSpeedZ) != 0) skip(r, 2);
  if ((has & kMsec) != 0) skip(r, 1);
  if ((has & kWeaponFrame) != 0) {
    e.weaponframe = read_byte(r);
    if (e.weaponframe > 127) e.weaponframe = (e.weaponframe & 127) | read_byte(r) << 7;
  }
}

// The fields of a record onto `e` (what it starts from). False for one that cannot be read past.
bool read_fields(gn::Reader& r, uint32_t flags, Coords coords, WideEntity& e) {
  if ((flags & kUnread) != 0) return false;
  const auto has = [flags](Field f) { return (flags & bit(f)) != 0; };
  const auto number = [&] { return has(Field::wide) ? word(r) : read_byte(r); };
  const auto turn = [&] { return has(Field::motion) ? read_angle16(r) : read_angle(r, coords); };
  EntityState& s = e.state;
  if (has(Field::frame)) s.frame = number() & 255;
  if (has(Field::place_xy)) {
    s.origin.x = read_origin(r, coords);
    s.origin.y = read_origin(r, coords);
  }
  if (has(Field::place_z)) s.origin.z = read_origin(r, coords);
  if (has(Field::turn_xz)) {
    s.angles.x = turn();
    s.angles.z = turn();
    e.view.x = s.angles.x * (has(Field::motion) ? -3.0f : -1.0f);
    e.view.z = s.angles.z;
  }
  if (has(Field::turn_y)) e.view.y = s.angles.y = turn();
  // The effects' size is the two flags' sum: a byte, a short, or both flags a long.
  if (has(Field::effects) || has(Field::effects2)) {
    const int32_t all = !has(Field::effects2) ? read_byte(r)
                        : has(Field::effects) ? read_long(r)
                                              : word(r);
    s.effects = all & 255;
  }
  if (has(Field::motion)) read_motion(r, e);
  if (has(Field::model)) s.modelindex = number();
  if (has(Field::skin)) s.skin = number() & 255;
  if (has(Field::colormap)) s.colormap = read_byte(r);
  if (has(Field::box)) skip(r, 2);
  if (has(Field::render)) skip(r, 1);
  if (has(Field::alpha)) {
    const int share = read_byte(r);
    s.alpha = share == 255 ? 0 : std::max(share, 1);  // the classic 0 is "solid"
  }
  if (has(Field::size)) s.scale = read_byte(r);
  if (has(Field::draw) && (read_byte(r) & 7) >= 6) skip(r, 1);  // its own light follows
  if (has(Field::tag)) {
    entity_reference(r);
    skip(r, 1);
  }
  if (has(Field::light)) skip(r, 4 * 2 + 2);
  if (has(Field::trail) && (word(r) & 0x8000) != 0) skip(r, 2);
  if (has(Field::tint))
    for (int& channel : s.colormod) channel = read_byte(r);
  if (has(Field::glow)) skip(r, 5);
  if (has(Field::fat)) skip(r, 1);
  if (has(Field::model2)) number();
  if (has(Field::down)) skip(r, 2);
  return !r.bad && std::isfinite(s.origin.x) && std::isfinite(s.origin.y) &&
         std::isfinite(s.origin.z);
}

WideEntity& entry(std::vector<WideEntity>& list, int number) {
  const auto at = static_cast<size_t>(number);
  if (list.size() <= at) list.resize(at + 1);
  return list[at];
}

// A record's messages as they are written, cut into records of a size every reader takes.
struct Rewritten {
  std::vector<uint8_t>& out;
  const MvRecord& head;
  std::vector<uint8_t> body = {};
  bool opened = false;  // the first record, which has the time, is out

  void add(std::span<const uint8_t> message) {
    if (!body.empty() && body.size() + message.size() > kMostRecordBody) cut();
    body.insert(body.end(), message.begin(), message.end());
  }
  void cut() {
    mv_put_record(out, opened ? 0 : head.ms, head.kind, head.target, head.mask, body);
    opened = true;
    body.clear();
  }
  void end() {
    if (!body.empty() || !opened) cut();
  }
};

// A message being written.
struct Message {
  std::array<uint8_t, kMostRecordBody> buf;  // not cleared: one is made for every player's line
  gn::Writer w = gn::make_writer(buf.data(), buf.size());
  std::span<const uint8_t> bytes() const { return {buf.data(), w.size}; }
};

// The server data, its extension words made the classic form's: what the rewritten stream uses is
// said, the wide form's own bits are gone.
bool server_data(WideStream& s, gn::Reader& r, std::span<const uint8_t> body, Rewritten& to) {
  Ext ext;
  int32_t v = read_long(r);
  ExtFamily family{};
  while (!r.bad && v != kProtocolVersion && family_of_magic(static_cast<uint32_t>(v), family)) {
    ext[family] = gn::read_u32(r);
    v = read_long(r);
  }
  const size_t rest = r.at;
  read_long(r);    // the server's count of levels
  read_string(r);  // the game folder
  read_float(r);   // the server's time
  read_string(r);  // the level's name
  skip(r, 10 * 4);
  if (r.bad || v != kProtocolVersion) return false;
  ext[ExtFamily::x2] &= ~kX2Wide;
  ext[ExtFamily::x] &= ~kXMoreTemps;
  ext[ExtFamily::x] |= kXTrans | kXModelDbl | kXEntityDbl | kXEntityDbl2 | kXColourMod |
                       kXSpawnStatic2 | kX256Entities;
  s.ext = ext;
  Message m;
  write_byte(m.w, svc::serverdata);
  for (const ExtFamily f : {ExtFamily::x, ExtFamily::x2, ExtFamily::mvd}) {
    if (ext[f] == 0) continue;
    gn::write_u32(m.w, family_magic(f));
    gn::write_u32(m.w, ext[f]);
  }
  write_long(m.w, kProtocolVersion);
  gn::write_bytes(m.w, body.data() + rest, r.at - rest);
  to.add(m.bytes());
  return !m.w.overflow;
}

// A baseline (numbered) or a static in the wide form's fields.
bool first_state(WideStream& s, gn::Reader& r, bool numbered, Rewritten& to) {
  const int number = numbered ? entity_reference(r) : 0;
  WideEntity e;
  if (!read_fields(r, read_flags(r), coords_of(s.ext), e) || number >= kMostNumber) return false;
  e.here = true;
  e.state.number = number;
  e.state = grid_entity(e.state, coords_of(s.ext));
  if (numbered) entry(s.baselines, number) = e;
  if (number >= kClassicEntities) return true;
  Message m;
  write_byte(m.w, numbered ? svc::spawnbaseline2 : svc::spawnstatic2);
  write_entity_delta(m.w, EntityState{}, e.state, true, s.ext);
  to.add(m.bytes());
  return true;
}

// A player as the recorder writes him: what changed since the last time.
void say_player(WideStream& s, int slot, WideEntity& e, Rewritten& to) {
  const EntityState &now = e.state, &was = e.said;
  const bool all = !e.told;
  const int type = e.motion & kTypeOnly;
  int bits = type == kTypeTossed || type == kTypeBouncing ? kSayDead : 0;
  for (int axis = 0; axis < 3; axis++) {
    if (all || now.origin[axis] != was.origin[axis]) bits |= kSayPlace << axis;
    if (all || e.view[axis] != e.said_view[axis]) bits |= kSayTurn << axis;
  }
  // A model past 255 has its high bit on the skin, so the two go together.
  if (all || now.modelindex != was.modelindex || now.skin != was.skin) bits |= kSayModel | kSaySkin;
  if (all || now.effects != was.effects) bits |= kSayEffects;
  if (all || e.weaponframe != e.said_weaponframe) bits |= kSayWeaponFrame;
  const Coords coords = coords_of(s.ext);
  Message m;
  write_byte(m.w, svc::playerinfo);
  write_byte(m.w, slot);
  write_short(m.w, bits);
  write_byte(m.w, now.frame);
  for (int axis = 0; axis < 3; axis++)
    if ((bits & kSayPlace << axis) != 0) write_origin(m.w, now.origin[axis], coords);
  for (int axis = 0; axis < 3; axis++)
    if ((bits & kSayTurn << axis) != 0) write_angle16(m.w, e.view[axis]);
  if ((bits & kSayModel) != 0) {
    write_byte(m.w, now.modelindex & 255);
    write_byte(m.w, (now.skin & 127) | (now.modelindex > 255 ? 128 : 0));
  }
  if ((bits & kSayEffects) != 0) write_byte(m.w, now.effects);
  if ((bits & kSayWeaponFrame) != 0) write_byte(m.w, e.weaponframe & 255);
  to.add(m.bytes());
  e.told = true;
  e.said = now;
  e.said_view = e.view;
  e.said_weaponframe = e.weaponframe;
}

// A list read into the kept entities; the numbers it changed past the players go to `changed`.
bool read_list(WideStream& s, gn::Reader& r, bool& emptied, std::vector<int>& changed) {
  read_float(r);  // the server's time
  for (int last = 0;;) {
    const int w = word(r);
    const int number = (w & 0x3fff) | ((w & 0x4000) != 0 ? read_byte(r) << 14 : 0);
    const bool gone = (w & 0x8000) != 0;
    if (r.bad) return false;
    if (number == 0) {
      if (!gone) return true;
      if (last != 0) return false;
      emptied = true;
      for (WideEntity& e : s.ents) e = WideEntity{};
      continue;
    }
    if (number <= last || number >= kMostNumber) return false;
    last = number;
    WideEntity& e = entry(s.ents, number);
    if (gone) {
      const WideEntity was = std::exchange(e, WideEntity{});
      e.said = was.said;  // an entity the stream still has is taken out of it below
      e.told = number > kPlayers && was.told;
    } else {
      const uint32_t flags = read_flags(r);
      WideEntity next = e;
      if (!e.here || (flags & bit(Field::reset)) != 0) {
        const WideEntity& base = entry(s.baselines, number);
        next.state = base.state;
        next.view = base.view;
        next.motion = next.weaponframe = 0;
      }
      if (!read_fields(r, flags, coords_of(s.ext), next)) return false;
      next.here = true;
      next.state.number = number;
      e = next;
    }
    if (number > kPlayers && number < kClassicEntities) changed.push_back(number);
  }
}

void say_list(WideStream& s, bool emptied, const std::vector<int>& changed, Rewritten& to) {
  for (int slot = 0; slot < kPlayers && static_cast<size_t>(slot) + 1 < s.ents.size(); slot++) {
    WideEntity& e = s.ents[static_cast<size_t>(slot) + 1];
    if (e.here) say_player(s, slot, e, to);
  }
  if (emptied) {
    Message none;
    write_byte(none.w, svc::packetentities);
    gn::write_u16(none.w, 0);
    to.add(none.bytes());
  }
  size_t at = 0;
  do {
    Message m;
    write_byte(m.w, svc::deltapacketentities);
    write_byte(m.w, s.sequence++);
    for (; at < changed.size() && m.w.size < kListCut; at++) {
      WideEntity& e = s.ents[static_cast<size_t>(changed[at])];
      if (e.here) {
        const EntityState now = grid_entity(e.state, coords_of(s.ext));
        const EntityState& from = e.told ? e.said : entry(s.baselines, changed[at]).state;
        write_entity_delta(m.w, from, now, !e.told, s.ext);
        e.said = now;
        e.told = true;
      } else if (e.told) {
        write_entity_remove(m.w, changed[at]);
        e.told = false;
      }
    }
    gn::write_u16(m.w, 0);
    to.add(m.bytes());
  } while (at < changed.size());
}

// A temporary entity whose form is the wide one's own, written as the nearest classic one.
struct WideTemp {
  uint8_t kind, as;  // the classic kind
  bool owner;        // it names its owner first
  int places;        // the points it has
  int tail;          // bytes after them nothing classic says
};
constexpr uint8_t kNoTemp = 255;
constexpr WideTemp kWideTemps[] = {
    {te::lightning1, te::lightning1, true, 2, 0},
    {te::lightning2, te::lightning2, true, 2, 0},
    {te::lightning3, te::lightning3, true, 2, 0},
    {14, te::gunshot, false, 1, 0},
    {15, te::gunshot, false, 1, 0},
    {17, kNoTemp, false, 2, 0},
    {18, kNoTemp, true, 2, 0},
    {19, te::explosion, false, 1, 2},
    {20, te::explosion, false, 1, 0},
    {21, te::gunshot, false, 1, 0},
};

bool temp_entity(const WideStream& s, gn::Reader& r, const WideTemp& t, Rewritten& to) {
  Message m;
  write_byte(m.w, svc::temp_entity);
  write_byte(m.w, t.as);
  if (t.as == te::gunshot) write_byte(m.w, 1);  // how many of them
  if (t.owner) {
    const int owner = entity_reference(r);
    write_short(m.w, owner < kClassicEntities ? owner : 0);
  }
  const Coords coords = coords_of(s.ext);
  for (int i = 0; i < 3 * t.places; i++) write_coord(m.w, read_coord(r, coords), coords);
  skip(r, t.tail);
  if (r.bad) return false;
  if (t.as != kNoTemp) to.add(m.bytes());
  return true;
}

// One message that the wide form changes. 1 read and written, 0 not one of them, -1 damaged.
int wide_message(WideStream& s, gn::Reader& r, std::span<const uint8_t> body, Rewritten& to) {
  const auto done = [](bool good) { return good ? 1 : -1; };
  const uint8_t id = body[r.at];
  const uint8_t next = r.at + 1 < body.size() ? body[r.at + 1] : 0;
  switch (id) {
    case svc::serverdata:
      r.at++;
      return done(server_data(s, r, body, to));
    case svc::disconnect: {  // a recording's end, its words after it
      const std::span<const uint8_t> rest = body.subspan(r.at);
      to.add(rest);
      r.at = body.size();
      return 1;
    }
    case kWideEntities: {
      r.at++;
      bool emptied = false;
      std::vector<int> changed;
      if (!read_list(s, r, emptied, changed)) return -1;
      say_list(s, emptied, changed, to);
      return 1;
    }
    case svc::spawnbaseline2:
    case svc::spawnstatic2:
      r.at++;
      return done(first_state(s, r, id == svc::spawnbaseline2, to));
    case svc::temp_entity:
      for (const WideTemp& t : kWideTemps)
        if (t.kind == next) {
          r.at += 2;
          return done(temp_entity(s, r, t, to));
        }
      return 0;
    case svc::muzzleflash: {
      r.at++;
      const int who = entity_reference(r);
      Message m;
      write_byte(m.w, svc::muzzleflash);
      write_short(m.w, who < kClassicEntities ? who : 0);
      to.add(m.bytes());
      return done(!r.bad);
    }
    default:
      return 0;
  }
}

// A record's messages rewritten. False when one could not be read.
bool rewrite(WideStream& s, std::span<const uint8_t> body, Rewritten& to) {
  gn::Reader r = gn::make_reader(body.data(), body.size());
  while (gn::remaining(r) > 0) {
    const size_t start = r.at;
    const int got = wide_message(s, r, body, to);
    if (got > 0) continue;
    SvcMsg m;
    WireCtx ctx;
    ctx.ext = s.ext;
    ctx.mvd = true;
    if (got < 0) {
      s.why = "message " + std::to_string(body[start]) + " of the wide form did not read";
      return false;
    }
    if (!read_svc(r, m, ctx, s.why)) return false;
    if (m.id == svc::spawnbaseline && !m.ints.empty() && m.floats.size() >= 6) {
      const int number = m.ints[0] & 0xffff;
      if (number >= kMostNumber) return false;
      WideEntity& b = entry(s.baselines, number);
      b.here = true;
      b.state = EntityState{};
      b.state.number = number;
      b.state.modelindex = m.ints[1];
      b.state.frame = m.ints[2];
      b.state.colormap = m.ints[3];
      b.state.skin = m.ints[4];
      b.state.origin = {m.floats[0], m.floats[2], m.floats[4]};
      b.state.angles = {m.floats[1], m.floats[3], m.floats[5]};
    }
    to.add(body.subspan(start, r.at - start));
  }
  return true;
}

// Whether a level's first record says the wide form.
bool says_wide(std::span<const uint8_t> body) {
  gn::Reader r = gn::make_reader(body.data(), body.size());
  read_byte(r);
  for (;;) {
    ExtFamily family{};
    const int32_t v = read_long(r);
    if (r.bad || v == kProtocolVersion || !family_of_magic(static_cast<uint32_t>(v), family))
      return false;
    const uint32_t bits = gn::read_u32(r);
    if (family == ExtFamily::x2) return (bits & kX2Wide) != 0;
  }
}

void one_record(WideStream& s, std::span<const uint8_t> record, const MvRecord& h,
                std::vector<uint8_t>& out) {
  const std::span<const uint8_t> body = record.subspan(h.body, h.size);
  if ((h.kind == kMvRead || h.kind == kMvAll) && !body.empty() && body[0] == svc::serverdata) {
    const int64_t levels = s.levels;
    std::vector<uint8_t> held = std::move(s.held);
    s = WideStream{};
    s.held = std::move(held);
    s.on = says_wide(body);
    s.levels = levels + (s.on ? 1 : 0);
  }
  // A client's command and a record nobody is to see hold no messages.
  const bool messages = h.kind != kMvSet && !(h.kind == kMvMultiple && h.mask == 0);
  const size_t before = out.size();
  if (s.on && !s.broken && messages) {
    Rewritten to{out, h};
    if (rewrite(s, body, to)) {
      to.end();
      return;
    }
    s.broken = true;
    out.resize(before);
  }
  out.insert(out.end(), record.begin(), record.end());
}

}  // namespace

void wide_feed(WideStream& s, std::span<const uint8_t> came, std::vector<uint8_t>& out) {
  s.held.insert(s.held.end(), came.begin(), came.end());
  const std::vector<uint8_t> bytes = std::move(s.held);
  s.held.clear();
  const std::span<const uint8_t> all(bytes);
  size_t at = 0;
  for (;;) {
    MvRecord h;
    const MvSplit got = mv_record(all.subspan(at), h);
    if (got == MvSplit::more) break;
    if (got == MvSplit::bad) {
      out.insert(out.end(), bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.end());
      return;
    }
    one_record(s, all.subspan(at, h.whole), h, out);
    at += h.whole;
  }
  s.held.assign(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.end());
}

std::span<const uint8_t> bytes_after(const std::string& answer, size_t used) {
  return {reinterpret_cast<const uint8_t*>(answer.data()) + used, answer.size() - used};
}

void wide_recording(std::vector<uint8_t>& bytes) {
  WideStream s;
  std::vector<uint8_t> out;
  wide_feed(s, bytes, out);
  if (s.levels == 0) return;
  out.insert(out.end(), s.held.begin(), s.held.end());  // a last record cut short
  bytes = std::move(out);
}

}  // namespace shooters_edge::net
