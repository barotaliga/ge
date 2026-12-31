// Quake III Arena's recording read (games/q3/client/q3_demo_dm68.hpp) off the scripted one
// (q3_demo_script.hpp): every snapshot the script wrote comes back, its digest held; messages
// lost on the way leave the rest readable; a file cut inside a block plays up to the cut; a block
// that is no message is refused with its place; and what opens as a recording is told from what
// does not.
//
// ge:summary Test: Quake III Arena's recording read block by block off the scripted fixture
// ge:keywords test q3 demo dm_68 fixture facts digest cut truncated lost-message is_q3_demo
// ge:skill shooter replay net testing
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;

TEST(the_scripted_recording_reads_whole) {
  const std::vector<uint8_t> file = cl::write_q3_demo({});
  CHECK(cl::is_q3_demo(file));
  cl::Q3DemoFacts facts;
  std::string error;
  CHECK_MSG(cl::q3_demo_facts(file, facts, error), error.c_str());
  CHECK(facts.map == "q3dm17" && facts.client == 0);
  CHECK(facts.messages == 201 && facts.game_states == 1);
  CHECK(facts.snapshots == 200 && facts.unusable == 0 && !facts.cut);
  CHECK(facts.commands == 10);
  CHECK(facts.first_time == 10000 && facts.last_time == 10000 + 199 * 50);
  CHECK(facts.most_entities == 6);
  // Held: the script's world as the reader hands it back. A change of the script or of a record's
  // layout moves it; a change of the wire alone must not.
  CHECK_MSG(facts.digest == 0xaffaaf4977595e0eull,
            ("digest " + std::to_string(facts.digest)).c_str());
}

TEST(what_is_read_is_what_was_written) {
  // The same world reached by another road (every snapshot whole, or deltas past losses) reads
  // to the same snapshots: the digest covers what a snapshot holds, never how it came.
  cl::Q3DemoFacts plain, whole;
  std::string error;
  cl::Q3DemoScript script;
  CHECK(cl::q3_demo_facts(cl::write_q3_demo(script), plain, error));
  script.whole_every = 1;
  const std::vector<uint8_t> big = cl::write_q3_demo(script);
  CHECK(cl::q3_demo_facts(big, whole, error));
  CHECK(whole.digest == plain.digest && whole.snapshots == 200);
  // What the deltas save.
  CHECK(big.size() > cl::write_q3_demo({}).size() * 3 / 2);
}

TEST(lost_messages_leave_the_rest_readable) {
  cl::Q3DemoScript script;
  script.lose_every = 7;
  cl::Q3DemoFacts facts;
  std::string error;
  CHECK_MSG(cl::q3_demo_facts(cl::write_q3_demo(script), facts, error), error.c_str());
  CHECK(facts.snapshots == 200 - 28 && facts.unusable == 0);
  CHECK(facts.messages == 1 + 200 - 28);
}

TEST(every_message_is_written_again_to_its_own_bytes) {
  // The reader's stream holds enough to write each message again; our writer made them, so each
  // must come out as it lies in the file (but the byte past its bits, when they end on an edge).
  cl::Q3DemoScript script;
  script.lose_every = 9;
  script.whole_every = 50;
  const std::vector<uint8_t> file = cl::write_q3_demo(script);
  cl::Q3DemoReader d;
  d.file = file;
  std::string error;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  int same = 0, all = 0;
  for (size_t at = 0; cl::q3_demo_next(d, error) == cl::Q3DemoRead::message; at = d.at, all++) {
    ge::gen3::BitWriter w{buffer};
    CHECK(cn::q3_rewrite_server_message(d.stream, d.news, w));
    CHECK(d.news.unchanged_sends == 0);
    if (w.size() == d.message_bytes &&
        std::equal(buffer.begin(), buffer.begin() + ptrdiff_t((w.bit + 7) / 8),
                   file.begin() + ptrdiff_t(at + 8)))
      same++;
  }
  CHECK(all == 1 + 200 - 22 && same == all);
}

TEST(a_cut_recording_plays_up_to_the_cut) {
  std::vector<uint8_t> file = cl::write_q3_demo({});
  cl::Q3DemoFacts whole, cut;
  std::string error;
  CHECK(cl::q3_demo_facts(file, whole, error));
  file.resize(file.size() / 2);
  CHECK(cl::is_q3_demo(file));
  CHECK_MSG(cl::q3_demo_facts(file, cut, error), error.c_str());
  CHECK(cut.cut && cut.snapshots > 50 && cut.snapshots < whole.snapshots);
  // With no end mark but whole blocks, it simply ends.
  std::vector<uint8_t> unmarked = cl::write_q3_demo({});
  unmarked.resize(unmarked.size() - 8);
  cl::Q3DemoFacts facts;
  CHECK(cl::q3_demo_facts(unmarked, facts, error));
  CHECK(!facts.cut && facts.digest == whole.digest);
}

TEST(a_block_that_is_no_message_is_refused_with_its_place) {
  std::vector<uint8_t> file = cl::write_q3_demo({});
  // The second block's length made absurd.
  cl::Q3DemoReader d;
  d.file = file;
  std::string error;
  CHECK(cl::q3_demo_next(d, error) == cl::Q3DemoRead::message);
  const size_t second = d.at;
  file[second + 6] = 0x7F;
  cl::Q3DemoFacts facts;
  CHECK(!cl::q3_demo_facts(file, facts, error));
  CHECK(error.find("block 1 at byte " + std::to_string(second)) != std::string::npos);
  CHECK(error.find("damaged") != std::string::npos);
  // A block whose bytes are not a message.
  file = cl::write_q3_demo({});
  for (size_t i = second + 12; i < second + 40; i++) file[i] = 0xFF;
  CHECK(!cl::q3_demo_facts(file, facts, error));
  CHECK(error.find("block 1") != std::string::npos);
}

TEST(what_opens_as_a_recording) {
  const std::vector<uint8_t> file = cl::write_q3_demo({});
  CHECK(cl::is_q3_demo(std::span<const uint8_t>(file).first(64)));  // still arriving
  CHECK(!cl::is_q3_demo(std::span<const uint8_t>(file).first(7)));
  // Another game's of the same shape is told by the protocol its server names.
  CHECK(ge::gen3::demo_protocol(file) == 68);
  CHECK(cl::is_q3_demo(cl::write_q3_demo({.protocol = 66})));
  CHECK(cl::is_q3_demo(cl::write_q3_demo({.protocol = 0})));
  CHECK(!cl::is_q3_demo(cl::write_q3_demo({.protocol = 60})));
  std::vector<uint8_t> zeros(256, 0);
  CHECK(!cl::is_q3_demo(zeros));
  std::vector<uint8_t> text(256, 'a');
  CHECK(!cl::is_q3_demo(text));
  // A first block that holds a snapshot and no game state is not one.
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  ge::gen3::BitWriter w{buffer};
  w.write_long(0);
  w.write_byte(ge::gen3::kSvcNop);
  w.write_byte(ge::gen3::kSvcEnd);
  std::vector<uint8_t> other;
  cl::q3_demo_append(other, 1, {buffer.data(), w.size()});
  CHECK(!cl::is_q3_demo(other));
}

}  // namespace
