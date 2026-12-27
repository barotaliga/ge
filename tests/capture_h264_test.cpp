// H.264 and HEVC bitstreams as a file carries them (engine/capture/annexb.hpp) and H.264's headers
// written bit by bit (h264_headers.hpp): the start codes walked, the packet's lengths, the
// parameter sets kept out of it, avcC and hvcC built and read back, the Exp-Golomb numbers and
// the emulation prevention bytes as the standard spells them, the level a size, a rate and a
// bitrate need, and a cropped size in the parameter set.
//
// ge:summary Tests: Annex B to packets, avcC and hvcC records, H.264's headers bit by bit
// ge:keywords test h264 hevc annex-b avcc hvcc nal sps pps slice-header exp-golomb level
// ge:skill replay testing
// ge:test tests/capture_h264_test.cpp
#include <cstdint>
#include <vector>

#include "capture/annexb.hpp"
#include "capture/h264_headers.hpp"
#include "check.hpp"

namespace gc = ge::capture;
using Bytes = std::vector<uint8_t>;

TEST(annex_b_is_walked_by_its_start_codes_and_packed_by_length) {
  // An access unit delimiter, SPS, PPS, an IDR slice behind a 3-byte code, trailing zeros.
  const Bytes in = {0, 0, 0, 1,    0x09, 0xF0, 0, 0, 0,    1, 0x67, 100, 0, 31, 7, 0,
                    0, 0, 1, 0x68, 0xEE, 0,    0, 1, 0x65, 1, 2,    3,   0, 0,  0};
  const auto units = gc::nal_units(in);
  CHECK(units.size() == 4);
  if (units.size() != 4) return;
  CHECK(units[3].size() == 4 && units[3][0] == 0x65);  // the padding is not the slice's
  Bytes packet;
  CHECK(gc::to_track(gc::PlatformCodec::kH264, in, packet));
  CHECK((packet == Bytes{0, 0, 0, 4, 0x65, 1, 2, 3}));  // the sets and the delimiter left out
  CHECK((gc::track_to_annex_b(packet) == Bytes{0, 0, 0, 1, 0x65, 1, 2, 3}));
  CHECK(gc::track_to_annex_b(Bytes{0, 0, 0, 9, 1}).empty());  // a length past the end
  gc::ParameterSets sets;
  CHECK(!sets.complete(gc::PlatformCodec::kH264));
  CHECK(sets.record(gc::PlatformCodec::kH264).empty());
  sets.take(gc::PlatformCodec::kH264, in);
  const Bytes avcc = sets.record(gc::PlatformCodec::kH264);
  CHECK((avcc == Bytes{1,  100, 0, 31, 0xFF, 0xE1, 0,    5,    0x67, 100,  0,
                       31, 7,   1, 0,  2,    0x68, 0xEE, 0xFD, 0xF8, 0xF8, 0}));
  CHECK((gc::record_to_annex_b(gc::PlatformCodec::kH264, avcc) ==
         Bytes{0, 0, 0, 1, 0x67, 100, 0, 31, 7, 0, 0, 0, 1, 0x68, 0xEE}));
  for (size_t cut = 0; cut + 5 < avcc.size(); cut++) {
    CHECK(gc::record_to_annex_b(gc::PlatformCodec::kH264, std::span(avcc).first(cut)).empty());
  }
}

