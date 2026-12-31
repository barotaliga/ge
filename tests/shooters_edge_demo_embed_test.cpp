// A demo's description inside the demo itself (client/demos/demo_embed.hpp): put into each game's
// own format after its ending, read back without the frames, replaced, and left out of what is
// played, packed or measured.
//
// ge:summary Tests: the metadata block in a .dem, .qwd, .dm2 and .dm_68, and none where it can't go
// ge:keywords test demo-metadata embed metadata-block ending broken-off truncated repack
// ge:skill replay shooter testing
#include "shooters_edge/client/demos/demo_embed.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "replay/metadata_block.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/client/q1_metadata.hpp"
#include "shooters_edge/games/q1/client/qw_metadata.hpp"
#include "shooters_edge/games/q2/client/q2_demo.hpp"
#include "shooters_edge/games/q2/client/q2_metadata.hpp"
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"
#include "shooters_edge/games/q3/client/q3_metadata.hpp"

namespace cl = shooters_edge::client;
namespace md = ge::replay::metadata;

namespace {

using Bytes = std::vector<uint8_t>;
using Embed = bool (*)(Bytes& file, std::string_view name, const md::Demo& demo,
                       std::string& error);

struct Kind {
  std::string name;
  Bytes demo;
  Embed embed = nullptr;
  size_t ending = 0;  // of the format's own ending
};

std::vector<Kind> kinds() {
  cl::DemoScript walk;
  walk.map = "e1m1";
  for (int i = 0; i < 20; i++) {
    walk.origins.push_back({static_cast<float>(i) * 8, 0, 24});
    walk.angles.push_back({0, 0, 0});
  }
  return {{"walk.dem", cl::write_single_demo(walk), &cl::q1_metadata_embed, 17},
          {"walk.qwd", cl::write_client_demo(walk), &cl::qw_metadata_embed, 18},
          {"padded.qwd", cl::write_client_demo(walk, 28), &cl::qw_metadata_embed, 18},
          {"walk.dm2", cl::q2_sample_recording(), &cl::q2_metadata_embed, 4},
          {"walk.dm_68", cl::q3_sample_recording(), &cl::q3_metadata_embed, 8}};
}

int frames_of(const Bytes& file, std::string& error) {
  cl::Demo d;
  if (!cl::open_demo(file, d, error)) return -1;
  int n = 0;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) n++;
  return n;
}

md::Demo titled(const std::string& title) {
  md::Demo d;
  d.game = "quake";
  d.title = title;
  d.start = "2026-12-30T22:37:33Z";
  return d;
}

}  // namespace

TEST(a_demo_with_its_description_inside_plays_as_before) {
  for (const Kind& k : kinds()) {
    std::string error;
    const int frames = frames_of(k.demo, error);
    CHECK_MSG(frames > 1 && error.empty(), k.name + ": " + error);
    Bytes file = k.demo;
    for (const char* title : {"The first", "The second, in its place"}) {
      CHECK_MSG(k.embed(file, k.name, titled(title), error), k.name + ": " + error);
      md::Demo read;
      CHECK_MSG(cl::read_demo_metadata(file, k.name, read, error), k.name + ": " + error);
      CHECK_MSG(read.title == title, k.name);
      CHECK_MSG(std::ranges::equal(cl::demo_own_bytes(file), k.demo), k.name);
      CHECK_MSG(frames_of(file, error) == frames, k.name + ": " + error);
    }
    // Packed, the demo is what it was and the replay file tells the title itself.
    Bytes ged, back;
    cl::DemoPackOptions options;
    options.name = k.name;
    CHECK_MSG(cl::pack_demo(file, ged, error, options), k.name + ": " + error);
    CHECK_MSG(cl::unpack_demo(ged, back, error) && back == k.demo, k.name + ": " + error);
    CHECK_MSG(cl::demo_self(ged).told.title == "The second, in its place", k.name);
  }
}

TEST(a_demo_without_its_ending_gets_it_first) {
  for (const Kind& k : kinds()) {
    std::string error;
    Bytes file(k.demo.begin(), k.demo.end() - static_cast<std::ptrdiff_t>(k.ending));
    const Bytes open = file;
    CHECK_MSG(k.embed(file, k.name, titled("Ended"), error), k.name + ": " + error);
    const auto own = cl::demo_own_bytes(file);
    CHECK_MSG(own.size() > open.size() && std::ranges::equal(own.first(open.size()), open), k.name);
    const Bytes ended(own.begin(), own.end());
    // What was added is an ending: nothing more is added after it.
    CHECK_MSG(k.embed(file, k.name, titled("Again"), error), k.name + ": " + error);
    CHECK_MSG(std::ranges::equal(cl::demo_own_bytes(file), ended), k.name);
    CHECK_MSG(frames_of(file, error) >= frames_of(open, error), k.name + ": " + error);
  }
}

TEST(a_demo_that_cannot_take_it_is_left_as_it_was) {
  for (const Kind& k : kinds()) {
    std::string error;
    Bytes broken(k.demo.begin(), k.demo.end() - static_cast<std::ptrdiff_t>(k.ending) - 3);
    const Bytes was = broken;
    CHECK_MSG(!k.embed(broken, k.name, titled("No"), error) && broken == was, k.name);
    CHECK_MSG(error.find("breaks off") != std::string::npos, k.name + ": " + error);
  }
  std::string error;
  Bytes mvd = cl::q1_sample_recording();
  CHECK(!cl::qw_metadata_embed(mvd, "duel.mvd", titled("No"), error) &&
        mvd == cl::q1_sample_recording());
  // More than one of the game's messages holds: words that do not pack.
  md::Demo big = titled("Big");
  uint32_t x = 1;
  std::string noise;
  for (int i = 0; i < 20000; i++) {
    x = x * 1664525 + 1013904223;
    noise += static_cast<char>('0' + (x >> 24) % 75);
  }
  big.title = noise;
  for (const Kind& k : kinds()) {
    Bytes file = k.demo;
    const bool room = k.embed != &cl::qw_metadata_embed;
    CHECK_MSG(k.embed(file, k.name, big, error) == room && (room || file == k.demo), k.name);
  }
}
