// A QUAKEWORLD CLIENT'S RECORDING (`.qwd`) CUT TO A STRETCH OF ITS TIME
// (client/demos/demo_trim.hpp).
//
// A packet names every player in it whole, but the other things are told as changes from a packet
// before (an entity list names the one it changes). So what each packet's list holds is kept as the
// recording goes by, field by field in the bytes they came in, and a list after the start that
// changes one from before it is written whole. The rest of a packet stays byte for byte.
//
// THE OPENING goes in packets of its own, numbered just below the first one kept, with the client's
// own numbering (a sequences record) after them, as a recording started in the middle of a match
// begins. How long a player has been in the game is told as an age, so it is given the time that
// went by since it was said. The server's typed lines are kept as far as the client's start needs
// them: all until the first entity list, then the server's info alone.
//
// ge:summary A QuakeWorld client recording cut to a stretch: opening packets, entity lists whole
// ge:keywords trim cut qwd qw_trim_client opening delta packet-entities sequence netchan
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_trim_test.cpp
#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <string>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/client/q1_trim.hpp"

namespace shooters_edge::client {

namespace {

using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;

constexpr size_t kRecordHead = 5;      // a record's time and type
constexpr size_t kPacketHead = 17;     // the same, a packet's length and its two sequence numbers
constexpr size_t kMostOpening = 1400;  // what a client of the time takes in one packet

enum : uint8_t {
  kDisconnect = 2,
  kStat = 3,
  kStuffText = 9,
  kServerData = 11,
  kLightStyle = 12,
  kFrags = 14,
  kSpawnStatic = 20,
  kSpawnStatic2 = 21,
  kSpawnBaseline = 22,
  kPause = 24,
  kKilledMonster = 27,
  kFoundSecret = 28,
  kStaticSound = 29,
  kIntermission = 30,
  kFinale = 31,
  kCdTrack = 32,
  kPing = 36,
  kEnterTime = 37,
  kStatLong = 38,
  kUserInfo = 40,
  kModelList = 45,
  kSoundList = 46,
  kEntities = 47,
  kDeltaEntities = 48,
  kMaxSpeed = 49,
  kEntGravity = 50,
  kSetInfo = 51,
  kServerInfo = 52,
  kLoss = 53,
  kSoundListLong = 56,
  kModelListLong = 60,
  kSpawnBaseline2 = 66,
  kStatString = 78,
  kStatFloat = 79,
};

// AN ENTITY'S CHANGE, in the bytes it came in: the bit that names each field, how long it is and
// the order they stand in. The number's low 9 bits share the first word with the flags' own.
enum : uint32_t {
  kOrigin1 = 1u << 9,
  kOrigin2 = 1u << 10,
  kOrigin3 = 1u << 11,
  kAngle2 = 1u << 12,
  kFrame = 1u << 13,
  kRemove = 1u << 14,
  kMoreBits = 1u << 15,
  kAngle1 = 1u << 0,
  kAngle3 = 1u << 1,
  kModel = 1u << 2,
  kColormap = 1u << 3,
  kSkin = 1u << 4,
  kEffects = 1u << 5,
  kEvenMore = 1u << 7,
  kScale = 1u << 16,
  kTrans = 1u << 17,
  kModelHigh = 1u << 19,
  kPlus512 = 1u << 21,
  kPlus1024 = 1u << 22,
  kYetMore = 1u << 23,
  kColourMod = 1u << 26,
};
constexpr std::array<uint32_t, 14> kOrder = {kModel,   kFrame,  kColormap, kSkin,     kEffects,
                                             kOrigin1, kAngle1, kOrigin2,  kAngle2,   kOrigin3,
                                             kAngle3,  kScale,  kTrans,    kColourMod};

// The extensions a server data names that change how long a field is.
struct Wire {
  size_t origin = 2, angle = 1;
  bool more_flags = false;
};
Wire wire_of(const Demo& d) {
  constexpr uint32_t kFloatCoords = 0x8000, kFloatOrigins = 0x1;
  Wire w;
  if ((d.ext_fte & kFloatCoords) != 0) w = {4, 2, false};
  if ((d.ext_mvd & kFloatOrigins) != 0) w.origin = 4;
  w.more_flags = d.ext_fte != 0;
  return w;
}

struct Entity {
  std::map<uint32_t, Bytes> fields;  // by the bit that names each
  uint32_t model = 0;                // the bits its model is told with (`length_of`)
};
using List = std::map<int, Entity>;

struct Packet {
  int64_t sequence = -1;
  List list;
};

// A model past 255 has the high bit beside its byte, or that bit alone and a word.
size_t length_of(uint32_t field, uint32_t bits, const Wire& w) {
  if (field == kModel && (bits & (kModel | kModelHigh)) == kModelHigh) return 2;
  if ((bits & field) == 0) return 0;
  switch (field) {
    case kOrigin1:
    case kOrigin2:
    case kOrigin3:
      return w.origin;
    case kAngle1:
    case kAngle2:
    case kAngle3:
      return w.angle;
    case kColourMod:
      return 3;
    default:
      return 1;
  }
}

// The list in `m` (its id first) over the packets before it.
List read_list(View m, const std::array<Packet, 64>& packets, const Wire& w) {
  DemoMsg in{m};
  List list;
  if (in.u8() == kDeltaEntities) list = packets[static_cast<size_t>(in.u8() & 63)].list;
  for (;;) {
    const auto word = static_cast<uint32_t>(in.u16());
    if (in.bad || word == 0) return list;
    uint32_t bits = word & ~511u;
    if ((bits & kMoreBits) != 0) bits |= static_cast<uint32_t>(in.u8());
    if (w.more_flags && (bits & kEvenMore) != 0) bits |= static_cast<uint32_t>(in.u8()) << 16;
    if (w.more_flags && (bits & kYetMore) != 0) bits |= static_cast<uint32_t>(in.u8()) << 24;
    const int number = static_cast<int>(word & 511u) + ((bits & kPlus512) != 0 ? 512 : 0) +
                       ((bits & kPlus1024) != 0 ? 1024 : 0);
    if ((bits & kRemove) != 0) {
      list.erase(number);
      continue;
    }
    Entity& e = list[number];
    for (const uint32_t field : kOrder) {
      const size_t n = length_of(field, bits, w);
      if (n == 0) continue;
      if (in.at + n > m.size()) return list;
      const View value = m.subspan(in.at, n);
      e.fields[field].assign(value.begin(), value.end());
      in.skip(n);
      if (field == kModel) e.model = bits & (kModel | kModelHigh);
    }
  }
}

// `list` as a whole one, each entity changed from its baseline.
void write_list(Bytes& out, const List& list) {
  const auto byte = [&out](uint32_t v) { out.push_back(static_cast<uint8_t>(v)); };
  byte(kEntities);
  for (const auto& [number, e] : list) {
    uint32_t bits = e.model;
    for (const auto& [field, value] : e.fields)
      if (field != kModel) bits |= field;
    if ((number & 512) != 0) bits |= kPlus512;
    if ((number & 1024) != 0) bits |= kPlus1024;
    if (bits >> 24 != 0) bits |= kYetMore;
    if (bits >> 16 != 0) bits |= kEvenMore;
    if ((bits & 255u) != 0) bits |= kMoreBits;
    const uint32_t word = (static_cast<uint32_t>(number) & 511u) | (bits & 0xFE00u);
    byte(word);
    byte(word >> 8);
    if ((bits & kMoreBits) != 0) byte(bits);
    if ((bits & kEvenMore) != 0) byte(bits >> 16);
    if ((bits & kYetMore) != 0) byte(bits >> 24);
    for (const uint32_t field : kOrder)
      if (const auto value = e.fields.find(field); value != e.fields.end())
        out.insert(out.end(), value->second.begin(), value->second.end());
  }
  byte(0);
  byte(0);
}

// One message said before the stretch; `now_s` when, `listed` once an entity list has come.
struct Heard {
  LastWords words;
  std::map<int, double> entered;  // when each slot's player came into the game
  bool listed = false;

