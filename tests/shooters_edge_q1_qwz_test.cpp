// Qizmo's packed recordings (games/shooters_edge/games/q1/net/qwz.hpp) without Qizmo: the files the
// reader needs are invented here (a table of counts, word lists, and a program that holds them
// the way the real one does), and a small encoder writes recordings against them. So every rule
// of the format is held but the real table's numbers, which are the player's.
//
// Whole recordings written as packets that stay as they were; packets told by what changed, read
// back message by message; a file cut short, damaged, or cut before the match; what the player
// reads without the files; the metadata; and how the game and its tool take one.
//
// ge:summary Tests .qwz with an invented Qizmo: recordings packed here read back, cut, played
// ge:keywords test qwz qizmo packed-demo range-coder encoder round-trip truncated missing-files
// ge:skill shooter testing
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/sha256.hpp"
#include "check.hpp"
#include "core/prng.hpp"
#include "net/wire.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/net/qizmo_files.hpp"
#include "shooters_edge/games/q1/net/qw_svc.hpp"
#include "shooters_edge/games/q1/net/qwz.hpp"
#include "temp_dir.hpp"

namespace cl = shooters_edge::client;
namespace sn = shooters_edge::net;
namespace gn = ge::net;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;

void put32(Bytes& b, uint32_t v) {
  for (int i = 0; i < 4; i++) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
uint32_t get32(const Bytes& b, size_t at) {
  uint32_t v = 0;
  for (size_t i = 0; i < 4; i++) v |= uint32_t{b[at + i]} << (8 * i);
  return v;
}

// --- an invented Qizmo ---

// Every row's counts are its own, so a symbol read against the wrong row comes out wrong.
// As in the real one a packet kept as it came is rare, which is how a file is told from others.
Bytes counts() {
  Bytes b;
  for (uint32_t r = 0; r < sn::kQizmoRows; r++)
    for (uint32_t s = 0; s < sn::kQizmoSymbols; s++)
      put32(b, r == 242 && s == 0 ? 1 : 32 + (s * 7 + r * 13) % 31);
  return b;
}

// A program of one loaded part: the strings, the words' addresses, a gap, the models' and sounds'.
Bytes program(size_t words = sn::kQizmoWords) {
  constexpr uint32_t kBase = 0x08048000;
  Bytes b(52 + 32, 0);
  const std::array<uint8_t, 6> magic = {0x7f, 'E', 'L', 'F', 1, 1};
  std::ranges::copy(magic, b.begin());
  const auto poke = [&](size_t at, uint32_t v) {
    for (size_t i = 0; i < 4; i++) b[at + i] = static_cast<uint8_t>(v >> (8 * i));
  };
  poke(28, 52);           // where the parts are told
  b[42] = 32, b[44] = 1;  // how long each is, and how many
  poke(52, 1);            // loaded
  poke(52 + 8, kBase);    // there, from the file's start
  std::vector<uint32_t> first, second;
  const auto text = [&](std::vector<uint32_t>& list, const std::string& s) {
    list.push_back(kBase + static_cast<uint32_t>(b.size()));
    b.insert(b.end(), s.begin(), s.end());
    b.push_back(0);
  };
  const auto numbered = [](std::string_view head, size_t i, std::string_view tail) {
    const std::string n = std::to_string(1000 + i).substr(1);
    return std::string(head) + n + std::string(tail);
  };
  for (size_t i = 0; i < words; i++) text(first, numbered("word", i, " "));
  for (size_t i = 0; i + 1 < sn::kQizmoModels; i++) text(second, numbered("progs/m", i, ".mdl"));
  text(second, "progs/player.mdl");
  for (size_t i = 0; i < sn::kQizmoSounds; i++) text(second, numbered("misc/s", i, ".wav"));
  while (b.size() % 4 != 0) b.push_back(0);
  put32(b, 0);
  for (const uint32_t a : first) put32(b, a);
  put32(b, 0);
  for (const uint32_t a : second) put32(b, a);
  put32(b, 0);
  poke(52 + 16, static_cast<uint32_t>(b.size()));
  return b;
}

const sn::QizmoFiles& files() {
  static const sn::QizmoFiles f = [] {
    sn::QizmoFiles out;
    std::string error;
    CHECK_MSG(sn::read_qizmo_files(counts(), program(), out, error), error);
    return out;
  }();
  return f;
}

// The files as the player's own while one of these lives.
struct Given {
  Given() { sn::use_qizmo_files(std::make_shared<const sn::QizmoFiles>(files())); }
  ~Given() { sn::use_qizmo_files(nullptr); }
  Given(const Given&) = delete;
  Given& operator=(const Given&) = delete;
};

// --- the encoder ---

// The signed byte a 16-bit change begins with; what is left of it is whole 256s.
int low_part(uint16_t v) { return (v & 0xff) < 128 ? v & 0xff : (v & 0xff) - 256; }

class Coder {
 public:
  void symbol(std::span<const uint32_t> bounds, size_t s) {
    while (width_ < (1u << 24)) shift();
    const uint64_t width = width_;
    const auto from = s == 0 ? 0u : static_cast<uint32_t>(bounds[s - 1] * width >> 32);
    add(from);
    width_ = static_cast<uint32_t>(bounds[s] * width >> 32) - 1 - from;
  }
  Bytes end() {
    add(width_ / 2);
    for (int i = 0; i < 4; i++) shift();
    return out_;
  }

 private:
  void add(uint32_t v) {
    const uint32_t was = low_;
    low_ += v;
    if (low_ >= was) return;
    size_t i = out_.size();  // the carry, through every byte it fills
    while (i > 0) {
      i--;
      if (++out_[i] != 0) break;
    }
  }
  void shift() {
    out_.push_back(static_cast<uint8_t>(low_ >> 24));
    low_ <<= 8;
    width_ = width_ << 8 | 0xff;
  }
  Bytes out_;
  uint32_t low_ = 0, width_ = 0xffffffffu;
};

enum Record : uint8_t { kCommand, kPacket, kSequence, kEnd };

struct Packer {
  Coder c;
  uint32_t mask = 0;
  std::array<uint16_t, 6> numbers{};
  std::array<uint16_t, 3> turning{};
  uint8_t buttons = 0, msec = 0, impulse = 8, step = 0;
  uint32_t now = 0;

  void row(size_t r, size_t symbol) { c.symbol(files().rows[r], symbol & 0xff); }
  void text(size_t pair, size_t symbol) { c.symbol(files().pairs[pair], symbol); }
  void record(Record r) {
    static constexpr std::array<uint32_t, 4> kRecords = {0x80000000u, 0xfffffc00u, 0xfffffe00u,
                                                         0xffffffffu};
    c.symbol(kRecords, r);
  }

  void plain(std::span<const uint8_t> packet) {
    record(kPacket);
    row(242, 0);
    row(131, packet.size());
    row(131, packet.size() >> 8);
    for (const uint8_t b : packet) row(131, b);
  }
  void sequence(std::span<const uint8_t> eight) {
    record(kSequence);
    for (const uint8_t b : eight) row(131, b);
  }
  // A command of `ms` and what it holds, `later` ms after the last one.
  void command(uint8_t ms, const std::array<uint16_t, 6>& to, uint8_t press, uint8_t call,
               uint32_t later) {
    uint32_t want = 0;
    std::array<uint16_t, 6> change{};
    for (size_t i = 0; i < 6; i++) {
      auto d = static_cast<uint16_t>(to[i] - numbers[i]);
      if (i < 3) {
        const uint16_t turn = d;
        d = static_cast<uint16_t>(d - turning[i]);
        turning[i] = turn;
      }
      numbers[i] = to[i];
      change[i] = d;
      if (d != 0) want |= 3u << (2 * i);
    }
    if (press != buttons) want |= 0x1000;
    if (ms != msec) want |= 0x2000;
    if (call != impulse) want |= 0x4000;
    record(kCommand);
    const uint32_t told = want ^ (mask & 0x203f);
    mask = want;
    row(224, told);
    row(225, told >> 8);
    for (size_t i = 0; i < 6; i++) {
      if (!(want >> (2 * i) & 1)) continue;
      row(226 + 2 * i, change[i]);
      const int low = low_part(change[i]);
      row(227 + 2 * i, static_cast<uint32_t>(change[i] - low) >> 8);
    }
    if (want & 0x1000) row(238, press ^ buttons);
    if (want & 0x2000) row(240, ms - msec);
    if (want & 0x4000) row(239, call);
    buttons = press;
    msec = ms;
    impulse = call;
    row(241, later - step);
    step = static_cast<uint8_t>(later);
    now += later;
  }
  Bytes end() {
    record(kEnd);
    return c.end();
  }
};

struct Kept {
  float time = 0;
  uint8_t kind = 0;
  Bytes body;
};
std::vector<Kept> records(const Bytes& qwd) {
  std::vector<Kept> out;
  for (size_t at = 0; at + 5 <= qwd.size();) {
    Kept k;
    k.time = std::bit_cast<float>(get32(qwd, at));
    k.kind = qwd[at + 4];
    at += 5;
    size_t size = k.kind == kCommand ? 36 : 8;
    if (k.kind == kPacket) {
      size = get32(qwd, at);
      at += 4;
    }
    CHECK(at + size <= qwd.size());
    k.body.assign(qwd.begin() + static_cast<std::ptrdiff_t>(at),
                  qwd.begin() + static_cast<std::ptrdiff_t>(at + size));
    at += size;
    out.push_back(std::move(k));
  }
  return out;
}

// A recording whose packets all stay as they are.
Bytes packed(const Bytes& qwd) {
  Packer p;
  for (const Kept& k : records(qwd)) {
    if (k.kind == kPacket) p.plain(k.body);
    if (k.kind == kSequence) p.sequence(k.body);
    if (k.kind != kCommand) continue;
    std::array<uint16_t, 6> to{};
    for (size_t i = 0; i < 3; i++) {
      const float turn = std::bit_cast<float>(get32(k.body, 4 + 4 * i));
      to[i] = static_cast<uint16_t>(std::lround(turn * 65536 / 360));
      to[3 + i] = static_cast<uint16_t>(k.body[16 + 2 * i] | k.body[17 + 2 * i] << 8);
    }
    const auto ms = static_cast<uint32_t>(std::lround(k.time * 1000));
    p.command(k.body[0], to, k.body[22], k.body[23], ms - p.now);
  }
  return p.end();
}

Bytes recording(int frames = 72 * 3) {
  return cl::write_client_demo(cl::loop_script("halls", {0, 0, 24}, 64, frames));
}

Bytes unpacked(const Bytes& qwz, std::string& error) {
  Bytes out;
  CHECK_MSG(sn::qwz_unpack(qwz, files(), out, error), error);
  return out;
}

void add(Bytes& packet, const sn::SvcMsg& m) {
  Bytes b(4096);
  gn::Writer w = gn::make_writer(b.data(), b.size());
  CHECK(sn::write_svc(w, m, {}));
  packet.insert(packet.end(), b.begin(), b.begin() + static_cast<std::ptrdiff_t>(w.size));
}

sn::SvcMsg of(uint8_t id) {
  sn::SvcMsg m;
  m.id = id;
  return m;
}

// The map's loading: player 3 watched, a model and a sound the lists put elsewhere than Qizmo does,
// and entity 40 as the map begins.
Bytes loading() {
  Bytes p;
  put32(p, 0);
  put32(p, 0);
  sn::SvcMsg m = of(sn::svc::serverdata);
  m.ints = {sn::kProtocolVersion, 7, 3};
  m.strings = {"edge", "arena"};
  m.floats.assign(10, 320.0f);
  add(p, m);
  m = of(sn::svc::soundlist);
  m.ints = {0, 0};
  m.strings = {"misc/other.wav", "misc/s005.wav"};
  add(p, m);
  m = of(sn::svc::modellist);
  m.ints = {0, 0};
  m.strings = {"maps/arena.bsp", "progs/player.mdl", "progs/m004.mdl"};
  add(p, m);
  m = of(sn::svc::stufftext);
  m.strings = {"cmd spawn 7 0\n"};
  add(p, m);
  m = of(sn::svc::updateuserinfo);
  m.ints = {3, 44};
  m.strings = {"\\name\\bolt\\team\\red"};
  add(p, m);
  // Entity 40 by hand: the entity, its looks, then each place with its turn.
  p.insert(p.end(), {sn::svc::spawnbaseline, 40, 0, 3, 0, 0, 0, 64, 0, 0, 128, 0, 0, 192, 0, 0});
  return p;
}

std::vector<sn::SvcMsg> said(const Bytes& packet) {
  std::vector<sn::SvcMsg> out;
  gn::Reader r = gn::make_reader(packet.data() + 8, packet.size() - 8);
  while (gn::remaining(r) > 0) {
    sn::SvcMsg m;
    std::string error;
    CHECK_MSG(sn::read_svc(r, m, {}, error), error);
    if (!error.empty()) break;
    out.push_back(std::move(m));
  }
  return out;
}

constexpr std::array<uint16_t, 6> kStill{};

// The loading, then two packets told by what changed.
Packer told_by_changes() {
  Packer p;
  p.plain(loading());
  p.command(10, kStill, 0, 0, 10);
  p.record(kPacket);
  p.row(242, 1);  // the next number
  p.row(0, 0);    // on nothing
  for (const size_t mask : {0x7f, 0x00, 0x03}) p.row(mask == 0x7f ? 1 : mask == 0 ? 2 : 3, mask);
  const std::array<uint16_t, 3> at = {800, static_cast<uint16_t>(-160), 192};
  for (size_t i = 0; i < 3; i++) {
    const int low = low_part(at[i]);
    p.row(11 + 2 * i, at[i]);
    p.row(12 + 2 * i, static_cast<uint32_t>(at[i] - low) >> 8);
  }
  p.row(17, 5);                         // his frame
  p.row(31, 300 & 0xff), p.row(32, 1);  // his speed along x
  p.row(4, sn::svc::print);
  p.row(77, 2);
  for (const size_t s : {size_t{256 + 3}, size_t{' '}, size_t{288 + 10}, size_t{'!'}, size_t{0}})
    p.text(0, s);
  p.row(4, sn::svc::packetentities);
  p.row(41, 0x80 | 0x40 | 8);  // 8 past the players: a new one, moved
  p.row(43, 0x03);
  p.row(50, 16), p.row(51, 0);
  p.row(41, 0);
  p.row(4, sn::svc::sound);
  p.row(65, (40 << 3 | 1) & 0xff), p.row(66, (40 << 3 | 1) >> 8);
  p.row(69, 6);  // Qizmo's sixth sound
  p.row(70, 0);
  p.row(4, 0);
  p.command(10, kStill, 0, 0, 10);
  p.record(kPacket);
  p.row(242, 1);
  p.row(0, 1);                                  // on the one before
  p.row(1, 0x3f), p.row(2, 0), p.row(3, 0x03);  // nothing of his told
  p.row(4, sn::svc::playerinfo);
  p.row(5, 5);  // the player in slot 4
  p.row(6, 0x80 | 10);
  p.row(5, 0);
  p.row(4, 0);
  return p;
}

}  // namespace

