// The memory of a `.qwz` recording (qwz_state.hpp): the remaps worked out of the server's lists,
// and the packets kept as they came read for what they tell.
//
// ge:summary Learning from a .qwz recording's plain packets: players, entities, lists, remaps
// ge:keywords qwz learn remap modellist soundlist playerinfo packetentities spawnbaseline
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_qwz_test.cpp
#include "shooters_edge/games/q1/net/qwz_state.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>

#include "net/wire.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q1/net/qw_svc.hpp"

namespace shooters_edge::net::qwz {

namespace {

constexpr int kMostNames = 255;

// The names of a list as it came in parts, in order. `next` is where the part after the first is
// looked for: the models' walk carries the sounds' count, so on a map whose models come in several
// parts most of the later ones keep the server's numbers. Qizmo wrote its recordings that way.
std::vector<std::string_view> walk(const std::vector<std::vector<uint8_t>>& parts, size_t next) {
  std::vector<std::string_view> names;
  if (parts.empty()) return names;
  const std::vector<uint8_t>* part = &parts[0];
  size_t at = 2;  // after the message's number and where the part starts
  while (names.size() < kMostNames && at < part->size() && (*part)[at] != 0) {
    const auto from = part->begin() + static_cast<std::ptrdiff_t>(at);
    const auto end = std::find(from, part->end(), uint8_t{0});
    if (end == part->end()) break;
    names.emplace_back(reinterpret_cast<const char*>(part->data()) + at,
                       static_cast<size_t>(end - from));
    at = static_cast<size_t>(end - part->begin()) + 1;
    if (at >= part->size()) break;
    if ((*part)[at] != 0) continue;
    if (next >= parts.size()) break;
    part = &parts[next++];
    at = 2;
  }
  return names;
}

// The server's k-th name, when it is Qizmo's c-th, is what the coded number c stands for; whatever
// c stood for takes the number k had.
Remap remap_of(const std::vector<std::string_view>& names, const std::vector<std::string>& known) {
  Remap server = as_they_are(), code = as_they_are();
  for (size_t i = 0; i < names.size(); i++) {
    const auto it = std::ranges::lower_bound(known, names[i]);
    if (it == known.end() || *it != names[i]) continue;
    const auto k = static_cast<uint8_t>(i + 1);
    const auto c = static_cast<uint8_t>(it - known.begin() + 1);
    const uint8_t was_code = code[k], was_server = server[c];
    if (was_code == c) continue;
    code[k] = c;
    server[c] = k;
    code[was_server] = was_code;
    server[was_code] = was_server;
  }
  return server;
}

void read_place(ge::net::Reader& r, Place& at) {
  for (uint16_t& v : at) v = ge::net::read_u16(r);
}

// The bits of an entity's word, and its low byte when the word says one follows.
constexpr uint16_t kNumber = 0x1ff, kMore = 0x8000, kRemove = 0x4000;
constexpr uint16_t kTurn0 = 0x01, kTurn2 = 0x02, kModel = 0x04, kColormap = 0x08, kSkin = 0x10;
constexpr uint16_t kEffects = 0x20, kAt0 = 0x200, kAt1 = 0x400, kAt2 = 0x800, kTurn1 = 0x1000;
constexpr uint16_t kFrame = 0x2000;

}  // namespace

Remap as_they_are() {
  Remap r{};
  for (size_t i = 0; i < r.size(); i++) r[i] = static_cast<uint8_t>(i);
  return r;
}

Entity Memory::first_of(uint16_t number) const {
  const auto it = first.find(number);
  Entity e = it == first.end() ? Entity{} : it->second;
  e.number = number;
  return e;
}

Player Memory::own_start() const {
  Player p;
  p.slot = own_slot;
  p.model = player_model;
  return p;
}

void Memory::remap() {
  if (model_lists_.empty() && sound_lists_.empty()) return;
  sounds = remap_of(walk(sound_lists_, 1), files_.sounds);
  models = remap_of(walk(model_lists_, sound_lists_.size() + 1), files_.models);
  remapped_ = true;
}

void Memory::new_models(uint8_t from, const std::vector<std::string>& names_of_them) {
  if (from == 0) {
    first.clear();
    entities.forget();
    as_came_ = {};
  }
  for (size_t i = 0; i < names_of_them.size(); i++)
    if (names_of_them[i] == "progs/player.mdl") player_model = static_cast<uint8_t>(from + i + 1);
}

bool Memory::keep_list(std::vector<std::vector<uint8_t>>& parts, std::span<const uint8_t> message) {
  constexpr size_t kMostParts = 8;
  if (message.size() < 2) return false;
  if (message[1] == 0) parts.clear();
  if (parts.size() >= kMostParts ||
      std::ranges::any_of(parts, [&](const auto& p) { return p[1] == message[1]; }))
    return false;
  parts.emplace_back(message.begin(), message.end());
  return true;
}

// One packet's players and entities, put away under its number once it is read whole.
struct Memory::Lesson {
  Memory& m;
  uint32_t sequence;
  std::vector<Player> seen;
  bool told_entities = false;
  std::vector<Entity> list;

  void baseline(ge::net::Reader r) {
    Entity e;
    e.number = ge::net::read_u16(r);
    e.model = ge::net::read_u8(r);
    e.frame = ge::net::read_u8(r);
    e.colormap = ge::net::read_u8(r);
    e.skin = ge::net::read_u8(r);
    for (size_t i = 0; i < 3; i++) {
      e.at[i] = ge::net::read_u16(r);
      e.turn[i] = ge::net::read_u8(r);
    }
    m.first[e.number] = e;
  }

