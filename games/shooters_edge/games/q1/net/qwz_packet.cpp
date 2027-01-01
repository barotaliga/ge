// A coded packet read (qwz_packet.hpp). `Packet` holds what lives for one packet: the packet it
// builds on, the last place and entity something happened at, and the last slots told.
//
// A 16-bit change is two bytes behind two bits of a mask: the low one signed, the high one worth
// 256 each. `change` reads the pair, `move` three of them.
//
// ge:summary The fields of a .qwz packet: predicted places, rates, masks, entities, sounds, texts
// ge:keywords qwz read_packet prediction rate mask entity-run sound-origin beam nails dictionary
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_qwz_test.cpp
#include "shooters_edge/games/q1/net/qwz_packet.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <initializer_list>
#include <span>
#include <string_view>
#include <utility>

#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q1/net/qw_svc.hpp"

namespace shooters_edge::net::qwz {

namespace {

// The rows of bounds, by what is read against them. A field of two bytes has its low one here and
// its high one in the row after; three such fields follow one another.
namespace row {
constexpr uint8_t back = 0, own_at_mask = 1, own_state_mask = 2, own_motion_mask = 3, message = 4;
constexpr uint8_t slot_step = 5, msec = 6, at_mask = 7, look_mask = 8, state_mask = 9;
constexpr uint8_t motion_mask = 10, player_at = 11, player_frame = 17, yaw = 18, pitch = 20;
constexpr uint8_t forward = 22, side = 24, up = 26, buttons = 28, impulse = 29, command_msec = 30;
constexpr uint8_t player_speed = 31, player_model = 37, player_skin = 38, player_effects = 39;
constexpr uint8_t weapon_frame = 40, entity = 41, entity_number = 42, entity_high = 43;
constexpr uint8_t entity_low = 44, entity_model = 45, entity_frame = 46, entity_colormap = 47;
constexpr uint8_t entity_skin = 48, entity_effects = 49, stat_index = 63, stat_value = 64;
constexpr uint8_t sound_channel = 65, sound_volume = 67, sound_fade = 68, sound_name = 69;
constexpr uint8_t sound_flags = 70, sound_at = 71, print_level = 77, frags = 84, armour = 86;
constexpr uint8_t blood = 87, damage_at = 88, effect_kind = 94, other_entity = 95, beam_flags = 97;
constexpr uint8_t effect_at = 98, effect_count = 104, ping = 107, long_stat = 109, user_id = 114;
constexpr uint8_t user_info = 115, nail_count = 116, nail = 117, choke = 123, setting = 126;
constexpr uint8_t server_setting = 127, loss = 128, slot = 129, next_slot = 130, plain = 131;
constexpr uint8_t voice = 180;
}  // namespace row
constexpr std::array<uint8_t, 3> kEntityAt = {50, 53, 56}, kEntityTurn = {52, 55, 58};

// The pairs of rows texts are read against, as `QizmoFiles::pairs` has them.
enum Text : uint8_t { kPrint, kChat, kCommand, kCentre, kSettingName };
// Where each one's words begin in the program's list, and the first symbol that is one.
struct Words {
  int at;
  uint32_t first;
};
constexpr std::array<Words, 5> kWords = {
    {{0, 288}, {223, 320}, {413, 256}, {567, 256}, {604, 256}}};

// The messages that are only bytes: how many, and the rows they are read against, one for all of
// them or each its own from `row` on. A message of two runs stands twice.
struct Bytes {
  uint8_t id, row, count;
  bool one_row;
};
constexpr Bytes kAsTheyAre[] = {
    {svc::updatestat, row::stat_index, 2, false},
    {svc::updatestatlong, row::long_stat, 5, false},
    {svc::updatefrags, row::slot, 1, true},
    {svc::updatefrags, row::frags, 2, false},
    {svc::chokecount, row::choke, 1, true},
    {svc::qizmo_voice, row::voice, kQizmoVoiceBytes, false},
    {svc::qizmo_block, row::plain, kQizmoBlockBytes, true},
    {svc::setpause, row::plain, 1, true},
    {svc::cdtrack, row::plain, 1, true},
    {svc::stopsound, row::plain, 2, true},
    {svc::setangle, row::plain, 3, true},
    {svc::maxspeed, row::plain, 4, true},
    {svc::entgravity, row::plain, 4, true},
    {svc::updateentertime, row::plain, 5, true},
    {svc::intermission, row::plain, 9, true},
    {svc::spawnstaticsound, row::plain, 9, true},
    {svc::nop, 0, 0, true},
    {svc::disconnect, 0, 0, true},
    {svc::killedmonster, 0, 0, true},
    {svc::foundsecret, 0, 0, true},
    {svc::sellscreen, 0, 0, true},
    {svc::smallkick, 0, 0, true},
    {svc::bigkick, 0, 0, true},
};

constexpr uint8_t kChatLevel = 3;
constexpr uint8_t kNoSlot = 255;
constexpr size_t kMostBytes = 1 << 16;
// A command byte's bits for what of it another player's record shows.
constexpr uint8_t kTellPitch = 0x01, kTellYaw = 0x80, kTellForward = 0x04, kTellSide = 0x08;
constexpr uint8_t kTellUp = 0x10, kTellImpulse = 0x40;

// How far `speed` takes one in `ms` at 1/8 unit a step, to the nearest step.
uint16_t carried(uint16_t speed, int ms) {
  const int v = static_cast<int16_t>(speed);
  const int far = (std::abs(v) * ms + 62) / 125;
  return static_cast<uint16_t>(v < 0 ? -far : far);
}

class Packet {
 public:
  Packet(SymbolReader& in, const QizmoFiles& files, Memory& memory, uint32_t sequence,
         std::vector<uint8_t>& out, std::string& error)
      : in_(in), files_(files), memory_(memory), sequence_(sequence), out_(out), error_(error) {}

