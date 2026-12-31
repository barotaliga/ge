// The MVDZ format (games/shooters_edge/games/q1/net/mvdz.hpp) against its own test files
// (tests/golden/mvdz/, under their MIT licence there): each valid file gives the recording its
// SHA-256 names, each hostile one is refused with a reason, and each `*.normal.*` recording packs
// back to the same file. Then our own recordings: packed smaller than zstd packs them, played
// through `open_demo`, described with the plain recording's SHA-256, converted and unpacked by the
// player's tool byte for byte; and a `.mvdz` written as zstd frames, which still plays.
//
// ge:summary Tests MVDZ: its test files read, refused and written byte for byte; .mvdz demos played
// ge:keywords test mvdz packed-demo golden hostile round-trip open_demo metadata convert unpack
// ge:skill shooter testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "assets/sha256.hpp"
#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/demos/demo_check.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/net/mvdz.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zstd.hpp"

namespace cl = shooters_edge::client;
namespace sn = shooters_edge::net;

namespace {

using Bytes = std::vector<uint8_t>;

const std::string kFiles = std::string(GE_SOURCE_DIR) + "/tests/golden/mvdz/";

Bytes read(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct Vector {
  std::string file, holds;
};

std::vector<Vector> vectors() {
  std::vector<Vector> out;
  std::ifstream in(kFiles + "MANIFEST.tsv");
  for (std::string line; std::getline(in, line);) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream row(line);
    Vector v;
    std::getline(row, v.file, '\t');
    std::getline(row, v.holds, '\t');
    out.push_back(std::move(v));
  }
  return out;
}

Bytes recording() {
  return cl::write_multiview_demo(cl::loop_script("halls", {64, 32, 24}, 160, 600));
}

Bytes packed(const Bytes& plain) {
  Bytes out;
  std::string error;
  CHECK_MSG(sn::mvdz_pack(plain, out, error), error);
  return out;
}

}  // namespace

TEST(the_formats_own_files_read_refuse_and_write_the_same) {
  const std::vector<Vector> all = vectors();
  CHECK(all.size() > 50);
  for (const Vector& v : all) {
    const Bytes file = read(kFiles + v.file);
    Bytes plain;
    std::string error;
    const bool good = sn::mvdz_unpack(file, plain, error);
    if (v.holds.starts_with("error")) {
      CHECK_MSG(!good && plain.empty() && !error.empty(), v.file);
      continue;
    }
    CHECK_MSG(good && ge::assets::sha256_hex(plain) == v.holds, v.file + ": " + error);
    if (v.file.find(".normal.") == std::string::npos) continue;
    CHECK_MSG(packed(plain) == file, v.file + " packs to other bytes");
  }
  // A file's SHA-256 is only what its packer said: this one says another recording's, and opens.
  const Bytes claims = read(kFiles + "claims.mvdz");
  Bytes plain;
  sn::MvdzInfo info;
  std::string error;
  CHECK_MSG(sn::mvdz_unpack(claims, plain, error), error);
  CHECK(sn::mvdz_info(claims, info, error) && info.sha256 != ge::assets::sha256(plain));
}

TEST(what_it_says_of_itself_needs_no_unpacking) {
  const Bytes plain = recording();
  sn::MvdzInfo info;
  std::string error;
  CHECK_MSG(sn::mvdz_info(packed(plain), info, error), error);
  CHECK(info.size == plain.size());
  CHECK(info.duration_ms > 0);
  CHECK(info.sha256 == ge::assets::sha256(plain));
}

TEST(a_packed_recording_plays_and_is_described) {
  const Bytes plain = recording();
  const Bytes file = packed(plain);
  CHECK(file.size() < ge::vfs::zstd_pack(plain).size());
  std::string error;
  cl::Demo d;
  CHECK_MSG(cl::open_demo(file, d, error), error);
  CHECK(d.state.format == cl::DemoFormat::multiview && d.bytes == plain);
  CHECK(d.archive != nullptr && std::string(d.archive) == "mvdz");
  // Inside another wrapping too.
  CHECK_MSG(cl::open_demo(ge::vfs::write_gzip(file, "final.mvdz"), d, error), error);
  CHECK(d.bytes == plain);
  // One written as zstd frames under the same ending.
  CHECK_MSG(cl::open_demo(ge::vfs::zstd_pack(plain), d, error), error);
  CHECK(d.bytes == plain && d.archive == nullptr);

  cl::DemoFacts facts;
  CHECK_MSG(cl::check_demo_bytes(file, cl::qw_adapter(), facts, error), error);
  CHECK(cl::facts_line(facts).ends_with("MVDZ"));

  bool described = false;
  for (const auto& reader : cl::demo_metadata_readers()) {
    if (!reader.mine(file, "final.mvdz")) continue;
    ge::replay::metadata::Demo told, same;
    CHECK_MSG(reader.read(file, "final.mvdz", told, error), error);
    CHECK_MSG(reader.read(plain, "final.mvd", same, error), error);
    CHECK(told.game == "quakeworld" && told.content_sha256 == ge::assets::sha256_hex(plain));
    CHECK(told.recording && same.recording && told.recording->type == same.recording->type);
    Bytes own = file;
    CHECK(!reader.embed(own, "final.mvdz", told, error) && own == file);
    described = true;
    break;
  }
  CHECK(described);
}

TEST(damage_is_refused_in_words) {
  Bytes file = packed(recording());
  file[file.size() / 2] ^= 4;
  cl::Demo d;
  std::string error;
  CHECK(!cl::open_demo(file, d, error));
  CHECK_MSG(error.find("damaged") != std::string::npos, error);
  file.resize(file.size() / 2);
  CHECK(!cl::open_demo(file, d, error));
}

TEST(the_packing_is_quakes_rows) {
  const cl::DemoPacking* p = cl::demo_packing_by_ending("mvdz");
  CHECK(p != nullptr && p == cl::demo_packing_of(read(kFiles + "empty.normal.mvdz")));
  CHECK(cl::demo_packing_by_ending("mvd") == nullptr);
  Bytes b = recording();
  const Bytes plain = b;
  std::string error;
  CHECK(cl::unwrap_recording(b, error) && b == plain);  // in no packing: as it was
}
