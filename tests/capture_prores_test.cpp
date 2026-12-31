// ProRes for an editor's film (engine/capture/prores.hpp): the planes it takes, the film's file
// around its packets, and on a Mac the system's encoder itself.
//
// ge:summary Tests: 10-bit planes of known colours, a ProRes .mov's boxes, the Mac's encoder
// ge:keywords test prores ten_bit_planes apch apcn ap4h mov videotoolbox
// ge:skill replay testing
// ge:test tests/capture_prores_test.cpp
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "capture/editor_mov.hpp"
#include "check.hpp"

namespace gc = ge::capture;
namespace gl = ge::lab;

TEST(ten_bit_planes_of_known_colours) {
  gl::Picture p = gl::create_picture(6, 2, {255, 255, 255});
  std::vector<uint16_t> l(12), c(12);
  gc::ten_bit_planes(p, true, l.data(), 6, c.data(), 6);
  CHECK(l[0] >> 6 == 940 && c[0] >> 6 == 512 && c[1] >> 6 == 512);
  p = gl::create_picture(6, 2, {0, 0, 0});
  gc::ten_bit_planes(p, true, l.data(), 6, c.data(), 6);
  CHECK(l[11] >> 6 == 64 && c[10] >> 6 == 512);
  // Full red in BT.709: light 250, colours 409 and 960.
  gl::set_pixel(p, 2, 0, {255, 0, 0});
  std::vector<uint16_t> whole(24);
  gc::ten_bit_planes(p, false, l.data(), 6, whole.data(), 12);
  CHECK(l[2] >> 6 == 250 && whole[4] >> 6 == 409 && whole[5] >> 6 == 960);
  gc::ten_bit_planes(p, true, l.data(), 6, c.data(), 6);
  CHECK(c[3] >> 6 == 736);  // half of it: its neighbours have none
  CHECK(c[1] >> 6 == 512);
}

TEST(the_film_round_its_packets) {
  gc::EditorMovOptions o;
  o.width = 64, o.height = 36, o.fps = 30;
  o.stems = {"Voices"};
  o.prores = gc::ProRes::k422Hq;
  o.coder = [](const gl::Picture&, std::vector<uint8_t>& out, std::string&) {
    out.insert(out.end(), 100, uint8_t{7});
    return true;
  };
  gc::EditorMov mov;
  std::string error;
  CHECK(mov.open("", o, error));
  const gl::Picture p = gl::create_picture(64, 36, {9, 9, 9});
  for (int i = 0; i < 3; i++) CHECK(mov.frame(p, error));
  CHECK(mov.close(error));
  const std::string bytes(mov.bytes().begin(), mov.bytes().end());
  const size_t at = bytes.find("apch");
  CHECK(at != bytes.npos && bytes.find("rle ") == bytes.npos);
  CHECK(bytes.find("\x13"
                   "Apple ProRes 422 HQ") == at + 46);
  CHECK(bytes.find("fiel") != bytes.npos);
  CHECK(gc::editor_mov_bytes(o, 60) < 20'000'000);
}

TEST(the_machines_own_encoder_or_its_absence) {
  gc::ProResEncoder e;
  std::string error;
  if (gc::prores_encoder_name().empty()) {
    CHECK(!e.open(gc::ProRes::k422Hq, 320, 240, 30, error));
    CHECK(error.find("Mac") != error.npos);
    return;
  }
  for (const gc::ProRes kind : {gc::ProRes::k422, gc::ProRes::k422Hq, gc::ProRes::k4444}) {
    gc::ProResEncoder own;
    CHECK(own.open(kind, 320, 240, 30, error));
    gl::Picture p = gl::create_picture(320, 240, {40, 60, 80});
    for (int k = 0; k < 3; k++) {
      gl::fill_rect(p, 20 + k * 30, 40, 60, 60, {220, 120, 40});
      std::vector<uint8_t> packet;
      CHECK(own.encode(p, packet, error));
      // A frame begins with its size and `icpf` (RDD 36).
      CHECK(packet.size() > 1000 && std::equal(packet.begin() + 4, packet.begin() + 8, "icpf"));
    }
  }
}
