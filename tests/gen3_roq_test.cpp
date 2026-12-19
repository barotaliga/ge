// QUAKE III ARENA'S FILMS: a .roq written by the fixture writer read back picture for picture,
// the colour a luma and its chromas give, each block code by hand (kept, moved from the last
// picture with the picture's own drift, a cell drawn double, cells by number), the two pages the
// pictures alternate between, the sound's steps, and damaged files refused or stopped.
//
// ge:summary Tests: the .roq reader against its fixture writer, each block code, sound, refusals
// ge:keywords test roq film cells motion pages sound fixture
// ge:skill gen3 testing
// ge:test tests/gen3_roq_test.cpp
#include <cmath>
#include <cstdlib>

#include "check.hpp"
#include "gen3/roq.hpp"

namespace {

// Sixteen cells: greys, each darker toward its lower right, and two tinted.
std::vector<ge::gen3::RoqCell> cells() {
  std::vector<ge::gen3::RoqCell> out;
  for (int n = 0; n < 16; ++n) {
    ge::gen3::RoqCell c;
    for (size_t p = 0; p < 4; ++p) c.luma[p] = uint8_t(n * 15 + 10 - int(p) * 2);
    if (n == 14) c.blue = 220;
    if (n == 15) c.red = 220;
    out.push_back(c);
  }
  return out;
}

std::vector<std::vector<uint8_t>> grids(int count, int width, int height) {
  std::vector<std::vector<uint8_t>> out;
  for (int k = 0; k < count; ++k) {
    std::vector<uint8_t> g(size_t(width / 2) * size_t(height / 2));
    for (size_t i = 0; i < g.size(); ++i) g[i] = uint8_t((i * 3 + i / 7 + size_t(k) * 5) % 16);
    out.push_back(std::move(g));
  }
  return out;
}

const uint8_t* pixel(const ge::gen3::RoqFrame& f, int width, int x, int y) {
  return &f.rgba[(size_t(y) * size_t(width) + size_t(x)) * 4];
}

// A film of one size chunk and the given cells, for pictures written by hand after it.
std::vector<uint8_t> opened(int width, int height) {
  std::vector<uint8_t> out = {0x84, 0x10, 0xff, 0xff, 0xff, 0xff, 30, 0};
  const uint8_t size[8] = {
      uint8_t(width), uint8_t(width >> 8), uint8_t(height), uint8_t(height >> 8), 8, 0, 4, 0};
  ge::gen3::roq_chunk(out, ge::gen3::kRoqSize, 0, size);
  // Two 2 by 2 cells (dark, bright) and two 4 by 4 cells (all dark; dark, bright, bright, dark).
  const uint8_t book[] = {20,  20,  20, 20, 128, 128, 200, 210, 220, 230,
                          128, 128, 0,  0,  0,   0,   0,   1,   1,   0};
  ge::gen3::roq_chunk(out, ge::gen3::kRoqCells, (2 << 8) | 2, book);
  return out;
}

}  // namespace

TEST(a_written_film_reads_back_picture_for_picture) {
  const auto book = cells();
  const auto frames = grids(4, 32, 16);
  const std::vector<uint8_t> bytes = ge::gen3::write_roq(32, 16, 30, book, frames, 0, {});
  ge::gen3::Roq roq;
  std::string error;
  CHECK_MSG(ge::gen3::open_roq(bytes, "test.roq", &roq, &error), error);
  CHECK(roq.width == 32 && roq.height == 16 && roq.fps == 30);
  ge::gen3::RoqFrame f;
  for (size_t k = 0; k < frames.size(); ++k) {
    CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::frame);
    CHECK(f.rgba.size() == size_t{32} * 16 * 4);
    bool same = true;
    for (int y = 0; y < 16; ++y)
      for (int x = 0; x < 32; ++x) {
        const ge::gen3::RoqCell& c = book[frames[k][size_t(y) / 2 * 16 + size_t(x) / 2]];
        const auto want =
            ge::gen3::roq_colour(c.luma[size_t(y & 1) * 2 + size_t(x & 1)], c.blue, c.red);
        const uint8_t* got = pixel(f, 32, x, y);
        same = same && got[0] == want[0] && got[1] == want[1] && got[2] == want[2] && got[3] == 255;
      }
    CHECK(same);
  }
  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::end);
  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::end);
}

