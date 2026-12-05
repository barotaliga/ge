// The .roq reader and the fixture writer (roq.hpp).
//
// The colour weights and their rounding are the format's own, which every film was made for:
// Copyright (C) 1999-2005 Id Software, Inc.
//
// ge:summary The .roq reader (cells, block codes, motion between two pages, sound) and its writer
// ge:keywords roq film decode cells motion pages sound fixture write_roq
// ge:skill classic
// ge:test tests/classic_content_roq_test.cpp
#include "shooters_edge/classic/content/roq.hpp"

#include <algorithm>
#include <cmath>

namespace ge::classic::content {
namespace {

constexpr size_t kHeader = 8;
constexpr int kMostSide = 4096;         // a film's largest side, px
constexpr uint32_t kMostChunk = 65536;  // a chunk's largest body: a larger one ends the film

uint16_t u16(std::span<const uint8_t> b, size_t at) {
  return uint16_t(uint16_t(b[at]) | uint16_t(b[at + 1]) << 8);
}

struct Chunk {
  uint16_t kind = 0, argument = 0;
  uint32_t size = 0;
  size_t body = 0;  // its body's offset
};

// The chunk at `at`; false at the file's end, a chunk that runs past it, or a body too large.
bool chunk_at(std::span<const uint8_t> bytes, size_t at, Chunk* c) {
  if (at + kHeader > bytes.size()) return false;
  c->kind = u16(bytes, at);
  c->size = uint32_t(bytes[at + 2]) | uint32_t(bytes[at + 3]) << 8 | uint32_t(bytes[at + 4]) << 16;
  c->argument = u16(bytes, at + 6);
  c->body = at + kHeader;
  return c->size <= kMostChunk && c->body + c->size <= bytes.size();
}

// The weights' tables, built once: a chroma's share of red, green (two) and blue, in 64ths.
struct Weights {
  std::array<int32_t, 256> blue{}, red{}, green_of_blue{}, green_of_red{};
};
const Weights& weights() {
  static const Weights w = [] {
    Weights t;
    const float half = 32;  // 64ths, halved: a chroma runs -255..255
    const float b = 1.772F * half + 0.5F, r = 1.402F * half + 0.5F;
    const float gb = 0.34414F * half + 0.5F, gr = 0.71414F * half + 0.5F;
    for (int c = 0; c < 256; ++c) {
      const auto x = static_cast<float>(2 * c - 255);
      const auto at = static_cast<size_t>(c);
      t.blue[at] = static_cast<int32_t>(b * x + 32);
      t.red[at] = static_cast<int32_t>(r * x + 32);
      t.green_of_blue[at] = static_cast<int32_t>(-gb * x);
      t.green_of_red[at] = static_cast<int32_t>(-gr * x + 32);
    }
    return t;
  }();
  return w;
}

uint32_t packed(std::array<uint8_t, 3> c) {
  return uint32_t(c[0]) | uint32_t(c[1]) << 8 | uint32_t(c[2]) << 16 | 0xff000000U;
}

// What a sound byte moves the sample by.
int32_t sound_step(uint8_t b) {
  const int32_t m = b & 127;
  return (b & 128) != 0 ? -(m * m) : m * m;
}

// A sound chunk's samples added to `left` and `right`.
void sound_of(std::span<const uint8_t> bytes, const Chunk& c, std::vector<float>* left,
              std::vector<float>* right) {
  const auto as_float = [](int32_t v) { return static_cast<float>(v) / 32768.0F; };
  if (c.kind == kRoqMono) {
    auto held = static_cast<int16_t>(c.argument);
    for (size_t i = 0; i < c.size; ++i) {
      held = static_cast<int16_t>(held + sound_step(bytes[c.body + i]));
      left->push_back(as_float(held));
      right->push_back(as_float(held));
    }
    return;
  }
  auto l = static_cast<int16_t>(c.argument & 0xff00);
  auto r = static_cast<int16_t>((c.argument & 0x00ff) << 8);
  for (size_t i = 0; i + 1 < c.size; i += 2) {
    l = static_cast<int16_t>(l + sound_step(bytes[c.body + i]));
    r = static_cast<int16_t>(r + sound_step(bytes[c.body + i + 1]));
    left->push_back(as_float(l));
    right->push_back(as_float(r));
  }
}

void take_cells(Roq& roq, const Chunk& c) {
  int twos = c.argument >> 8, fours = c.argument & 0xff;
  if (c.argument == 0) twos = fours = 256;
  if (twos == 0) twos = 256;
  size_t at = c.body;
  const size_t end = c.body + c.size;
  for (int n = 0; n < twos && at + 6 <= end; ++n, at += 6) {
    const uint8_t blue = roq.bytes[at + 4], red = roq.bytes[at + 5];
    for (size_t p = 0; p < 4; ++p)
      roq.two[static_cast<size_t>(n) * 4 + p] = packed(roq_colour(roq.bytes[at + p], blue, red));
  }
  for (int n = 0; n < fours && at + 4 <= end; ++n, at += 4)
    std::copy_n(&roq.bytes[at], 4, &roq.four[static_cast<size_t>(n) * 4]);
}

// A picture's codes and bytes read in step.
struct Reader {
  std::span<const uint8_t> bytes;
  size_t at, end;
  uint16_t word = 0;
  int left = 0;  // codes left in `word`
  bool short_of = false;