  PacketEnd read() {
    long_word(sequence_);
    long_word(sequence_);
    byte(svc::playerinfo);
    if (!own_player()) return PacketEnd::damaged;
    bool more = false;
    while (const uint8_t id = next(row::message)) {
      more = true;
      byte(id);
      if (!message(id)) return PacketEnd::damaged;
      if (lost()) return PacketEnd::damaged;
    }
    if (!told_entities_ && built_on_) memory_.entities.keep(sequence_, base_entities_);
    memory_.players.keep(sequence_, std::move(players_));
    return more ? PacketEnd::whole : PacketEnd::lone;
  }

 private:
  // --- reading ---
  uint8_t next(size_t r) { return static_cast<uint8_t>(in_.symbol(files_.rows[r])); }
  uint16_t next_word(size_t r) {
    const uint8_t low = next(r);
    return static_cast<uint16_t>(low | next(r + 1) << 8);
  }
  uint16_t change(uint32_t mask, size_t r) {
    int d = 0;
    if (mask & 1) d += static_cast<int8_t>(next(r));
    if (mask & 2) d += next(r + 1) << 8;
    return static_cast<uint16_t>(d);
  }
  void move(Place& at, uint32_t mask, size_t r) {
    for (uint16_t& v : at) {
      v += change(mask, r);
      mask >>= 2;
      r += 2;
    }
  }

  // Past the file's end, or far past the longest packet a server sends.
  bool lost() {
    if (!in_.overrun() && out_.size() < kMostBytes) return false;
    error_ = "the file ends inside a packet";
    return true;
  }

  // --- writing ---
  void byte(uint32_t v) { out_.push_back(static_cast<uint8_t>(v)); }
  void word(uint32_t v) {
    byte(v);
    byte(v >> 8);
  }
  void long_word(uint32_t v) {
    word(v);
    word(v >> 16);
  }
  void place(const Place& at) {
    for (const uint16_t v : at) word(v);
  }
  uint8_t pass(size_t r) {
    const uint8_t v = next(r);
    byte(v);
    return v;
  }
  void pass(size_t r, int times) {
    for (int i = 0; i < times; i++) pass(r);
  }
  bool fail(std::string why) {
    error_ = std::move(why);
    return false;
  }

