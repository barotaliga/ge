// QUAKE III ARENA'S FILMS: the `.roq` video files the game plays (its maker's logo, the intro, a
// tier's film, the end). Read whole into memory and decoded a picture at a time.
//
// THE FILE is a run of chunks, each an 8-byte header (all numbers little-endian): a kind (16
// bits), the size of what follows (24 bits, one byte unused), and an argument (16 bits). The first
// chunk is the file's mark (kind 0x1084), its argument the pictures a second (0: 30).
//
//   0x1001  the size      width and height in pixels (16 bits each), multiples of 16
//   0x1002  the cells     the argument's high byte counts the 2 by 2 cells (0: 256), its low byte
//                         the 4 by 4 cells (an argument of 0: 256 of each). A 2 by 2 cell is four
//                         lumas, left to right and top to bottom, then one blue and one red
//                         chroma for all four; a 4 by 4 cell is four 2 by 2 cells by number
//   0x1011  a picture     the argument's high and low bytes (signed) are the picture's own drift
//                         right and down; then codes and their bytes (below)
//   0x1020  mono sound    the argument is the first sample's start; a byte a sample
//   0x1021  stereo sound  the argument's high byte starts the left, its low byte the right (each
//                         times 256); bytes alternate left, right
//   others (0x1012, 0x1013, 0x1030) are passed over; an unknown kind, a second file mark or the
//   file's end ends the film
//
// A PICTURE is drawn over the one two back (the pictures alternate between two pages; the first
// is copied to both). It is walked a 16 by 16 square at a time, row by row; each square as four
// 8 by 8 blocks (upper left, upper right, lower left, lower right). A block takes a 2-bit code,
// read eight at a time from a 16-bit word, highest bits first; a word is read only when a code is
// needed:
//
//   0  kept as it is (the picture two back)
//   1  copied from the last picture: one byte, its high four bits x and its low four y; the
//      source lies 8 - x - drift right and 8 - y - drift down of the block
//   2  a 4 by 4 cell by number (one byte), each of its pixels drawn twice as wide and as tall
//   3  split into four 4 by 4 blocks in the same order, a code each: 0 and 1 as above, 2 a 4 by
//      4 cell as it is, 3 four 2 by 2 cells by number (four bytes)
//
// COLOUR: with y the luma and u, v the blue and red chromas, each chroma c as x = 2c - 255,
// red = (Y + R(v)) / 64, green = (Y + G1(u) + G2(v)) / 64, blue = (Y + B(u)) / 64, held to
// 0..255, where Y = 64 y + y / 4 and R, G1, G2, B are the usual weights (1.402, 0.34414, 0.71414,
// 1.772) halved, in 64ths, rounded as the tables below build them.
//
// SOUND is 22,050 samples a second. A byte b moves the sample by b squared (b under 128) or by
// minus (b - 128) squared, wrapping at 16 bits. The sound chunks before a picture belong to it.
//
// `write_roq` is the fixture writer the tests and labs use (the stock files are never committed):
// every block split down to 2 by 2 cells. `roq_chunk` writes one chunk, for a test of the other
// codes.
//
// ge:summary Quake III Arena's .roq films: chunks, cells, block codes, motion, colour, the sound
// ge:keywords roq film cinematic video movie vector-quantised cells motion idlogo intro tier
// ge:keywords open_roq next_roq_frame roq_sound write_roq roq_chunk 22050 fixture q3
// ge:skill classic
// ge:test tests/classic_content_roq_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::classic::content {

inline constexpr int kRoqSoundRate = 22050;
inline constexpr uint16_t kRoqMark = 0x1084, kRoqSize = 0x1001, kRoqCells = 0x1002,
                          kRoqPicture = 0x1011, kRoqMono = 0x1020, kRoqStereo = 0x1021;

struct RoqFrame {
  std::vector<uint8_t> rgba;       // width * height * 4, rows from the top
  std::vector<float> left, right;  // the sound that came with it, -1..1 (mono: the same on both)
};

struct Roq {
  int width = 0, height = 0;
  int fps = 30;
  std::span<const uint8_t> bytes;
  size_t first = 0;   // the first chunk after the size's
  size_t at = 0;      // the next chunk's offset
  int64_t frame = 0;  // the next picture's number
  bool ended = false;
  // The cells in force: a 2 by 2 cell as four pixels (r, g, b, 255 packed low byte first), a 4 by
  // 4 cell as four 2 by 2 cells' numbers.
  std::array<uint32_t, size_t{256} * 4> two{};
  std::array<uint8_t, size_t{256} * 4> four{};
  // The two pages the pictures alternate between.
  std::array<std::vector<uint32_t>, 2> page;
};

// Open a .roq held in `bytes` (kept by the caller while it plays). False with `error` naming
// `where`, what is wrong, at which byte, and the next step.
bool open_roq(std::span<const uint8_t> bytes, std::string_view where, Roq* out, std::string* error);

enum class RoqStep : std::uint8_t { frame, end, fault };

// The next picture into `out` with the sound that came before it; `end` at the film's end,
// `fault` with `error` on a damaged chunk (playing stops there).
RoqStep next_roq_frame(Roq& roq, RoqFrame* out, std::string* error);

// The whole film's sound from a freshly opened `roq`, read past the pictures without decoding
// them (a film's sound plays as one recording): -1..1 a channel, a mono film's on both.
void roq_sound(const Roq& roq, std::vector<float>* left, std::vector<float>* right);

// One 2 by 2 cell as the file holds it.
struct RoqCell {
  std::array<uint8_t, 4> luma{};
  uint8_t blue = 128, red = 128;
};
// The pixel a luma and its two chromas give (r, g, b).
std::array<uint8_t, 3> roq_colour(uint8_t luma, uint8_t blue, uint8_t red);

// One chunk: its header and `body`.
void roq_chunk(std::vector<uint8_t>& out, uint16_t kind, uint16_t argument,
               std::span<const uint8_t> body);
// A .roq of `frames`, each (width / 2) * (height / 2) numbers of `cells` (at most 256), rows from
// the top, every block split down to its 2 by 2 cells; the sound `sound` (16-bit, interleaved
// when `channels` is 2, none when empty) dealt out a picture at a time.
std::vector<uint8_t> write_roq(int width, int height, int fps, std::span<const RoqCell> cells,
                               std::span<const std::vector<uint8_t>> frames, int channels,
                               std::span<const int16_t> sound);

}  // namespace ge::classic::content