TEST(a_recording_comes_back_record_by_record) {
  const Bytes qwd = recording(), file = packed(qwd);
  CHECK(sn::is_qwz(file) && !sn::is_qwz(qwd));
  std::string error;
  const Bytes back = unpacked(file, error);
  CHECK_MSG(error.empty(), error);
  const std::vector<Kept> was = records(qwd), is = records(back);
  CHECK(was.size() == is.size());
  for (size_t i = 0; i < was.size() && i < is.size(); i++) {
    CHECK(was[i].kind == is[i].kind);
    if (was[i].kind != kCommand) {
      CHECK(was[i].body == is[i].body);
      continue;
    }
    CHECK(std::abs(was[i].time - is[i].time) < 0.02f);
    CHECK(was[i].body[0] == is[i].body[0]);
    for (size_t k = 16; k < 24; k++) CHECK(was[i].body[k] == is[i].body[k]);
    for (size_t k = 0; k < 3; k++) {
      const float a = std::bit_cast<float>(get32(was[i].body, 4 + 4 * k));
      const float b = std::bit_cast<float>(get32(is[i].body, 4 + 4 * k));
      const float turn = std::abs(a - b);
      CHECK(std::min(turn, std::abs(turn - 360)) < 0.01f);
    }
  }
}

TEST(a_packet_told_by_what_changed_is_written_out_whole) {
  Packer p = told_by_changes();
  std::string error;
  const std::vector<Kept> all = records(unpacked(p.end(), error));
  CHECK_MSG(error.empty(), error);
  CHECK(all.size() == 5);
  if (all.size() != 5) return;
  CHECK(get32(all[2].body, 0) == 1 && get32(all[4].body, 0) == 2);

  const std::vector<sn::SvcMsg> first = said(all[2].body);
  CHECK(first.size() == 4);
  if (first.size() != 4) return;
  CHECK(first[0].id == sn::svc::playerinfo && first[0].player.slot == 3);
  CHECK(first[0].player.origin.x == 100 && first[0].player.origin.y == -20 &&
        first[0].player.origin.z == 24);
  CHECK(first[0].player.frame == 5 && first[0].player.velocity.x == 300);
  CHECK_MSG(first[1].strings[0] == "bolt word010 !", first[1].strings[0]);
  CHECK(first[2].ents.size() == 1 && first[2].ents[0].number == 40);
  CHECK(first[3].id == sn::svc::sound && first[3].ints[0] == 40 && first[3].ints[1] == 1);
  CHECK(first[3].ints[4] == 2);  // misc/s005.wav, the server's second
  CHECK(first[3].floats[0] == 10 && first[3].floats[1] == 16 && first[3].floats[2] == 24);

  // His speed goes on changing as it did, and he goes on as fast as he went.
  const std::vector<sn::SvcMsg> second = said(all[4].body);
  CHECK(second.size() == 2);
  if (second.size() != 2) return;
  CHECK(second[0].player.origin.x == 103 && second[0].player.velocity.x == 600);
  CHECK(second[1].player.slot == 4 && second[1].player.msec == 10);
}