  // --- players ---
  bool own_player() {
    const uint8_t back = next(row::back);
    const uint32_t from = sequence_ - back;
    const int msec = memory_.command_msec(from);
    Player p = memory_.own_start();
    if (back != 0) {
      const auto* players = memory_.players.find(from);
      const auto* entities = memory_.entities.find(from);
      if (players == nullptr || entities == nullptr || !memory_.knows_command(from))
        return fail("a packet builds on one the recording does not have");
      built_on_ = true;
      base_players_ = *players;
      base_entities_ = *entities;
      since_ = msec * back;
      if (const Player* q = find(base_players_, own_slot())) p = *q;
    }
    p.at_mask ^= next(row::own_at_mask);
    p.state_mask ^= next(row::own_state_mask);
    p.motion_mask ^= next(row::own_motion_mask);
    place_of(p, since_);
    looks_of(p);
    p.state_mask &= 0x97;
    motion_of(p);
    show(p, false);
    own_at_ = last_at_ = p.at;
    players_.push_back(p);
    return true;
  }

  uint8_t own_slot() const { return memory_.own_slot; }
  static const Player* find(const std::vector<Player>& in, int slot) {
    const auto it = std::ranges::find(in, slot, &Player::slot);
    return it == in.end() ? nullptr : &*it;
  }

  void place_of(Player& p, int ms) {
    for (size_t i = 0; i < 3; i++) p.at[i] += carried(p.speed[i], ms);
    move(p.at, p.at_mask, row::player_at);
    if (p.at_mask & 0x40) p.frame += next(row::player_frame);
    p.at_mask &= 0xbf;
  }
  // What he looks like: a model and a skin told anew, the effects by which of them turned.
  void looks_of(Player& p) {
    const auto turned = [&](int bit) { return (p.state_mask >> bit & 1) != 0; };
    p.model = turned(5) ? memory_.models[next(row::player_model)] : p.model;
    p.skin = turned(6) ? next(row::player_skin) : p.skin;
    p.effects ^= turned(7) ? next(row::player_effects) : uint8_t{0};
  }
  void motion_of(Player& p) {
    move(p.speed_rate, p.motion_mask, row::player_speed);
    for (size_t i = 0; i < 3; i++) p.speed[i] += p.speed_rate[i];
    if (p.motion_mask & 0x40) p.weapon_frame += next(row::weapon_frame);
    p.motion_mask &= 0xbf;
  }
  void command_of(Player& p) {
    const uint32_t look = p.look_mask;
    p.yaw_rate += change(look, row::yaw);
    p.yaw += p.yaw_rate;
    p.pitch_rate += change(look >> 2, row::pitch);
    p.pitch += p.pitch_rate;
    p.forward += change(look >> 4, row::forward);
    p.side += change(look >> 6, row::side);
    p.up += change(p.state_mask, row::up);
    if (p.state_mask & 0x04) p.buttons ^= next(row::buttons);
    if (p.state_mask & 0x08) p.impulse = next(row::impulse);
    if (p.state_mask & 0x10) p.command_msec += next(row::command_msec);
  }

  // The steps of one of his commands that reach nearest to when he is shown.
  int steps_to(const Player& p, int msec) const {
    const int step = p.command_msec;
    if (step == 0) return 0;
    const int short_of = msec + since_ - p.msec - step;
    return step * std::max(1, (short_of + step - 1) / step);
  }

  bool other_players() {
    bool first = true;
    while (const uint8_t step = next(row::slot_step)) {
      slot_ += step;
      if (slot_ >= kSlots) return fail("a packet names a player in no slot");
      Player p;
      if (const Player* q = find(base_players_, slot_)) {
        p = *q;
      } else {
        p.slot = slot_;
        p.at = own_at_;
        p.model = memory_.player_model;
      }
      const uint8_t msec = next(row::msec);
      if (msec & 0x80) {  // as he was
        p.msec = msec & 0x7f;
      } else {
        const int ms = steps_to(p, msec);
        p.msec = msec;
        p.at_mask ^= next(row::at_mask);
        p.look_mask ^= next(row::look_mask);
        p.state_mask ^= next(row::state_mask);
        p.motion_mask ^= next(row::motion_mask);
        place_of(p, ms);
        command_of(p);
        looks_of(p);
        p.state_mask &= 0x97;
        motion_of(p);
      }
      if (!first) byte(svc::playerinfo);
      first = false;
      show(p, true);
      players_.push_back(p);
      if (lost()) return false;
    }
    return true;
  }