TEST(a_luma_and_its_chromas_give_the_colour) {
  // No chroma either way: a grey of the luma. Full blue or red chroma pulls its own channel up
  // and green down; everything is held to 0..255.
  // (A chroma of 128 sits half a step above none, so black and white are off by one at most.)
  const auto black = ge::gen3::roq_colour(0, 128, 128), white = ge::gen3::roq_colour(255, 128, 128);
  CHECK(black[0] <= 1 && black[1] <= 1 && black[2] <= 1);
  CHECK(white[0] == 255 && white[1] >= 254 && white[2] == 255);
  const auto grey = ge::gen3::roq_colour(100, 128, 128);
  CHECK(grey[0] == grey[2] && std::abs(int(grey[0]) - 100) <= 1 &&
        std::abs(int(grey[1]) - 100) <= 1);
  const auto blue = ge::gen3::roq_colour(100, 255, 128);
  CHECK(blue[2] == 255 && blue[1] < 100 && std::abs(int(blue[0]) - 100) <= 1);
  const auto red = ge::gen3::roq_colour(100, 128, 255);
  CHECK(red[0] == 255 && red[1] < 100 && std::abs(int(red[2]) - 100) <= 1);
  CHECK(ge::gen3::roq_colour(10, 0, 0)[0] == 0 && ge::gen3::roq_colour(250, 255, 255)[2] == 255);
}