TEST(what_was_whole_before_the_damage_is_kept_and_said) {
  const Bytes file = packed(recording());
  std::string error, whole;
  const size_t all = records(unpacked(file, whole)).size();
  Bytes cut(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(file.size() * 2 / 3));
  const size_t some = records(unpacked(cut, error)).size();
  CHECK(some > all / 3 && some < all && !error.empty());

  cut.resize(200);  // inside the map's loading
  Bytes out;
  CHECK(!sn::qwz_unpack(cut, files(), out, error) && out.empty() && !error.empty());

  // A packet that builds on one that never was.
  Packer p = told_by_changes();
  p.record(kPacket);
  p.row(242, 1);
  p.row(0, 9);
  const size_t before = records(unpacked(p.end(), error)).size();
  CHECK_MSG(before == 5 && error.find("builds on") != std::string::npos, error);
}

TEST(no_bytes_bring_the_reader_down) {
  ge::core::Rng rng = ge::core::make_rng(183);
  const Bytes head = packed(recording(8));
  Bytes all;
  for (int i = 0; i < 400; i++) {
    Bytes b(head.begin(), head.begin() + static_cast<std::ptrdiff_t>(head.size() * (i % 4) / 4));
    for (int k = 0; k < 3000; k++) b.push_back(static_cast<uint8_t>(ge::core::next(rng) * 256));
    Bytes out;
    std::string error;
    const bool opened = sn::qwz_unpack(b, files(), out, error);
    CHECK(opened != out.empty());
    if (opened) records(out);
    all.insert(all.end(), out.begin(), out.end());
  }
  CHECK(!all.empty());
}