  // His record as the server writes it: what is not zero, or not the usual model.
  void show(const Player& p, bool command) {
    uint32_t flags = 0;
    uint8_t told = 0;
    if (command) {
      flags |= kPfMsec;
      told = static_cast<uint8_t>((p.pitch ? kTellPitch : 0) | (p.yaw ? kTellYaw : 0) |
                                  (p.forward ? kTellForward : 0) | (p.side ? kTellSide : 0) |
                                  (p.up ? kTellUp : 0) | (p.impulse ? kTellImpulse : 0));
      if (told != 0 || p.command_msec != 0) flags |= kPfCommand;
    }
    for (size_t i = 0; i < 3; i++)
      if (p.speed[i] != 0) flags |= kPfVelocity1 << i;
    if (p.model != memory_.player_model) flags |= kPfModel;
    if (p.skin != 0) flags |= kPfSkin;
    if (p.effects != 0) flags |= kPfEffects;
    if (p.weapon_frame != 0) flags |= kPfWeaponFrame;
    if (p.motion_mask & 0x80) flags |= kPfDead;
    byte(p.slot);
    word(flags);
    place(p.at);
    byte(p.frame);
    if (command) byte(p.msec);
    if (flags & kPfCommand) {
      byte(told);
      for (const uint16_t v : {p.pitch, p.yaw, p.forward, p.side, p.up})
        if (v != 0) word(v);
      if (p.impulse != 0) byte(p.impulse);
      byte(p.command_msec);
    }
    for (const uint16_t v : p.speed)
      if (v != 0) word(v);
    if (flags & kPfModel) byte(p.model);
    if (flags & kPfSkin) byte(p.skin);
    if (flags & kPfEffects) byte(p.effects);
    if (flags & kPfWeaponFrame) byte(p.weapon_frame);
  }

  // --- entities ---
  // The fields both a new entity and a known one change the same way.
  void change_looks(Entity& e, uint32_t mask) {
    if (mask & 0x01) e.model = memory_.models[next(row::entity_model)];
    if (mask & 0x02) e.frame += next(row::entity_frame);
    if (mask & 0x04) e.colormap += next(row::entity_colormap);
    if (mask & 0x08) e.skin += next(row::entity_skin);
    if (mask & 0x10) e.effects ^= next(row::entity_effects);
  }
  void change_turn(std::array<uint8_t, 3>& turn, uint32_t mask) {
    for (size_t i = 0; i < 3; i++)
      if (mask & (0x20u << i)) turn[i] += next(kEntityTurn[i]);
  }
  void change_at(Place& at, uint32_t mask) {
    for (size_t i = 0; i < 3; i++) at[i] += change(mask >> (8 + 2 * i), kEntityAt[i]);
  }

  bool entity_list() {
    out_.back() = svc::packetentities;  // the whole list, whatever it was told as
    std::vector<Entity> list;
    size_t at = 0;  // in the list it builds on
    uint16_t number = kSlots;
    while (const uint8_t said = next(row::entity)) {
      const bool ok =
          said & 0x80 ? new_entity(said, list, at, number) : known_entity(said, list, at, number);
      if (!ok) return false;
      if (lost()) return false;
    }
    list.insert(list.end(), base_entities_.begin() + static_cast<std::ptrdiff_t>(at),
                base_entities_.end());
    for (const Entity& e : list) show(e);
    word(0);
    memory_.entities.keep(sequence_, std::move(list));
    told_entities_ = true;
    return true;
  }