TEST(each_block_code_draws_as_the_format_says) {
  std::vector<uint8_t> bytes = opened(16, 16);
  const auto dark = ge::gen3::roq_colour(20, 128, 128);
  // Picture 0: the four 8 by 8 blocks are: a 4 by 4 cell drawn double (cell 1); split into four
  // (a 4 by 4 cell as it is, four cells by number, kept, kept); kept; a 4 by 4 cell double (0).
  // Codes in order: 2, 3, [2, 3, 0, 0], 0, 2 = 10 11 10 11 00 00 00 10 -> 0xbb02.
  const uint8_t first[] = {0x02, 0xbb, 1, 1, 1, 0, 0, 1, 0};
  ge::gen3::roq_chunk(bytes, ge::gen3::kRoqPicture, 0, first);
  // Picture 1: every block moved from the last picture: the first by the byte 0x88 (no move),
  // the second by 0x08 (its source 8 to the right... x 0: 8 right; y 8: none), then two kept.
  // Codes 1, 1, 0, 0 = 01 01 00 00 then zeros -> 0x5000.
  const uint8_t second[] = {0x00, 0x50, 0x88, 0x08};
  ge::gen3::roq_chunk(bytes, ge::gen3::kRoqPicture, 0, second);
  // Picture 2: the picture's own drift of 8 right: the byte 0x88 now reads 8 to the left. Codes
  // 0, 1, 0, 0 -> 0x1000.
  const uint8_t third[] = {0x00, 0x10, 0x88};
  ge::gen3::roq_chunk(bytes, ge::gen3::kRoqPicture, 8 << 8, third);
  ge::gen3::Roq roq;
  std::string error;
  CHECK_MSG(ge::gen3::open_roq(bytes, "codes.roq", &roq, &error), error);
  ge::gen3::RoqFrame f;
  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::frame);
  // Block 0, the 4 by 4 cell 1 doubled: its upper left quarter is the dark cell, four pixels a
  // side; its upper right the bright cell with each pixel doubled.
  CHECK(pixel(f, 16, 0, 0)[0] == dark[0] && pixel(f, 16, 3, 3)[0] == dark[0]);
  CHECK(pixel(f, 16, 4, 0)[0] == ge::gen3::roq_colour(200, 128, 128)[0]);
  CHECK(pixel(f, 16, 5, 1)[0] == ge::gen3::roq_colour(200, 128, 128)[0]);
  CHECK(pixel(f, 16, 6, 0)[0] == ge::gen3::roq_colour(210, 128, 128)[0]);
  CHECK(pixel(f, 16, 4, 2)[0] == ge::gen3::roq_colour(220, 128, 128)[0]);
  // Block 1 split: its first 4 by 4 the cell 1 as it is (bright at its upper right 2 by 2), its
  // second four cells by number (bright, dark, dark, bright), its last two kept (black at first).
  CHECK(pixel(f, 16, 8, 0)[0] == dark[0] &&
        pixel(f, 16, 10, 0)[0] == ge::gen3::roq_colour(200, 128, 128)[0]);
  CHECK(pixel(f, 16, 11, 1)[0] == ge::gen3::roq_colour(230, 128, 128)[0]);
  CHECK(pixel(f, 16, 12, 0)[0] == ge::gen3::roq_colour(200, 128, 128)[0] &&
        pixel(f, 16, 14, 0)[0] == dark[0]);
  CHECK(pixel(f, 16, 12, 2)[0] == dark[0] &&
        pixel(f, 16, 14, 2)[0] == ge::gen3::roq_colour(200, 128, 128)[0]);
  CHECK(pixel(f, 16, 8, 4)[0] == 0 && pixel(f, 16, 12, 4)[0] == 0);
  // Block 2 kept (black), block 3 the dark cell doubled.
  CHECK(pixel(f, 16, 0, 8)[0] == 0 && pixel(f, 16, 8, 8)[0] == dark[0]);
  const std::vector<uint8_t> one = f.rgba;

  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::frame);
  // Moved by nothing: block 0 as the last picture's. Block 1 from 8 to the right of itself, which
  // falls off the picture's right edge: its last column, repeated.
  CHECK(pixel(f, 16, 4, 0)[0] == ge::gen3::roq_colour(200, 128, 128)[0]);
  CHECK(pixel(f, 16, 8, 0)[0] == one[(size_t{0} * 16 + 15) * 4]);
  CHECK(pixel(f, 16, 15, 5)[0] == one[(size_t{5} * 16 + 15) * 4]);
  // Kept: the picture two back, which for the second picture is the first's copy.
  CHECK(pixel(f, 16, 8, 8)[0] == dark[0]);

  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::frame);
  // Kept blocks hold the first picture (two back); block 1 is the last picture's block 0, read 8
  // to the left by the drift.
  CHECK(pixel(f, 16, 0, 0)[0] == dark[0] &&
        pixel(f, 16, 4, 0)[0] == ge::gen3::roq_colour(200, 128, 128)[0]);
  CHECK(pixel(f, 16, 12, 0)[0] == ge::gen3::roq_colour(200, 128, 128)[0]);
  CHECK(pixel(f, 16, 8, 0)[0] == dark[0]);
}