TEST(qizmos_files_are_told_from_others) {
  sn::QizmoFiles out;
  std::string error;
  Bytes table = counts();
  table.pop_back();
  CHECK(!sn::read_qizmo_files(table, program(), out, error) &&
        error.find("compress.dat") != std::string::npos);
  CHECK(!sn::read_qizmo_files(counts(), program(sn::kQizmoWords - 1), out, error) &&
        error.find("word lists") != std::string::npos);
  CHECK(!sn::read_qizmo_files(counts(), {}, out, error));
  CHECK(files().words[10] == "word010 " && files().models.back() == "progs/player.mdl" &&
        files().sounds[5] == "misc/s005.wav");
}

TEST(without_qizmo_one_line_says_what_goes_where) {
  const fs::path root = fs::temp_directory_path() / "ge_qwz_test";
  ge::test::clear_dir(root);
  fs::create_directories(root / "qizmo");
  const Bytes file = packed(recording());
  const auto refused = [&] {
    sn::qizmo_look_in({});  // forgets what it read
    sn::qizmo_look_in({root});
    cl::Demo d;
    std::string error;
    CHECK(!cl::open_demo(file, d, error));
    CHECK_MSG(error.find((root / "qizmo").string()) != std::string::npos, error);
    CHECK(error.find('\n') == std::string::npos && error.find('`') == std::string::npos);
    return error;
  };
  std::string line = refused();
  CHECK_MSG(line.find("compress.dat") != std::string::npos &&
                line.find("Qizmo 2.91") != std::string::npos,
            line);
  const auto write = [&](const char* name, const Bytes& b) {
    std::ofstream(root / "qizmo" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  };
  write("qizmo", program());
  line = refused();
  CHECK_MSG(line.find("no compress.dat") != std::string::npos, line);
  write("compress.dat", counts());
  line = refused();
  CHECK_MSG(line.find("is not Qizmo 2.91's") != std::string::npos, line);

  // Its name's date is all that is known of it then.
  ge::replay::metadata::Demo told;
  std::string error;
  for (const auto& reader : cl::demo_metadata_readers()) {
    if (!reader.mine(file, "duel_halls_2004-03-12.qwz")) continue;
    CHECK(!reader.read(file, "duel_halls_2004-03-12.qwz", told, error) && !error.empty());
    break;
  }
  CHECK(told.game == "quakeworld" && told.recording && told.recording->type == "qwz");
  CHECK(told.start && told.start->starts_with("2004-03-12"));
  sn::qizmo_look_in({});
  ge::test::clear_dir(root);
}

TEST(one_plays_and_is_described_as_the_recording_inside) {
  const Given given;
  const Bytes file = packed(recording());
  std::string error;
  const Bytes plain = unpacked(file, error);
  cl::Demo d;
  CHECK_MSG(cl::open_demo(file, d, error), error);
  CHECK(d.bytes == plain && d.state.format == cl::DemoFormat::client && !d.truncated);
  CHECK(d.archive != nullptr && std::string_view(d.archive) == "qwz");
  const Bytes cut(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(file.size() / 2));
  CHECK(cl::open_demo(cut, d, error) && d.truncated);

  bool described = false;
  for (const auto& reader : cl::demo_metadata_readers()) {
    if (!reader.mine(file, "a.qwd")) continue;  // named as the plain one, as some are
    ge::replay::metadata::Demo told, same;
    CHECK_MSG(reader.read(file, "a.qwz", told, error), error);
    CHECK_MSG(reader.read(plain, "a.qwd", same, error), error);
    CHECK(told.content_sha256 == ge::assets::sha256_hex(plain));
    same.content_sha256 = told.content_sha256;
    CHECK(ge::replay::metadata::write_metadata(told) == ge::replay::metadata::write_metadata(same));
    described = true;
    break;
  }
  CHECK(described);
}

TEST(the_packing_is_only_read) {
  const cl::DemoPacking* p = cl::demo_packing_by_ending("qwz");
  CHECK(p != nullptr && p->pack == nullptr && p->look_in != nullptr);
  CHECK(p != nullptr && p == cl::demo_packing_of(packed(recording())));
  for (const Bytes& other :
       {recording(), cl::write_single_demo(cl::loop_script("halls", {}, 64, 9)),
        cl::write_multiview_demo(cl::loop_script("halls", {}, 64, 9))})
    CHECK(!sn::is_qwz(other));
}