  void hear(View m, double now_s) {
    const int id = m[0];
    const std::string about = std::to_string(id);
    switch (id) {
      case kServerData:
        words.clear();
        entered.clear();
        listed = false;
        words.say("", m);
        break;
      case kStat:
      case kStatLong:
        words.say("stat " + std::to_string(m[1]), m);
        break;
      case kLightStyle:
      case kFrags:
      case kPing:
      case kLoss:
      case kStatString:
      case kStatFloat:
        words.say(about + ' ' + std::to_string(m[1]), m);
        break;
      case kPause:
      case kIntermission:
      case kFinale:
      case kCdTrack:
      case kMaxSpeed:
      case kEntGravity:
        words.say(about, m);
        break;
      case kEnterTime: {
        float ago = 0;
        std::memcpy(&ago, m.data() + 2, 4);
        entered[m[1]] = now_s - static_cast<double>(ago);
        break;
      }
      case kUserInfo:  // a new line of a slot's: the keys changed in the old one are in it
        for (const std::string& key : changed[m[1]]) words.drop(key);
        changed[m[1]].clear();
        words.say(about + ' ' + std::to_string(m[1]), m);
        break;
      case kSetInfo:
      case kServerInfo: {
        DemoMsg in{m};
        in.u8();
        const int slot = id == kSetInfo ? in.u8() : -1;
        const std::string key = about + ' ' + std::to_string(slot) + ' ' + in.str();
        if (slot >= 0) changed[slot].push_back(key);
        words.say(key, m);
        break;
      }
      case kStuffText: {
        const std::string text(m.begin() + 1, m.end() - 1);
        if (!listed || text.starts_with("fullserverinfo")) words.say("", m);
        break;
      }
      case kEntities:
      case kDeltaEntities:
        listed = true;
        break;
      case kSpawnStatic:
      case kSpawnStatic2:
      case kSpawnBaseline:
      case kSpawnBaseline2:
      case kKilledMonster:
      case kFoundSecret:
      case kStaticSound:
      case kModelList:
      case kModelListLong:
      case kSoundList:
      case kSoundListLong:
        words.say("", m);
        break;
      default:
        break;  // of its moment alone, or in every packet
    }
  }

