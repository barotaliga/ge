// games/q1/client/q1_demo_single.cpp's larger limits: single-player demos of protocols 666 and 999
// written by hand and read frame by frame. 666: a second baseline form with a word's model and
// alpha, an entity update run on to its third byte (alpha, scale, the model's and frame's high
// bytes, the next step's time), the status's high bytes, a sound by a word, the skybox and fog
// messages. 999: the flags word's coordinates (sixteenths in an i32, or floats) and angles (a
// short, or a float). Protocol 15's older transparency and its items word sent with its bit clear,
// and a protocol extension's marker refused.
//
// ge:summary Test: single-player demos of protocols 666 and 999 read frame by frame
// ge:keywords test single-player dem protocol-666 protocol-999 larger-limits alpha scale
// ge:keywords wide-coordinates baseline2 clientdata skybox fog transparency
// ge:skill shooter replay
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge_demo_single_fixture.hpp"

// It stages Quake's files: the test goes with Quake's module.
// needs-module: shooters_edge/games/q1

namespace cl = shooters_edge::client;

namespace {

using demo_single_fixture::block;
using demo_single_fixture::Bytes;
using demo_single_fixture::larger_limits_demo;
using demo_single_fixture::Wire;

struct Frame {
  cl::DemoState s;
};

std::vector<Frame> read_all(const std::vector<uint8_t>& file, std::string& error,
                            cl::DemoRead& last) {
  cl::Demo d;
  std::vector<Frame> out;
  if (!cl::open_demo(file, d, error)) {
    last = cl::DemoRead::error;
    return out;
  }
  for (;;) {
    last = cl::next_frame(d, error);
    if (last != cl::DemoRead::frame) break;
    out.push_back({d.state});
  }
  return out;
}

}  // namespace

TEST(a_protocol_666_demo_reads_its_wider_fields) {
  std::string error;
  cl::DemoRead last{};
  const std::vector<Frame> frames = read_all(larger_limits_demo({666, 0}), error, last);
  CHECK_MSG(last == cl::DemoRead::end, error);
  CHECK(frames.size() == 4);  // the signon, then three
  const cl::DemoState& s = frames.back().s;
  CHECK(s.protocol == 666);
  CHECK(s.map == "bighall");
  CHECK(s.models.size() == 301 && s.models[300] == "progs/thing300.mdl");
  CHECK(s.entities.size() > 300 && s.entities[300].present);
  const cl::DemoEntity& e = s.entities[300];
  CHECK(e.model == 300);
  CHECK(e.alpha == 127.0f / 254.0f);  // the baseline's, kept by the update
  CHECK(e.scale == 2.0f);
  CHECK(e.origin.x == 3000.0f && e.origin.y == -200.0f && e.origin.z == 64.0f);
  CHECK(s.stats[cl::kStatArmour] == 300);
  CHECK(s.velocity_read && s.velocity.x == 288 && s.velocity.y == 0);  // the clientdata's
  CHECK(s.stats[cl::kStatShells] == 500);
  CHECK(s.stats[cl::kStatWeapon] == 301);
  CHECK(s.stats[cl::kStatHealth] == 88);
  CHECK(s.started.size() == 1 && s.started[0].sound == 1 && s.started[0].entity == 300 &&
        s.started[0].channel == 3);
}

TEST(a_protocol_999_demo_reads_its_coordinates_and_angles_as_its_flags_say) {
  // Sixteenths in an i32 and short angles (130), then floats for both (16 and 4).
  for (const uint32_t flags : {130u, 20u}) {
    std::string error;
    cl::DemoRead last{};
    const std::vector<Frame> frames = read_all(larger_limits_demo({999, flags}), error, last);
    CHECK_MSG(last == cl::DemoRead::end, error);
    CHECK(frames.size() == 4);
    const cl::DemoState& s = frames.back().s;
    CHECK(s.protocol == 999);
    const cl::DemoEntity& e = s.entities[300];
    CHECK_MSG(e.origin.x == 9002.0f && e.origin.y == -200.0f, std::to_string(e.origin.x));
    CHECK(e.model == 300 && e.scale == 2.0f);
    CHECK(s.entities[1].origin.x == 4020.0f);
    CHECK(s.started[0].origin.z == 300.0f);
    CHECK(s.angles.y == 90.0f);  // the block's own
  }
}