  bool new_entity(uint8_t said, std::vector<Entity>& list, size_t& at, uint16_t& number) {
    uint8_t step = said & 0x3f;
    if (step == 0) {
      number += 64;
      while ((step = next(row::entity_number)) == 255 && !lost()) number += 255;
    }
    number += step;
    while (at < base_entities_.size() && base_entities_[at].number < number)
      list.push_back(base_entities_[at++]);
    if (at < base_entities_.size() && base_entities_[at].number == number)
      return fail("a packet tells an entity as new that was there");
    Entity e = memory_.first_of(number);
    if (said & 0x40) {
      uint32_t mask = next(row::entity_high) << 8;
      if (mask & 0x4000) mask |= next(row::entity_low);
      change_looks(e, mask);
      change_turn(e.turn, mask);
      change_at(e.at, mask);
    }
    list.push_back(e);
    return true;
  }

  // A run of entities as they were, then one that is gone or changed.
  bool known_entity(uint8_t said, std::vector<Entity>& list, size_t& at, uint16_t& number) {
    const bool changed = said & 0x40;
    size_t run = changed ? said & 0x1f : said;
    if (run == 0) run = size_t{32} + next(row::entity);
    if (at + run > base_entities_.size())
      return fail("a packet changes an entity the recording does not have");
    while (--run > 0) list.push_back(base_entities_[at++]);
    Entity e = base_entities_[at++];
    number = e.number;
    if (!changed) return true;
    uint32_t mask = e.mask;
    if (said & 0x20) mask ^= next(row::entity_high) << 8;
    if (mask & 0x4000) mask ^= next(row::entity_low);
    change_looks(e, mask);
    change_turn(e.turn_rate, mask);
    change_at(e.at_rate, mask);
    for (size_t i = 0; i < 3; i++) {
      e.turn[i] += e.turn_rate[i];
      e.at[i] += e.at_rate[i];
    }
    e.mask = mask & 0x3fff;
    list.push_back(e);
    return true;
  }

  // The entity as its differences from how the map began.
  void show(const Entity& e) {
    const Entity was = memory_.first_of(e.number);
    const auto bit = [](bool differs, uint32_t b) { return differs ? b : 0u; };
    uint32_t bits = bit(e.turn[0] != was.turn[0], 0x01) | bit(e.turn[2] != was.turn[2], 0x02) |
                    bit(e.model != was.model, 0x04) | bit(e.colormap != was.colormap, 0x08) |
                    bit(e.skin != was.skin, 0x10) | bit(e.effects != was.effects, 0x20) |
                    bit(e.at[0] != was.at[0], 0x200) | bit(e.at[1] != was.at[1], 0x400) |
                    bit(e.at[2] != was.at[2], 0x800) | bit(e.turn[1] != was.turn[1], 0x1000) |
                    bit(e.frame != was.frame, 0x2000);
    if (bits & 0xff) bits |= 0x8000;
    word((e.number & 0x1ffu) | (bits & 0xfe00));
    if (bits & 0x8000) byte(bits);
    if (e.model != was.model) byte(e.model);
    if (e.frame != was.frame) byte(e.frame);
    if (e.colormap != was.colormap) byte(e.colormap);
    if (e.skin != was.skin) byte(e.skin);
    if (e.effects != was.effects) byte(e.effects);
    for (size_t i = 0; i < 3; i++) {
      if (e.at[i] != was.at[i]) word(e.at[i]);
      if (e.turn[i] != was.turn[i]) byte(e.turn[i]);
    }
  }

  // --- where something happens ---
  void stand_at_player(uint16_t entity, const std::vector<Player>& among, Place& at) const {
    if (base_players_.empty()) return;
    if (const Player* p = find(among, entity - 1)) at = p->at;
  }
  static const Entity* find(const std::vector<Entity>& in, uint16_t number, bool& passed) {
    const auto it = std::ranges::lower_bound(in, number, {}, &Entity::number);
    passed = it != in.end();
    return passed && it->number == number ? &*it : nullptr;
  }

