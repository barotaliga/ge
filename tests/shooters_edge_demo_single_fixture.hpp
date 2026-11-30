// A single-player demo of the larger limits (protocols 666 and 999) written by hand, for the tests
// of its reader (tests/shooters_edge_demo_single_test.cpp) and its conversion to protocol 15
// (tests/shooters_edge_demo_convert_test.cpp): the bytes of each encoding, a block, and a level of
// a few frames whose model, entity, status and sound go past what protocol 15 holds.
//
// ge:summary Test fixture: a hand-written single-player demo of protocol 666 or 999
// ge:keywords test fixture single-player dem protocol-666 protocol-999 larger-limits
// ge:skill shooter testing
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace demo_single_fixture {

// The stream's encodings, as the demo's server info says them.
struct Wire {
  int protocol = 666;
  uint32_t flags = 0;  // 999's
};

struct Bytes {
  Wire wire;
  std::vector<uint8_t> b;
  void u8(int v) { b.push_back(static_cast<uint8_t>(v)); }
  void u16(int v) {
    u8(v & 0xFF);
    u8((v >> 8) & 0xFF);
  }
  void i32(int32_t v) {
    u16(v & 0xFFFF);
    u16((v >> 16) & 0xFFFF);
  }
  void f32(float v) {
    uint32_t u = 0;
    std::memcpy(&u, &v, 4);
    i32(static_cast<int32_t>(u));
  }
  void text(const std::string& s) {
    b.insert(b.end(), s.begin(), s.end());
    u8(0);
  }
  // A coordinate in units: floats, sixteenths in an i32, or eighths in an i16.
  void coord(float v) {
    if ((wire.flags & 16) != 0)
      f32(v);
    else if ((wire.flags & 128) != 0)
      i32(static_cast<int32_t>(v * 16.0f));
    else
      u16(static_cast<int>(v * 8.0f));
  }
  // An angle in degrees: a float, a short, or a byte.
  void angle(float v) {
    if ((wire.flags & 4) != 0)
      f32(v);
    else if ((wire.flags & 2) != 0)
      u16(static_cast<int>(v * 65536.0f / 360.0f));
    else
      u8(static_cast<int>(v * 256.0f / 360.0f));
  }
};

inline void block(std::vector<uint8_t>& file, const Bytes& w, float yaw = 0) {
  Bytes head;
  head.i32(static_cast<int32_t>(w.b.size()));
  head.f32(0);
  head.f32(yaw);
  head.f32(0);
  file.insert(file.end(), head.b.begin(), head.b.end());
  file.insert(file.end(), w.b.begin(), w.b.end());
}

// A level of a few frames: model 300 on a baseline of the second form, the player (entity 1) and
// entity 300 moving, the status past a byte.
inline std::vector<uint8_t> larger_limits_demo(Wire wire) {
  std::vector<uint8_t> file = {'-', '1', '\n'};
  Bytes w{wire, {}};
  w.u8(11);  // the server info
  w.i32(wire.protocol);
  if (wire.protocol == 999) w.i32(static_cast<int32_t>(wire.flags));
  w.u8(1);
  w.u8(0);
  w.text("The Big Hall");
  w.text("maps/bighall.bsp");
  for (int i = 2; i <= 300; i++) w.text("progs/thing" + std::to_string(i) + ".mdl");
  w.text("");
  w.text("misc/hum.wav");
  w.text("");
  w.u8(37);  // the skybox
  w.text("stormy");
  w.u8(41);  // fog: density, colour, the fade
  w.u8(30);
  w.u8(100);
  w.u8(110);
  w.u8(120);
  w.u16(0);
  // Entity 300's baseline, the second form: a word's model, alpha.
  w.u8(42);
  w.u16(300);
  w.u8(1 | 4);
  w.u16(300);
  w.u8(0);  // frame
  w.u8(0);  // colormap
  w.u8(0);  // skin
  for (const float o : {5000.0f, -200.0f, 64.0f}) {
    w.coord(o);
    w.angle(0);
  }
  w.u8(128);  // alpha: (128 - 1) / 254
  // The player's baseline, the first form.
  w.u8(22);
  w.u16(1);
  w.u8(2);
  w.u8(0);
  w.u8(0);
  w.u8(0);
  for (int i = 0; i < 3; i++) {
    w.coord(0);
    w.angle(0);
  }
  w.u8(5);  // the view entity
  w.u16(1);
  block(file, w);
  for (int f = 0; f < 3; f++) {
    w = Bytes{wire, {}};
    w.u8(7);  // the time
    w.f32(static_cast<float>(f) * 0.1f);
    // The status: the velocity in x (steps of 16 units a second), health, then past a byte the
    // armour and the shells by their high bytes, and the view model by a word's.
    w.u8(15);
    w.u16((1 << 5) | (1 << 9) | (1 << 13) | (1 << 14) | (1 << 15));
    w.u8((1 << 0) | (1 << 1) | (1 << 3));  // bits 16, 17, 19
    w.u8(100 / 16 * (f + 1));              // the velocity in x: 96, 192, 288 units a second
    w.i32(0);                              // items
    w.u8(0x2C);                            // armour 300 = 0x12C
    w.u8(0x2D);                            // the view model 301 = 0x12D
    w.u16(90 - f);
    w.u8(5);
    w.u8(0xF4);  // shells 500 = 0x1F4
    w.u8(0);
    w.u8(0);
    w.u8(0);
    w.u8(1);
    w.u8(0x01);  // the view model's high byte
    w.u8(0x01);  // the armour's
    w.u8(0x01);  // the shells'
    // The player moves in x.
    w.u8(0x80 | 2);
    w.u8(1);
    w.coord(4000.0f + static_cast<float>(f) * 10.0f);
    // Entity 300: a long number, its model's high byte, scale, the next step's time and its
    // origin in x past a short's reach (666 still clamps x to an i16 of eighths).
    w.u8(0x80 | 1 | 2);
    w.u8((1 << (14 - 8)) | (1 << (15 - 8)) | (1 << (10 - 8)));
    w.u8((1 << (18 - 16)) | (1 << (19 - 16)) | (1 << (20 - 16)));
    w.u16(300);
    w.u8(0x2C);  // model 300's low byte
    w.coord(wire.protocol == 999 ? 9000.0f + static_cast<float>(f) : 3000.0f);
    w.u8(32);    // scale: twice
    w.u8(0x01);  // the model's high byte
    w.u8(25);    // the next step a tenth of a second on
    // A sound by a word's index on entity 300 by a word.
    w.u8(6);
    w.u8(8 | 16);
    w.u16(300);
    w.u8(3);
    w.u16(1);
    w.coord(100);
    w.coord(200);
    w.coord(300);
    block(file, w, 90.0f);
  }
  Bytes end{wire, {}};
  end.u8(2);
  block(file, end);
  return file;
}

}  // namespace demo_single_fixture