  void player(ge::net::Reader r) {
    Player p = m.own_start();
    p.slot = ge::net::read_u8(r);
    const uint32_t flags = ge::net::read_u16(r);
    read_place(r, p.at);
    p.frame = ge::net::read_u8(r);
    if (flags & kPfDead) p.motion_mask = 0x80;
    if (flags & kPfMsec) p.msec = ge::net::read_u8(r);
    if (flags & kPfCommand) {
      const uint8_t told = ge::net::read_u8(r);
      if (told & 0x01) p.pitch = ge::net::read_u16(r);
      if (told & 0x80) p.yaw = ge::net::read_u16(r);
      if (told & 0x02) ge::net::read_u16(r);  // the roll: nobody keeps it
      if (told & 0x04) p.forward = ge::net::read_u16(r);
      if (told & 0x08) p.side = ge::net::read_u16(r);
      if (told & 0x10) p.up = ge::net::read_u16(r);
      if (told & 0x20) p.buttons = ge::net::read_u8(r);
      if (told & 0x40) p.impulse = ge::net::read_u8(r);
      p.command_msec = ge::net::read_u8(r);
    }
    for (size_t i = 0; i < 3; i++)
      if (flags & (kPfVelocity1 << i)) p.speed[i] = ge::net::read_u16(r);
    if (flags & kPfModel) p.model = ge::net::read_u8(r);
    if (flags & kPfSkin) p.skin = ge::net::read_u8(r);
    if (flags & kPfEffects) p.effects = ge::net::read_u8(r);
    if (flags & kPfWeaponFrame) p.weapon_frame = ge::net::read_u8(r);
    seen.push_back(p);
  }

  void told(ge::net::Reader r, std::vector<Entity> from) {
    while (!r.bad) {
      uint16_t bits = ge::net::read_u16(r);
      if (bits == 0) break;
      const uint16_t number = bits & kNumber;
      bits &= static_cast<uint16_t>(~kNumber);
      if (bits & kMore) bits |= ge::net::read_u8(r);
      auto it = std::ranges::lower_bound(from, number, {}, &Entity::number);
      const bool there = it != from.end() && it->number == number;
      if (bits & kRemove) {
        if (there) from.erase(it);
        continue;
      }
      if (!there) it = from.insert(it, m.first_of(number));
      Entity& e = *it;
      e.at_rate = {};
      e.turn_rate = {};
      if (bits & kModel) e.model = ge::net::read_u8(r);
      if (bits & kFrame) e.frame = ge::net::read_u8(r);
      if (bits & kColormap) e.colormap = ge::net::read_u8(r);
      if (bits & kSkin) e.skin = ge::net::read_u8(r);
      if (bits & kEffects) e.effects = ge::net::read_u8(r);
      static constexpr uint16_t kAts[] = {kAt0, kAt1, kAt2}, kTurns[] = {kTurn0, kTurn1, kTurn2};
      for (size_t i = 0; i < 3; i++) {
        if (bits & kAts[i]) e.at[i] = ge::net::read_u16(r);
        if (bits & kTurns[i]) e.turn[i] = ge::net::read_u8(r);
      }
      e.mask = bits & (kRemove - 1);
    }
    list = std::move(from);
    told_entities = true;
  }

  void put_away() {
    // A packet with players in it answers the next command.
    const uint32_t under =
        !seen.empty() && m.command_sequence != 0 ? m.command_sequence + 1 : sequence;
    if (told_entities) {
      m.as_came_[sequence & 0xff] = {true, list};
      m.entities.keep(under, std::move(list));
    }
    m.players.keep(under, std::move(seen));
  }
};

bool Memory::learn(std::span<const uint8_t> packet, std::string& error) {
  ge::net::Reader r = ge::net::make_reader(packet.data(), packet.size());
  Lesson lesson{.m = *this, .sequence = ge::net::read_u32(r), .seen = {}, .list = {}};
  ge::net::read_u32(r);
  const WireCtx plain;
  SvcMsg said;
  while (ge::net::remaining(r) > 0) {
    const size_t from = r.at;
    if (!read_svc(r, said, plain, error)) return false;
    const std::span<const uint8_t> message = packet.subspan(from, r.at - from);
    const auto body = [&](size_t skip = 1) {
      return ge::net::make_reader(message.data() + skip, message.size() - skip);
    };
    const auto named = [&](size_t slot, const std::string& name) {
      if (slot < names.size()) names[slot] = name;
    };
    switch (said.id) {
      case svc::serverdata:
        own_slot = static_cast<uint8_t>(said.ints.back() & 0x7f);
        names = {};
        break;
      case svc::stufftext: {
        const std::string& s = said.strings.front();
        if (!remapped_ && (s.starts_with("cmd prespawn") || s.starts_with("cmd spawn"))) remap();
        break;
      }
      case svc::updateuserinfo:
        named(message[1], info_get(said.strings.back(), "name"));
        break;
      case svc::setinfo:
        if (said.strings.front() == "name") named(message[1], said.strings.back());
        break;
      case svc::spawnbaseline:
        lesson.baseline(body());
        break;
      case svc::playerinfo:
        lesson.player(body());
        break;
      case svc::packetentities:
        lesson.told(body(), {});
        break;
      case svc::deltapacketentities:
        lesson.told(body(2), as_came_[message[1]].second);
        break;
      case svc::modellist:
        new_models(message[1], said.strings);
        if (keep_list(model_lists_, message)) remapped_ = false;
        break;
      case svc::soundlist:
        if (keep_list(sound_lists_, message)) remapped_ = false;
        break;
      default:
        break;
    }
  }
  lesson.put_away();
  return true;
}

}  // namespace shooters_edge::net::qwz