  void sound() {
    const auto channel = static_cast<uint16_t>(entity_ << 3 ^ next_word(row::sound_channel));
    entity_ = channel >> 3 & 0x1ff;
    word(channel);
    if (channel & 0x8000) pass(row::sound_volume);
    if (channel & 0x4000) pass(row::sound_fade);
    byte(memory_.sounds[next(row::sound_name)]);
    const uint8_t flags = next(row::sound_flags);
    Place at = last_at_;
    if (!(flags & 0x80) && entity_ != 0) {
      if (entity_ <= kSlots) {
        stand_at_player(entity_, flags & 0x40 ? base_players_ : players_, at);
      } else if (const auto* list = memory_.entities.find(sequence_)) {
        bool passed = false;
        const Entity* e = find(*list, entity_, passed);
        const Entity begun = memory_.first_of(entity_);
        if (e != nullptr)
          at = e->at;
        else if (passed && begun.at != Place{})
          at = begun.at;
      }
    }
    move(at, flags, row::sound_at);
    place(at);
    last_at_ = at;
  }

  void effect() {
    const uint8_t kind = pass(row::effect_kind);
    Place at = last_at_;
    const bool counted = kind == 2 || kind == 12;           // gunshot, blood
    const bool beam = kind == 5 || kind == 6 || kind == 9;  // lightning
    if (counted) pass(row::effect_count);
    if (beam) {
      const uint8_t flags = next(row::beam_flags);
      if (flags & 0x40) entity_ ^= next_word(row::other_entity);
      word(entity_);
      if (!(flags & 0x80) && entity_ != 0) {
        bool passed = false;
        if (entity_ <= kSlots)
          stand_at_player(entity_, players_, at);
        else if (const Entity* e = find(base_entities_, entity_, passed))
          at = e->at;
      }
      move(at, flags, row::sound_at);
      place(at);
    }
    move(at, 0x3f, row::effect_at);
    place(at);
    last_at_ = at;
  }

  void nails() {
    const uint32_t x = own_at_[0], y = own_at_[1];
    const int z = static_cast<int16_t>(own_at_[2]);
    // The player's own place packed as a nail's is.
    std::array<uint8_t, 6> nail = {
        static_cast<uint8_t>(x >> 4),  static_cast<uint8_t>((y & 0xf0) | x >> 12),
        static_cast<uint8_t>(y >> 8),  static_cast<uint8_t>(z >> 4),
        static_cast<uint8_t>(z >> 12), 0};
    for (int left = pass(row::nail_count); left > 0; left--)
      for (size_t i = 0; i < nail.size(); i++) byte(nail[i] += next(row::nail + i));
  }

  void damage() {
    pass(row::armour);
    pass(row::blood);
    Place at{};
    if (in_.symbol(files_.flag) != 0) {
      at = own_at_;
      move(at, 0x3f, row::damage_at);
    }
    place(at);
  }

  // --- texts ---
  void add(std::string_view s) { out_.insert(out_.end(), s.begin(), s.end()); }
  std::string_view name(uint32_t symbol) const {
    const std::string& n = memory_.names[symbol % kSlots];
    return n.empty() ? std::string_view("unnamed") : std::string_view(n);
  }

  bool text(Text kind) {
    for (;;) {
      const uint32_t s = in_.symbol(files_.pairs[kind]);
      if (s < 256) {
        byte(s);
        if (s == 0) return true;
      } else if (s < kWords[kind].first) {  // a player's name, in chat first as who says it
        const bool says = kind == kChat && s < 288;
        if (says) add("(");
        add(name(s));
        if (says) add("): ");
      } else {
        const size_t i = kWords[kind].at + (s - kWords[kind].first);
        if (i >= files_.words.size()) return fail("a text uses a word Qizmo does not have");
        add(files_.words[i]);
      }
      if (lost()) return false;
    }
  }
  // A text in plain symbols; `out_` from where it begins.
  void letters(size_t r) {
    while (pass(r) != 0 && !lost()) {
    }
  }
  std::string written(size_t from) const {  // without the zero that ends it
    return {reinterpret_cast<const char*>(out_.data()) + from, out_.size() - from - 1};
  }

  bool setting() {
    const uint8_t who = pass(row::slot);
    const size_t key = out_.size();
    if (!text(kSettingName)) return false;
    const size_t value = out_.size();
    letters(row::setting);
    if (who < kSlots && std::string_view(written(key)).substr(0, value - key - 1) == "name")
      memory_.names[who] = written(value);
    return true;
  }
  void user_info() {
    const uint8_t who = pass(row::slot);
    pass(row::user_id, 4);
    const size_t from = out_.size();
    letters(row::user_info);
    if (who < kSlots) memory_.names[who] = info_get(written(from), "name");
  }