TEST(an_hvcc_record_takes_its_profile_from_the_sps) {
  // The three sets of a 128x96 HEVC Main stream (level 2), its SPS holding two escapes.
  const Bytes vps = {0x40, 0x01, 0x0c, 0x01, 0xff, 0xff, 0x01, 0x60, 0x00, 0x00, 0x03, 0x00,
                     0x90, 0x00, 0x00, 0x03, 0x00, 0x00, 0x03, 0x00, 0x3c, 0x95, 0x98, 0x09};
  const Bytes sps = {0x42, 0x01, 0x01, 0x01, 0x60, 0x00, 0x00, 0x03, 0x00, 0x90, 0x00,
                     0x00, 0x03, 0x00, 0x00, 0x03, 0x00, 0x3c, 0xa0, 0x10, 0x20, 0x61};
  const Bytes pps = {0x44, 0x01, 0xc1, 0x72, 0xb4, 0x62, 0x40};
  Bytes in;
  for (const Bytes* set : {&vps, &sps, &pps}) {
    in.insert(in.end(), {0, 0, 0, 1});
    in.insert(in.end(), set->begin(), set->end());
  }
  in.insert(in.end(), {0, 0, 1, 0x26, 0x01, 0xAF});  // an IDR slice
  gc::ParameterSets sets;
  sets.take(gc::PlatformCodec::kHevc, in);
  const Bytes r = sets.record(gc::PlatformCodec::kHevc);
  CHECK(r.size() == 23 + 3 * 5 + vps.size() + sps.size() + pps.size());
  if (r.size() < 23) return;
  CHECK(r[0] == 1);
  CHECK(r[1] == 0x01 && r[2] == 0x60 && r[6] == 0x90 && r[12] == 0x3c);  // Main, level 2
  CHECK(r[21] == 0x0F && r[22] == 3);  // one layer, nested, 4-byte lengths; three arrays
  Bytes back = gc::record_to_annex_b(gc::PlatformCodec::kHevc, r);
  back.insert(back.end(), {0, 0, 1, 0x26, 0x01, 0xAF});
  CHECK(back == in);
  Bytes packet;
  CHECK(gc::to_track(gc::PlatformCodec::kHevc, in, packet));
  CHECK((packet == Bytes{0, 0, 0, 3, 0x26, 0x01, 0xAF}));
}

TEST(exp_golomb_and_the_escapes_are_the_standards) {
  gc::BitWriter b;
  for (const uint32_t v : {0U, 1U, 2U, 3U, 7U}) b.ue(v);  // 1 010 011 00100 0001000
  CHECK(b.bits() == 19);
  CHECK((b.bytes() == Bytes{0b10100110, 0b01000001, 0b00000000}));
  gc::BitWriter s;
  for (const int v : {0, 1, -1, 2}) s.se(v);  // 1 010 011 00100
  s.stop();
  CHECK((s.bytes() == Bytes{0b10100110, 0b01001000}));
  CHECK((gc::with_escapes({0, 0, 0, 0, 1, 0, 0, 4}) == Bytes{0, 0, 3, 0, 0, 3, 1, 0, 0, 4}));
  const Bytes raw = {0, 0, 0, 0, 0, 3, 0, 0, 2};
  CHECK(gc::without_escapes(gc::with_escapes(raw)) == raw);
}

TEST(the_level_holds_the_size_the_rate_and_the_bitrate) {
  const auto level = [](int w, int h, double fps, int64_t bits) {
    gc::H264Stream s;
    s.width = w;
    s.height = h;
    s.fps = fps;
    s.bitrate = bits;
    return gc::h264_level(s);
  };
  CHECK(level(1280, 720, 30, 4'000'000) == 31);
  CHECK(level(1280, 720, 60, 6'000'000) == 32);
  CHECK(level(1920, 1080, 30, 6'000'000) == 40);
  CHECK(level(1920, 1080, 60, 12'000'000) == 42);
  CHECK(level(3840, 2160, 60, 50'000'000) == 52);
  CHECK(level(1280, 720, 30, 40'000'000) == 41);  // the bitrate asks for more than the size
}

TEST(a_size_off_the_macroblocks_is_cropped_by_the_parameter_set) {
  gc::H264Stream s;
  s.width = 1920;
  s.height = 1080;
  s.level = 40;
  const Bytes sps = gc::h264_sps(s);
  CHECK(sps.size() > 8 && sps[0] == 0x67 && sps[1] == 100 && sps[3] == 40);
  s.height = 1088;
  CHECK(gc::h264_sps(s) != sps);
  CHECK(gc::h264_pps(s)[0] == 0x68);
  size_t bits = 0;
  // P slice 1: 1 (mb 0) 1 (P) 1 (pps) 00000001 (frame_num) 000000010 (order) 000 1 (cabac 0)
  // 1 (qp) 1 (deblock) 1 1.
  const Bytes head = gc::h264_slice_header(s, {false, 1, 0}, bits);
  CHECK(bits == 8 + 3 + 8 + 9 + 3 + 1 + 4);
  CHECK((head == Bytes{0x61, 0b11100000, 0b00100000, 0b00100001, 0b11110000}));
}
