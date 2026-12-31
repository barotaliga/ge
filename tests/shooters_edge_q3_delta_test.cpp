// Quake III Arena's deltas (games/q3/net/q3_delta.hpp): entities, the player's state and commands
// written to the bytes the game's own program writes for the same records (measured) and read
// back to the records; a seeded run of 200 entity deltas held by its digest, measured the same
// way; and a field count past the table's end marked as damage.
//
// ge:summary Test: Quake III Arena's entity, player and command deltas against measured bytes
// ge:keywords test q3 delta entity-state player-state usercmd keyed field-table small-float
// ge:skill net shooter testing
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/net/q3_delta.hpp"

namespace {

namespace cn = shooters_edge::net;

std::vector<uint8_t> hex(const char* text) {
  std::vector<uint8_t> out;
  for (const char* p = text; *p;) {
    if (*p == ' ') {
      p++;
      continue;
    }
    unsigned v = 0;
    std::sscanf(p, "%2x", &v);
    out.push_back(uint8_t(v));
    p += 2;
  }
  return out;
}

template <class Record>
bool same(const Record& a, const Record& b) {
  return ge::gen3::same_bits(a, b);
}

TEST(the_tables_cover_the_records) {
  CHECK(cn::q3_entity_fields().size() == 51);
  CHECK(cn::q3_player_fields().size() == 48);
  // Each word of an entity's record but its number is in the table once.
  bool seen[52] = {};
  for (const ge::gen3::Field& f : cn::q3_entity_fields()) {
    CHECK(f.word >= 1 && f.word < 52 && !seen[f.word]);
    seen[f.word] = true;
  }
}

TEST(entities_match_the_measured_bytes_and_read_back) {
  const auto want =
      hex("d1 bc fc 73 26 db 81 87 01 b9 86 40 a7 99 b9 ef fa 45 cd 86 91 c7 0f 60 "
          "9f 7c bc 29 f8 00 00 60 92 24 c9 49 32 9a dd 09 10 9c 5a 12 ff d1 88 76 "
          "12");
  uint8_t buf[512] = {};
  ge::gen3::BitWriter w{buf};
  cn::Q3EntityState a{}, b{};
  b.number = 37;
  b.type = 3;
  b.pos.kind = 2;
  b.pos.time = 123456;
  b.pos.base[0] = 128.0f;
  b.pos.base[1] = -4096.0f;  // the smallest whole number sent in 13 bits
  b.pos.base[2] = 12.25f;
  b.pos.delta[2] = -0.0f;  // changed by its bits, sent as zero
  b.apos.base[1] = 90.0f;
  b.event = 513;
  b.flags = 0x40001;
  b.solid = 0x123456;
  b.frame = 65535;
  b.constant_light = -1;
  b.angles2[1] = 4096.0f;  // one past the largest: sent in full
  b.origin[2] = 4095.0f;
  const cn::Q3EntityState first = b;
  cn::q3_write_entity(w, a, &b, false);
  a = b;
  b.pos.base[0] = 0.0f;
  b.event = 0;
  b.weapon = 7;
  b.ground_entity = cn::kQ3EntityWorld;
  b.legs_anim = 129;
  const cn::Q3EntityState second = b;
  cn::q3_write_entity(w, a, &b, false);
  const size_t before = w.bit;
  cn::q3_write_entity(w, b, &b, false);  // unchanged and not forced: nothing
  CHECK(w.bit == before);
  cn::q3_write_entity(w, b, &b, true);
  cn::q3_write_entity(w, b, nullptr, true);
  w.write_bits(cn::kQ3EntityNone, cn::kQ3EntityBits);
  CHECK(w.size() == want.size());
  CHECK(std::memcmp(buf, want.data(), want.size()) == 0);

  ge::gen3::BitReader r{{buf, w.size()}};
  cn::Q3EntityState got{}, zero{};
  CHECK(r.read_bits(cn::kQ3EntityBits) == 37);
  CHECK(cn::q3_read_entity(r, zero, got, 37));
  cn::Q3EntityState first_read = first;
  first_read.pos.delta[2] = 0.0f;  // the sign of a zero does not cross
  CHECK(same(got, first_read));
  CHECK(r.read_bits(cn::kQ3EntityBits) == 37);
  CHECK(cn::q3_read_entity(r, got, got, 37));  // read in place
  cn::Q3EntityState second_read = second;
  second_read.pos.delta[2] = 0.0f;
  CHECK(same(got, second_read));
  CHECK(r.read_bits(cn::kQ3EntityBits) == 37);
  cn::Q3EntityState again{};
  CHECK(cn::q3_read_entity(r, got, again, 37) && same(again, got));
  CHECK(r.read_bits(cn::kQ3EntityBits) == 37);
  CHECK(!cn::q3_read_entity(r, got, again, 37) && again.number == cn::kQ3EntityNone);
  CHECK(r.read_bits(cn::kQ3EntityBits) == cn::kQ3EntityNone);
  CHECK(!r.damaged && !r.run_out());
}

TEST(the_player_state_matches_the_measured_bytes_and_reads_back) {
  const auto want =
      hex("a7 67 f8 35 d2 df af 27 28 70 65 c6 46 2f 13 6c 9a 0c 7f 24 c9 6c 49 43 "
          "49 bc d9 9f 37 57 01 90 14 b9 40 f2 cd 76 9a 97 24 c9 48 7f 17 ef bb 24 "
          "19 e9 7c 7c 56 0e 8d 89 5f f7 39 3e 1f 00 00 80 05 bc c5 16 02");
  uint8_t buf[512] = {};
  ge::gen3::BitWriter w{buf};
  cn::Q3PlayerState b{};
  b.command_time = 5000;
  b.origin[0] = 100.0f;
  b.origin[1] = -200.5f;
  b.origin[2] = 24.0f;
  b.velocity[0] = 320.0f;
  b.view_angles[1] = 179.99f;
  b.weapon_time = -50;
  b.move_time = -1;
  b.view_height = 26;
  b.gravity = 800;
  b.speed = 320;
  b.ground_entity = cn::kQ3EntityWorld;
  b.weapon = 5;
  b.stats[0] = 100;
  b.stats[3] = -1;
  b.persistant[1] = 7;
  b.ammo[2] = 50;
  b.ammo[5] = -1;
  b.powerups[1] = 999999;
  b.loop_sound = 3;
  b.jumppad_entity = 1000;
  b.ping = 44;  // never sent
  b.client = 2;
  b.event_sequence = 3;
  b.events[0] = 9;
  b.event_parms[0] = 255;
  const cn::Q3PlayerState first = b;
  cn::q3_write_player(w, nullptr, b);
  cn::Q3PlayerState a = b;
  b.command_time = 5008;
  b.origin[0] = 100.125f;
  b.view_height = -8;
  b.stats[0] = 95;
  const cn::Q3PlayerState second = b;
  cn::q3_write_player(w, &a, b);
  cn::q3_write_player(w, &b, b);
  CHECK(w.size() == want.size());
  CHECK(std::memcmp(buf, want.data(), want.size()) == 0);

  ge::gen3::BitReader r{{buf, w.size()}};
  cn::Q3PlayerState got{};
  cn::q3_read_player(r, nullptr, got);
  cn::Q3PlayerState first_read = first;
  first_read.ping = 0;
  CHECK(same(got, first_read));
  cn::q3_read_player(r, &got, got);  // read in place
  cn::Q3PlayerState second_read = second;
  second_read.ping = 0;
  CHECK(same(got, second_read));
  cn::Q3PlayerState third{};
  cn::q3_read_player(r, &got, third);
  CHECK(same(third, got));
  CHECK(!r.damaged && !r.run_out());
}

TEST(commands_match_the_measured_bytes_and_read_back) {
  const auto want =
      hex("28 06 6c 4f 5e 9f 57 b2 3c e5 ae 7f 14 03 b6 af dc 6b 43 d5 30 cf 6f 51 "
          "2b bd 7e b5 4d 54 07 b8 26 5b 6e d9 21 00");
  uint8_t buf[256] = {};
  ge::gen3::BitWriter w{buf};
  cn::Q3Command a{}, b{};
  b.server_time = 100000;
  b.angles[0] = -500;
  b.angles[1] = 40000;
  b.forward_move = 127;
  b.right_move = -127;
  b.buttons = 2049;
  b.weapon = 7;
  const cn::Q3Command c1 = b;
  cn::q3_write_command(w, a, b);
  cn::q3_write_command_keyed(w, 0x5A5A1234u, a, b);
  a = b;
  b.server_time += 8;
  const cn::Q3Command c2 = b;
  cn::q3_write_command_keyed(w, 0x5A5A1234u, a, b);
  a = b;
  b.server_time += 13;
  b.up_move = -10;
  b.angles[2] = 1;
  const cn::Q3Command c3 = b;
  cn::q3_write_command_keyed(w, 0xDEADBEEFu, a, b);
  cn::q3_write_command(w, a, b);
  CHECK(w.size() == want.size());
  CHECK(std::memcmp(buf, want.data(), want.size()) == 0);

  // Angles cross as their low 16 bits.
  auto sent = [](cn::Q3Command c) {
    for (int32_t& angle : c.angles) angle &= 0xFFFF;
    return c;
  };
  ge::gen3::BitReader r{{buf, w.size()}};
  cn::Q3Command zero{}, got{};
  cn::q3_read_command(r, zero, got);
  CHECK(same(got, sent(c1)));
  got = {};
  cn::q3_read_command_keyed(r, 0x5A5A1234u, zero, got);
  CHECK(same(got, sent(c1)));
  cn::q3_read_command_keyed(r, 0x5A5A1234u, got, got);  // read in place: only the time moved
  CHECK(got.server_time == c2.server_time && got.angles[1] == 40000);
  cn::Q3Command third{};
  cn::q3_read_command_keyed(r, 0xDEADBEEFu, got, third);
  CHECK(third.up_move == -10 && third.angles[2] == 1 && third.server_time == c3.server_time);
  CHECK(third.angles[0] == (-500 & 0xFFFF) && third.buttons == 2049 && third.right_move == -127);
  cn::Q3Command fourth{};
  cn::q3_read_command(r, got, fourth);
  CHECK(same(fourth, third));
  CHECK(!r.damaged && !r.run_out());
}

TEST(a_seeded_run_of_entity_deltas_holds_its_measured_digest) {
  // 200 deltas, each changing up to 12 words of the record to zeros, small numbers, whole and
  // fractional floats and any bits; the digest is of every written byte, as the game's own
  // program writes them.
  uint32_t seed = 12345, digest = 2166136261u;
  auto next = [&seed] {
    seed = seed * 1664525u + 1013904223u;
    return seed >> 8;
  };
  cn::Q3EntityState a{};
  for (int k = 0; k < 200; k++) {
    uint8_t buf[512] = {};
    ge::gen3::BitWriter w{buf};
    cn::Q3EntityState b = a;
    b.number = int32_t(next() % 1023);
    const int changes = 1 + int(next() % 12);
    int32_t* words = reinterpret_cast<int32_t*>(&b);
    for (int i = 0; i < changes; i++) {
      int32_t& word = words[1 + next() % 51];
      const uint32_t r = next();
      switch (r % 5) {
        case 0:
          word = 0;
          break;
        case 1:
          word = int32_t(r % 256);
          break;
        case 2:
          word = std::bit_cast<int32_t>(float(int(r % 9000) - 4500));
          break;
        case 3:
          word = std::bit_cast<int32_t>(float(int(r % 100000) - 50000) / 16.0f);
          break;
        default:
          word = int32_t(r * 2654435761u);
      }
    }
    cn::q3_write_entity(w, a, &b, true);
    CHECK(!w.overflowed);
    for (size_t i = 0; i < w.size(); i++) digest = (digest ^ buf[i]) * 16777619u;

    // And back: integer fields cross as their table's bits, so compare a second write.
    ge::gen3::BitReader r{{buf, w.size()}};
    cn::Q3EntityState got{};
    CHECK(r.read_bits(cn::kQ3EntityBits) == b.number);
    CHECK(cn::q3_read_entity(r, a, got, b.number));
    CHECK(!r.damaged && !r.run_out());
    uint8_t buf2[512] = {};
    ge::gen3::BitWriter w2{buf2};
    cn::q3_write_entity(w2, a, &got, true);
    ge::gen3::BitReader r2{{buf2, w2.size()}};
    cn::Q3EntityState got2{};
    r2.read_bits(cn::kQ3EntityBits);
    cn::q3_read_entity(r2, a, got2, b.number);
    CHECK(same(got, got2));
    a = b;
  }
  CHECK_MSG(digest == 0x0505d64fu, "the run's digest moved: " + std::to_string(digest));
}

TEST(a_field_count_past_the_table_is_damage) {
  uint8_t buf[64] = {};
  ge::gen3::BitWriter w{buf};
  w.write_bits(0, 1);  // not removed
  w.write_bits(1, 1);  // fields follow
  w.write_byte(52);
  ge::gen3::BitReader r{{buf, w.size()}};
  cn::Q3EntityState from{}, to{};
  from.weapon = 3;
  CHECK(cn::q3_read_entity(r, from, to, 9));
  CHECK(r.damaged && to.weapon == 3 && to.number == 9);

  ge::gen3::BitWriter pw{buf};
  pw.write_byte(49);
  ge::gen3::BitReader pr{{buf, pw.size()}};
  cn::Q3PlayerState ps{};
  cn::q3_read_player(pr, nullptr, ps);
  CHECK(pr.damaged);
}

}  // namespace