  uint8_t next_slot(uint8_t& last) {
    last += next(row::next_slot);
    byte(last);
    return last;
  }

  // --- the messages ---
  // A message is of one of three sorts; each says whether `id` was its to read.
  enum class Read : uint8_t { not_mine, yes, damaged };
  static Read read_if(bool whole) { return whole ? Read::yes : Read::damaged; }

  bool message(uint8_t id) {
    for (const auto sort : {&Packet::as_it_is, &Packet::said, &Packet::happened})
      if (const Read r = (this->*sort)(id); r != Read::not_mine) return r == Read::yes;
    return fail("a packet holds a message Qizmo never packs");
  }

  // So many bytes, each as it is.
  Read as_it_is(uint8_t id) {
    Read r = Read::not_mine;
    for (const Bytes& b : kAsTheyAre) {
      if (b.id != id) continue;
      for (size_t i = 0; i < b.count; i++) pass(b.row + (b.one_row ? 0 : i));
      r = Read::yes;
    }
    return r;
  }

  Read said(uint8_t id) {
    const auto lines = [&](std::initializer_list<uint8_t> rows) {
      for (const uint8_t r : rows) letters(r);
      return Read::yes;
    };
    if (id == svc::print) {
      const bool chat = pass(row::print_level) == kChatLevel;
      return read_if(text(chat ? kChat : kPrint));
    }
    if (id == svc::centerprint) return read_if(text(kCentre));
    if (id == svc::stufftext) return read_if(text(kCommand));
    if (id == svc::setinfo) return read_if(setting());
    if (id == svc::serverinfo) return lines({row::server_setting, row::server_setting});
    if (id == svc::qizmo_text) return lines({row::plain});
    if (id == svc::lightstyle) {
      pass(row::plain);
      return lines({row::plain});
    }
    if (id != svc::updateuserinfo) return Read::not_mine;
    user_info();
    return Read::yes;
  }

  // What moved, sounded, hit or was hit.
  Read happened(uint8_t id) {
    if (id == svc::playerinfo) return read_if(other_players());
    if (id == svc::packetentities || id == svc::deltapacketentities) return read_if(entity_list());
    if (id == svc::updateping || id == svc::updatepl) {
      const bool ping = id == svc::updateping;
      next_slot(ping ? ping_slot_ : loss_slot_);
      pass(ping ? row::ping : row::loss);
      if (ping) pass(row::ping + 1);
      return Read::yes;
    }
    if (id == svc::muzzleflash) {
      entity_ ^= next_word(row::other_entity);
      word(entity_);
      return Read::yes;
    }
    using Event = void (Packet::*)();
    static constexpr std::array<std::pair<uint8_t, Event>, 4> kEvents = {
        {{svc::temp_entity, &Packet::effect},
         {svc::nails, &Packet::nails},
         {svc::sound, &Packet::sound},
         {svc::damage, &Packet::damage}}};
    const auto it = std::ranges::find(kEvents, id, &std::pair<uint8_t, Event>::first);
    if (it == kEvents.end()) return Read::not_mine;
    (this->*it->second)();
    return Read::yes;
  }

  SymbolReader& in_;
  const QizmoFiles& files_;
  Memory& memory_;
  const uint32_t sequence_;
  std::vector<uint8_t>& out_;
  std::string& error_;

  bool built_on_ = false, told_entities_ = false;
  int since_ = 0;  // ms of commands since the packet it builds on
  std::vector<Player> base_players_, players_;
  std::vector<Entity> base_entities_;
  Place own_at_{}, last_at_{};
  uint16_t entity_ = 0;
  uint8_t slot_ = kNoSlot, ping_slot_ = kNoSlot, loss_slot_ = kNoSlot;
};

}  // namespace

PacketEnd read_packet(SymbolReader& in, const QizmoFiles& files, Memory& memory, uint32_t sequence,
                      std::vector<uint8_t>& out, std::string& error) {
  return Packet(in, files, memory, sequence, out, error).read();
}

}  // namespace shooters_edge::net::qwz