TEST(protocol_15_s_older_transparency_reads_as_an_alpha) {
  std::vector<uint8_t> file = {'-', '1', '\n'};
  Bytes w{{15, 0}, {}};
  w.u8(11);
  w.i32(15);
  w.u8(1);
  w.u8(0);
  w.text("Hall");
  w.text("maps/hall.bsp");
  w.text("progs/glass.mdl");
  w.text("");
  w.text("");
  // Entity 2 with the older transparency: mode 2, alpha 0.25, a glow.
  w.u8(0x80 | 1);
  w.u8(1 << (15 - 8));
  w.u8(2);
  w.f32(2.0f);
  w.f32(0.25f);
  w.f32(1.0f);
  block(file, w);
  Bytes end{{15, 0}, {}};
  end.u8(2);
  block(file, end);
  std::string error;
  cl::DemoRead last{};
  const std::vector<Frame> frames = read_all(file, error, last);
  CHECK_MSG(last == cl::DemoRead::end, error);
  CHECK(frames.size() == 1 && frames[0].s.entities[2].alpha == 0.25f);
}

TEST(protocol_15_s_items_word_is_read_even_when_its_bit_is_clear) {
  // Scourge of Armagon's recordings send the status with only the weapon's bit, and the items
  // word anyway; a message read after it must start where it does.
  std::vector<uint8_t> file = {'-', '1', '\n'};
  Bytes w{{15, 0}, {}};
  w.u8(11);
  w.i32(15);
  w.u8(1);
  w.u8(0);
  w.text("Hall");
  w.text("maps/hall.bsp");
  w.text("");
  w.text("");
  w.u8(15);
  w.u16(1 << 14);  // the weapon's bit alone
  w.i32(0x1101);   // the items word all the same
  w.u8(7);         // the weapon
  w.u16(100);      // health
  for (const int v : {25, 25, 0, 0, 0, 1}) w.u8(v);
  w.u8(25);  // the signon after it
  w.u8(3);
  block(file, w);
  Bytes end{{15, 0}, {}};
  end.u8(2);
  block(file, end);
  std::string error;
  cl::DemoRead last{};
  const std::vector<Frame> frames = read_all(file, error, last);
  CHECK_MSG(last == cl::DemoRead::end, error);
  CHECK(frames.size() == 1);
  const cl::DemoState& s = frames[0].s;
  CHECK(s.stats[cl::kStatItems] == 0x1101 && s.stats[cl::kStatWeapon] == 7);
  CHECK(s.stats[cl::kStatHealth] == 100 && s.stats[cl::kStatShells] == 25);
}

TEST(a_protocol_extension_s_marker_is_refused_in_words) {
  std::vector<uint8_t> file = {'-', '1', '\n'};
  Bytes w{{15, 0}, {}};
  w.u8(11);
  w.i32(0x32455446);
  w.i32(0);
  block(file, w);
  std::string error;
  cl::DemoRead last{};
  read_all(file, error, last);
  CHECK(last == cl::DemoRead::error);
  CHECK_MSG(error.find("extension") != std::string::npos, error);
}

TEST(a_level_s_title_and_its_end_are_kept_for_the_screens_over_it) {
  // The server data names the level's title (the scores key's strip); the intermission marks the
  // level's end at the clock it came on, so the intermission's figures are drawn over the demo.
  std::vector<uint8_t> file = {'-', '1', '\n'};
  Bytes w{{15, 0}, {}};
  w.u8(11);
  w.i32(15);
  w.u8(1);
  w.u8(0);
  w.text("the Grey Hall");
  w.text("maps/hall.bsp");
  w.text("");
  w.text("");
  w.u8(25);  // the signon
  w.u8(3);
  w.u8(7);  // the clock
  w.f32(42.0f);
  w.u8(30);  // the intermission
  block(file, w);
  Bytes end{{15, 0}, {}};
  end.u8(2);
  block(file, end);
  std::string error;
  cl::DemoRead last{};
  const std::vector<Frame> frames = read_all(file, error, last);
  CHECK_MSG(last == cl::DemoRead::end, error);
  CHECK(frames.size() == 1);
  const cl::DemoState& s = frames[0].s;
  CHECK(s.title == "the Grey Hall");
  CHECK(s.intermission && s.ended_at == 42.0);
}