  int code() {
    if (left == 0) {
      if (at + 2 > end) {
        short_of = true;
        return 0;
      }
      word = u16(bytes, at);
      at += 2;
      left = 8;
    }
    const int c = word >> 14;
    word = static_cast<uint16_t>(word << 2);
    --left;
    return c;
  }
  uint8_t byte() {
    if (at >= end) {
      short_of = true;
      return 0;
    }
    return bytes[at++];
  }
};

// One picture's drawing: onto `to` (the picture two back), reading `from` (the last picture).
struct Painter {
  const Roq& roq;
  std::vector<uint32_t>& to;
  const std::vector<uint32_t>& from;
  int drift_x, drift_y;

  uint32_t& pixel(int x, int y) {
    return to[static_cast<size_t>(y) * static_cast<size_t>(roq.width) + static_cast<size_t>(x)];
  }
  // A `side` square copied from the last picture, as the motion byte says; a source that falls
  // off the picture reads its nearest edge.
  void move(int x, int y, int side, uint8_t by) {
    const int sx = x + 8 - (by >> 4) - drift_x, sy = y + 8 - (by & 15) - drift_y;
    for (int j = 0; j < side; ++j)
      for (int i = 0; i < side; ++i) {
        const int fx = std::clamp(sx + i, 0, roq.width - 1);
        const int fy = std::clamp(sy + j, 0, roq.height - 1);
        pixel(x + i, y + j) = from[static_cast<size_t>(fy) * static_cast<size_t>(roq.width) +
                                   static_cast<size_t>(fx)];
      }
  }
  // A 2 by 2 cell at (x, y), each of its pixels `times` wide and tall.
  void two(int x, int y, uint8_t cell, int times) {
    for (int p = 0; p < 4; ++p) {
      const uint32_t colour = roq.two[static_cast<size_t>(cell) * 4 + static_cast<size_t>(p)];
      const int px = x + (p & 1) * times, py = y + (p >> 1) * times;
      for (int j = 0; j < times; ++j)
        for (int i = 0; i < times; ++i) pixel(px + i, py + j) = colour;
    }
  }
  // A 4 by 4 cell at (x, y), drawn `times` its size.
  void four(int x, int y, uint8_t cell, int times) {
    for (int q = 0; q < 4; ++q)
      two(x + (q & 1) * 2 * times, y + (q >> 1) * 2 * times,
          roq.four[static_cast<size_t>(cell) * 4 + static_cast<size_t>(q)], times);
  }
};

void take_picture(Roq& roq, const Chunk& c, Reader& r) {
  const auto to = static_cast<size_t>(roq.frame & 1);
  Painter p{roq, roq.page[to], roq.page[1 - to],
            static_cast<int8_t>(static_cast<uint8_t>(c.argument >> 8)),
            static_cast<int8_t>(static_cast<uint8_t>(c.argument & 0xff))};
  for (int my = 0; my < roq.height && !r.short_of; my += 16)
    for (int mx = 0; mx < roq.width && !r.short_of; mx += 16)
      for (int b = 0; b < 4 && !r.short_of; ++b) {
        const int x = mx + (b & 1) * 8, y = my + (b >> 1) * 8;
        switch (r.code()) {
          case 1:
            p.move(x, y, 8, r.byte());
            break;
          case 2:
            p.four(x, y, r.byte(), 2);
            break;
          case 3:
            for (int s = 0; s < 4 && !r.short_of; ++s) {
              const int sx = x + (s & 1) * 4, sy = y + (s >> 1) * 4;
              switch (r.code()) {
                case 1:
                  p.move(sx, sy, 4, r.byte());
                  break;
                case 2:
                  p.four(sx, sy, r.byte(), 1);
                  break;
                case 3:
                  for (int q = 0; q < 4; ++q)
                    p.two(sx + (q & 1) * 2, sy + (q >> 1) * 2, r.byte(), 1);
                  break;
                default:
                  break;
              }
            }
            break;
          default:
            break;
        }
      }
  if (roq.frame == 0) roq.page[1] = roq.page[0];  // the first picture is on both pages
}

std::string fault(std::string_view where, const std::string& what, size_t at) {
  return std::string(where) + ": " + what + " at byte " + std::to_string(at) +
         "; next: the film is damaged or is no .roq, read it from the game's own packs again";
}

}  // namespace

std::array<uint8_t, 3> roq_colour(uint8_t luma, uint8_t blue, uint8_t red) {
  const Weights& w = weights();
  const int32_t y = (int32_t{luma} << 6) | (luma >> 2);
  const auto held = [](int32_t v) { return static_cast<uint8_t>(std::clamp(v >> 6, 0, 255)); };
  return {held(y + w.red[red]), held(y + w.green_of_blue[blue] + w.green_of_red[red]),
          held(y + w.blue[blue])};
}

bool open_roq(std::span<const uint8_t> bytes, std::string_view where, Roq* out,
              std::string* error) {
  *out = Roq{};
  if (bytes.size() < kHeader || u16(bytes, 0) != kRoqMark) {
    *error = fault(where, "no film's mark at its start", 0);
    return false;
  }
  out->bytes = bytes;
  if (const int fps = u16(bytes, 6); fps > 0) out->fps = fps;
  // The size's chunk comes before any picture.
  size_t at = kHeader;
  Chunk c;
  while (chunk_at(bytes, at, &c) && c.kind != kRoqSize) {
    if (c.kind == kRoqPicture || c.kind == kRoqMark) break;
    at = c.body + c.size;
  }
  if (!chunk_at(bytes, at, &c) || c.kind != kRoqSize || c.size < 4) {
    *error = fault(where, "no size before its first picture", at);
    return false;
  }
  out->width = u16(bytes, c.body);
  out->height = u16(bytes, c.body + 2);
  if (out->width <= 0 || out->height <= 0 || out->width > kMostSide || out->height > kMostSide ||
      out->width % 16 != 0 || out->height % 16 != 0) {
    *error = fault(where,
                   "a size of " + std::to_string(out->width) + " by " +
                       std::to_string(out->height) + " (each a multiple of 16, 4096 at most)",
                   c.body);
    return false;
  }
  out->first = out->at = kHeader;
  for (std::vector<uint32_t>& page : out->page)
    page.assign(static_cast<size_t>(out->width) * static_cast<size_t>(out->height), 0xff000000U);
  return true;
}

RoqStep next_roq_frame(Roq& roq, RoqFrame* out, std::string* error) {
  out->left.clear();
  out->right.clear();
  if (roq.ended) return RoqStep::end;
  Chunk c;
  while (chunk_at(roq.bytes, roq.at, &c)) {
    const size_t next = c.body + c.size;
    switch (c.kind) {
      case kRoqCells:
        take_cells(roq, c);
        break;
      case kRoqMono:
      case kRoqStereo:
        sound_of(roq.bytes, c, &out->left, &out->right);
        break;
      case kRoqPicture: {
        Reader r{roq.bytes, c.body, next};
        take_picture(roq, c, r);
        if (r.short_of) {
          roq.ended = true;
          *error = "picture " + std::to_string(roq.frame) + " ends inside its codes at byte " +
                   std::to_string(r.at) + "; next: the film is damaged, read it again";
          return RoqStep::fault;
        }
        const std::vector<uint32_t>& page = roq.page[static_cast<size_t>(roq.frame & 1)];
        out->rgba.resize(page.size() * 4);
        for (size_t i = 0; i < page.size(); ++i)
          for (size_t k = 0; k < 4; ++k)
            out->rgba[i * 4 + k] = static_cast<uint8_t>(page[i] >> (8 * k));
        roq.frame++;
        roq.at = next;
        return RoqStep::frame;
      }
      case kRoqSize:
      case 0x1012:  // a still picture's chunk, its hold and a packet's header: passed over
      case 0x1013:
      case 0x1030:
        break;
      default:  // an unknown kind or a second mark: the film is over
        roq.ended = true;
        return RoqStep::end;
    }
    roq.at = next;
  }
  roq.ended = true;
  return RoqStep::end;
}

void roq_sound(const Roq& roq, std::vector<float>* left, std::vector<float>* right) {
  left->clear();
  right->clear();
  size_t at = roq.first;
  Chunk c;
  while (chunk_at(roq.bytes, at, &c)) {
    if (c.kind == kRoqMono || c.kind == kRoqStereo) sound_of(roq.bytes, c, left, right);
    const bool known = c.kind == kRoqCells || c.kind == kRoqPicture || c.kind == kRoqSize ||
                       c.kind == kRoqMono || c.kind == kRoqStereo || c.kind == 0x1012 ||
                       c.kind == 0x1013 || c.kind == 0x1030;
    if (!known) break;
    at = c.body + c.size;
  }
}

void roq_chunk(std::vector<uint8_t>& out, uint16_t kind, uint16_t argument,
               std::span<const uint8_t> body) {
  const auto size = static_cast<uint32_t>(body.size());
  for (const uint8_t b :
       {uint8_t(kind), uint8_t(kind >> 8), uint8_t(size), uint8_t(size >> 8), uint8_t(size >> 16),
        uint8_t(size >> 24), uint8_t(argument), uint8_t(argument >> 8)})
    out.push_back(b);
  out.insert(out.end(), body.begin(), body.end());
}

std::vector<uint8_t> write_roq(int width, int height, int fps, std::span<const RoqCell> cells,
                               std::span<const std::vector<uint8_t>> frames, int channels,
                               std::span<const int16_t> sound) {
  std::vector<uint8_t> out;
  const uint8_t none[4] = {0xff, 0xff, 0xff, 0xff};
  // The mark's size reads as all ones.
  out = {uint8_t(kRoqMark & 0xff),
         uint8_t(kRoqMark >> 8),
         none[0],
         none[1],
         none[2],
         none[3],
         uint8_t(fps),
         uint8_t(fps >> 8)};
  const uint8_t size[8] = {
      uint8_t(width), uint8_t(width >> 8), uint8_t(height), uint8_t(height >> 8), 8, 0, 4, 0};
  roq_chunk(out, kRoqSize, 0, size);
  // The cells: every 2 by 2 cell given, and no 4 by 4 cell (none is drawn).
  std::vector<uint8_t> body;
  for (const RoqCell& c : cells) {
    body.insert(body.end(), c.luma.begin(), c.luma.end());
    body.push_back(c.blue);
    body.push_back(c.red);
  }
  const size_t count = std::min<size_t>(cells.size(), 256);
  body.resize(count * 6);
  body.resize(body.size() + 4, 0);  // one 4 by 4 cell, so the argument is never 0 by chance
  roq_chunk(out, kRoqCells, static_cast<uint16_t>(((count & 255) << 8) | 1), body);
  // The sound a picture: a second's samples shared out over its pictures.
  const size_t step = static_cast<size_t>(std::max(channels, 1));
  const size_t samples = sound.size() / step;
  size_t given = 0;
  int32_t held[2] = {0, 0};
  const auto coded = [&](int ch, int16_t want) {
    const int32_t apart = want - held[ch];
    const auto far = static_cast<int32_t>(std::lround(std::sqrt(std::fabs(double(apart)))));
    const auto b = static_cast<uint8_t>(std::min(far, 127) | (apart < 0 ? 128 : 0));
    held[ch] = static_cast<int16_t>(held[ch] + sound_step(b));
    return b;
  };
  for (size_t k = 0; k < frames.size(); ++k) {
    if (samples > 0) {
      const size_t upto = samples * (k + 1) / frames.size();
      body.clear();
      // A chunk starts from what its argument can say: all 16 bits for one channel, the high
      // byte each for two.
      uint16_t start = 0;
      if (channels == 2) {
        held[0] &= ~0xff, held[1] &= ~0xff;
        start = static_cast<uint16_t>((held[0] & 0xff00) | ((held[1] >> 8) & 0xff));
      } else {
        start = static_cast<uint16_t>(held[0]);
      }
      for (size_t i = given; i < upto; ++i)
        for (size_t ch = 0; ch < step; ++ch)
          body.push_back(coded(static_cast<int>(ch), sound[i * step + ch]));
      roq_chunk(out, channels == 2 ? kRoqStereo : kRoqMono, start, body);
      given = upto;
    }
    // The picture: every 8 by 8 block split, every 4 by 4 block four cells by number.
    body.clear();
    std::vector<uint8_t> codes;  // 2 bits each, in the order met
    std::vector<uint8_t> numbers;
    const std::vector<uint8_t>& grid = frames[k];
    const auto across = static_cast<size_t>(width / 2);
    for (int my = 0; my < height; my += 16)
      for (int mx = 0; mx < width; mx += 16)
        for (int b = 0; b < 4; ++b) {
          codes.push_back(3);
          const int x = mx + (b & 1) * 8, y = my + (b >> 1) * 8;
          for (int s = 0; s < 4; ++s) {
            codes.push_back(3);
            const int sx = x + (s & 1) * 4, sy = y + (s >> 1) * 4;
            for (int q = 0; q < 4; ++q) {
              const auto cx = static_cast<size_t>((sx + (q & 1) * 2) / 2);
              const auto cy = static_cast<size_t>((sy + (q >> 1) * 2) / 2);
              numbers.push_back(grid[cy * across + cx]);
            }
          }
        }
    // A word of eight codes is written where its first code is read, before the bytes of the
    // codes it holds.
    size_t number = 0;
    for (size_t c = 0; c < codes.size(); c += 8) {
      uint16_t word = 0;
      for (size_t i = 0; i < 8; ++i)
        word = static_cast<uint16_t>(word << 2 | (c + i < codes.size() ? codes[c + i] : 0));
      body.push_back(uint8_t(word));
      body.push_back(uint8_t(word >> 8));
      // The bytes of this word's codes: four numbers follow each inner split.
      for (size_t i = 0; i < 8 && c + i < codes.size(); ++i) {
        const bool inner = (c + i) % 5 != 0;  // one outer split, then its four inner ones
        if (!inner) continue;
        for (int q = 0; q < 4; ++q) body.push_back(numbers[number++]);
      }
    }
    roq_chunk(out, kRoqPicture, 0, body);
  }
  return out;
}

}  // namespace ge::classic::content