TEST(the_sound_steps_by_squares_and_comes_with_its_picture) {
  // A mono chunk starting at 1000: +3 squared, -2 squared, then a step that wraps past the top.
  std::vector<uint8_t> bytes = opened(16, 16);
  const uint8_t mono[] = {3, 128 + 2, 0};
  ge::gen3::roq_chunk(bytes, ge::gen3::kRoqMono, 1000, mono);
  const uint8_t kept[] = {0x00, 0x00};
  ge::gen3::roq_chunk(bytes, ge::gen3::kRoqPicture, 0, kept);
  // A stereo chunk: the left starts at 0x1200, the right at 0x3400.
  const uint8_t stereo[] = {1, 128 + 1, 2, 2};
  ge::gen3::roq_chunk(bytes, ge::gen3::kRoqStereo, 0x1234, stereo);
  ge::gen3::roq_chunk(bytes, ge::gen3::kRoqPicture, 0, kept);
  ge::gen3::Roq roq;
  std::string error;
  CHECK_MSG(ge::gen3::open_roq(bytes, "sound.roq", &roq, &error), error);
  ge::gen3::RoqFrame f;
  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::frame);
  CHECK(f.left.size() == 3 && f.right == f.left);
  CHECK(f.left[0] == 1009.0F / 32768 && f.left[1] == 1005.0F / 32768 && f.left[2] == f.left[1]);
  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::frame);
  CHECK(f.left.size() == 2);
  CHECK(f.left[0] == float(0x1200 + 1) / 32768 && f.right[0] == float(0x3400 - 1) / 32768);
  CHECK(f.left[1] == float(0x1200 + 5) / 32768 && f.right[1] == float(0x3400 + 3) / 32768);
  // The whole film's sound, read past the pictures.
  ge::gen3::Roq again;
  CHECK(ge::gen3::open_roq(bytes, "sound.roq", &again, &error));
  std::vector<float> left, right;
  ge::gen3::roq_sound(again, &left, &right);
  CHECK(left.size() == 5 && right.size() == 5 && left[4] == float(0x1200 + 5) / 32768);
  // The writer's sound comes back close to what was asked: a slow wave within a few steps.
  std::vector<int16_t> wave(2205);
  for (size_t i = 0; i < wave.size(); ++i) wave[i] = int16_t(8000.0 * std::sin(double(i) * 0.02));
  const auto film = ge::gen3::write_roq(16, 16, 30, cells(), grids(3, 16, 16), 1, wave);
  CHECK(ge::gen3::open_roq(film, "wave.roq", &again, &error));
  ge::gen3::roq_sound(again, &left, &right);
  CHECK(left.size() == wave.size());
  float worst = 0;
  for (size_t i = 0; i < wave.size(); ++i)
    worst = std::max(worst, std::fabs(left[i] - float(wave[i]) / 32768));
  CHECK_MSG(worst < 200.0F / 32768, std::to_string(worst));
}

TEST(damaged_films_are_refused_or_stopped_with_the_place_named) {
  ge::gen3::Roq roq;
  std::string error;
  const std::vector<uint8_t> not_one = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  CHECK(!ge::gen3::open_roq(not_one, "x.roq", &roq, &error));
  CHECK_MSG(error.find("x.roq") != std::string::npos && error.find("next:") != std::string::npos,
            error);
  // No size before a picture; a size that is no multiple of 16.
  std::vector<uint8_t> no_size = {0x84, 0x10, 0xff, 0xff, 0xff, 0xff, 30, 0};
  const uint8_t kept[] = {0x00, 0x00};
  ge::gen3::roq_chunk(no_size, ge::gen3::kRoqPicture, 0, kept);
  CHECK(!ge::gen3::open_roq(no_size, "x.roq", &roq, &error));
  std::vector<uint8_t> odd = {0x84, 0x10, 0xff, 0xff, 0xff, 0xff, 30, 0};
  const uint8_t size[8] = {20, 0, 16, 0, 8, 0, 4, 0};
  ge::gen3::roq_chunk(odd, ge::gen3::kRoqSize, 0, size);
  CHECK(!ge::gen3::open_roq(odd, "x.roq", &roq, &error));
  CHECK_MSG(error.find("20 by 16") != std::string::npos, error);
  // A picture that ends inside its codes is a fault, and the film stops there.
  std::vector<uint8_t> cut = opened(16, 16);
  const uint8_t short_of[] = {0x00, 0x80};  // a cell's code with no byte after it
  ge::gen3::roq_chunk(cut, ge::gen3::kRoqPicture, 0, short_of);
  CHECK(ge::gen3::open_roq(cut, "cut.roq", &roq, &error));
  ge::gen3::RoqFrame f;
  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::fault);
  CHECK_MSG(error.find("picture 0") != std::string::npos, error);
  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::end);
  // A chunk that runs past the file's end, or an unknown kind, ends the film quietly.
  std::vector<uint8_t> tail = ge::gen3::write_roq(16, 16, 30, cells(), grids(2, 16, 16), 0, {});
  tail.resize(tail.size() - 5);
  CHECK(ge::gen3::open_roq(tail, "tail.roq", &roq, &error));
  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::frame);
  CHECK(ge::gen3::next_roq_frame(roq, &f, &error) == ge::gen3::RoqStep::end);
}