  // The ages as they are at `now_s`.
  void age(double now_s) {
    for (const auto& [slot, since] : entered) {
      std::array<uint8_t, 6> m{kEnterTime, static_cast<uint8_t>(slot)};
      const auto ago = static_cast<float>(now_s - since);
      std::memcpy(m.data() + 2, &ago, 4);
      words.say("", m);
    }
  }

 private:
  std::map<int, std::vector<std::string>> changed;  // a slot's keys told since its last line
};

void put_long(Bytes& out, uint32_t v) {
  for (int k = 0; k < 4; k++) out.push_back(static_cast<uint8_t>(v >> (8 * k)));
}
void put_packet(Bytes& out, View time, uint32_t sequence, uint32_t acknowledged,
                const Bytes& body) {
  out.insert(out.end(), time.begin(), time.end());
  out.push_back(1);
  put_long(out, static_cast<uint32_t>(body.size() + 8));
  put_long(out, sequence);
  put_long(out, acknowledged);
  out.insert(out.end(), body.begin(), body.end());
}

}  // namespace

bool qw_trim_client(const std::vector<uint8_t>& recording, const TrimRange& range,
                    std::vector<uint8_t>& out, std::string& error) {
  Demo d;
  if (!open_demo(recording, d, error)) return false;
  const View bytes(d.bytes);
  // A voice recording's own header was taken off as it opened.
  out.assign(recording.begin(),
             recording.begin() + (d.state.voice_format ? std::ptrdiff_t{kVoiceHeader} : 0));
  Heard heard;
  std::array<Packet, 64> packets;
  std::vector<DemoSpan> spans;
  d.spans = &spans;
  uint32_t kept_from = 0;  // the first packet kept
  size_t last = 0;
  for (int64_t frame = 0; frame <= range.last; frame++) {
    size_t at = d.pos;  // of the packet's body, once found
    const size_t before = d.pos;
    const int64_t outgoing = d.outgoing;
    spans.clear();
    if (next_frame(d, error) != DemoRead::frame) return false;
    const Wire wire = wire_of(d);
    // The packet is the last record read; the commands and sequences before it go with it.
    size_t record = before;
    while (record < d.pos) {
      at = record;
      const int type = bytes[record + 4];
      if (type == 1) {
        uint32_t n = 0;
        std::memcpy(&n, bytes.data() + record + kRecordHead, 4);
        record += kRecordHead + 4 + n;
      } else {
        record += kRecordHead + (type == 2 ? 8 : static_cast<size_t>(d.cmd_size) + 12);
      }
    }
    const View packet = bytes.subspan(at, d.pos - at);
    const View body = packet.subspan(kPacketHead);
    const bool kept = frame >= range.first;
    if (frame == range.first) {
      kept_from = d.incoming;
      if (frame > 0) {
        heard.age(d.state.time);
        const std::vector<Bytes> blocks = heard.words.blocks(kMostOpening);
        auto sequence = kept_from - static_cast<uint32_t>(blocks.size());
        const View time = packet.first(4);
        const auto acknowledged = static_cast<uint32_t>(d.state.acked);
        for (const Bytes& b : blocks) put_packet(out, time, sequence++, acknowledged, b);
        if (outgoing >= 0) {
          out.insert(out.end(), time.begin(), time.end());
          out.push_back(2);
          put_long(out, static_cast<uint32_t>(outgoing));
          put_long(out, kept_from - 1);
        }
      }
    }
    // The packet again, a list that changes one from before the start written whole.
    Bytes again;
    bool changed = false;
    for (const DemoSpan& s : spans) {
      const View m = body.subspan(s.at, s.end - s.at);
      if (!kept) heard.hear(m, d.state.time);
      if (s.id != kEntities && s.id != kDeltaEntities) {
        if (kept) again.insert(again.end(), m.begin(), m.end());
        continue;
      }
      List list = read_list(m, packets, wire);
      const bool from_before = kept && range.first > 0 && s.id == kDeltaEntities &&
                               packets[m[1] & 63].sequence < int64_t{kept_from};
      if (from_before) {
        write_list(again, list);
        changed = true;
      } else if (kept) {
        again.insert(again.end(), m.begin(), m.end());
      }
      packets[d.incoming & 63] = {int64_t{d.incoming}, std::move(list)};
    }
    if (kept) {
      out.insert(out.end(), bytes.begin() + static_cast<std::ptrdiff_t>(before),
                 bytes.begin() + static_cast<std::ptrdiff_t>(at));
      if (changed) {
        out.insert(out.end(), packet.begin(), packet.begin() + kRecordHead);
        put_long(out, static_cast<uint32_t>(again.size() + 8));
        out.insert(out.end(), packet.begin() + kRecordHead + 4, packet.begin() + kPacketHead);
        out.insert(out.end(), again.begin(), again.end());
      } else {
        out.insert(out.end(), packet.begin(), packet.end());
      }
    }
    last = at;
  }
  Bytes end{kDisconnect};
  for (const char c : std::string_view("EndOfDemo")) end.push_back(static_cast<uint8_t>(c));
  end.push_back(0);
  put_packet(out, bytes.subspan(last, 4), d.incoming + 1, static_cast<uint32_t>(d.state.acked),
             end);
  return true;
}

}  // namespace shooters_edge::client
