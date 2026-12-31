// A SINGLE-PLAYER DEMO (`.dem`) CUT TO A STRETCH OF ITS TIME (client/demos/demo_trim.hpp).
//
// Every block of this protocol tells the whole of what is seen (an entity's fields from its
// baseline, never from the block before), so a cut starts on any of them. What came before it is
// told once, ahead of it: the level's start with its lists and baselines, and of everything said
// since, the last word on each thing (a player's name, frags and colours, a light's pattern, a
// status number), and every monster killed and secret found, which are counted as they come. What
// was seen and heard then is left out.
//
// THE CLOCK is the server's and stays as it was: the opening is given the time of the first block
// kept, so the demo starts there.
//
// ge:summary A single-player demo cut to a stretch: its level's start and last words, then blocks
// ge:keywords trim cut dem q1_trim_single opening signon last-word replay-merge
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_trim_test.cpp
#include <array>
#include <cstring>
#include <string>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/client/q1_trim.hpp"

namespace shooters_edge::client {

namespace {

constexpr size_t kHead = 16;         // a block's length and view angles
constexpr size_t kMostBlock = 7900;  // what a client of the time takes in one block

// The protocol's messages, as far as a cut tells them apart.
enum : uint8_t {
  kDisconnect = 2,
  kUpdateStat = 3,
  kSetView = 5,
  kTime = 7,
  kServerInfo = 11,
  kLightStyle = 12,
  kUpdateName = 13,
  kUpdateFrags = 14,
  kUpdateColors = 17,
  kSpawnStatic = 20,
  kSpawnBaseline = 22,
  kSetPause = 24,
  kSignonNum = 25,
  kKilledMonster = 27,
  kFoundSecret = 28,
  kSpawnStaticSound = 29,
  kIntermission = 30,
  kFinale = 31,
  kCdTrack = 32,
  kSkybox = 37,
  kFog = 41,
  kSpawnBaseline2 = 42,
  kSpawnStatic2 = 43,
  kSpawnStaticSound2 = 44,
};

using Bytes = std::vector<uint8_t>;

// One message said before the stretch.
void hear(LastWords& words, std::span<const uint8_t> m) {
  const int id = m[0];
  const std::string about = std::to_string(id);
  switch (id) {
    case kServerInfo:
      words.clear();
      words.say("", m);
      break;
    case kUpdateStat:
    case kLightStyle:
    case kUpdateName:
    case kUpdateFrags:
    case kUpdateColors:
      words.say(about + ' ' + std::to_string(m[1]), m);
      break;
    case kSetView:
    case kSetPause:
    case kCdTrack:
    case kSkybox:
    case kFog:
      words.say(about, m);
      break;
    case kSpawnStatic:
    case kSpawnStatic2:
    case kSpawnBaseline:
    case kSpawnBaseline2:
    case kSpawnStaticSound:
    case kSpawnStaticSound2:
    case kSignonNum:
    case kKilledMonster:
    case kFoundSecret:
    case kIntermission:
    case kFinale:
      words.say("", m);
      break;
    default:
      break;  // of its moment alone, or in every block
  }
}

void put_block(Bytes& out, const Bytes& body, std::span<const uint8_t> view) {
  const auto n = static_cast<uint32_t>(body.size());
  for (int k = 0; k < 4; k++) out.push_back(static_cast<uint8_t>(n >> (8 * k)));
  out.insert(out.end(), view.begin(), view.end());
  out.insert(out.end(), body.begin(), body.end());
}

}  // namespace

bool q1_trim_single(const std::vector<uint8_t>& recording, const TrimRange& range,
                    std::vector<uint8_t>& out, std::string& error) {
  Demo d;
  if (!open_demo(recording, d, error)) return false;
  const std::span<const uint8_t> bytes(d.bytes);
  out.assign(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(d.pos));  // the track
  LastWords words;
  std::vector<DemoSpan> spans;
  d.spans = &spans;
  for (int64_t frame = 0; frame < range.first; frame++) {
    const size_t body = d.pos + kHead;
    spans.clear();
    if (next_frame(d, error) != DemoRead::frame) return false;
    for (const DemoSpan& s : spans) hear(words, bytes.subspan(body + s.at, s.end - s.at));
  }
  d.spans = nullptr;
  const size_t from = d.pos;
  size_t last = from;
  for (int64_t frame = range.first; frame <= range.last; frame++) {
    last = d.pos;
    if (next_frame(d, error) != DemoRead::frame) return false;
  }
  if (range.first > 0) {
    std::array<uint8_t, 5> clock{kTime};
    const auto at = static_cast<float>(range.clock_s);
    std::memcpy(clock.data() + 1, &at, 4);
    for (Bytes& body : words.blocks(kMostBlock)) {
      body.insert(body.end(), clock.begin(), clock.end());
      put_block(out, body, bytes.subspan(from + 4, kHead - 4));
    }
  }
  out.insert(out.end(), bytes.begin() + static_cast<std::ptrdiff_t>(from),
             bytes.begin() + static_cast<std::ptrdiff_t>(d.pos));
  put_block(out, {kDisconnect}, bytes.subspan(last + 4, kHead - 4));
  return true;
}

}  // namespace shooters_edge::client
