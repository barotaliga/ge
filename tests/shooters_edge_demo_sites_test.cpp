// games/shooters_edge/client/demos/demo_sites.hpp: a game's own archive looked into through reads
// of its pieces alone, a recording taken out whole, and one cut short or damaged refused with a
// reason.
//
// ge:summary Test: a game's archive of recordings read where it lies, one recording taken out
// ge:keywords test demo-sites archive-kind site-reading ranged-reads net-demos
// ge:skill replay testing
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/demos/demo_sites.hpp"
#include "shooters_edge/games/q1/client/q1_demo_dzip.hpp"

namespace cl = shooters_edge::client;
namespace gr = ge::replay;

TEST(a_games_archive_is_read_in_pieces) {
  const cl::DemoArchive* game = cl::demo_archive_by_ending("dz");
  if (game == nullptr) return ge::test::skip("no game with an archive of its own is built");
  std::vector<uint8_t> first(9000), second(5000);
  for (size_t i = 0; i < first.size(); i++) first[i] = static_cast<uint8_t>(i * 7 % 251);
  for (size_t i = 0; i < second.size(); i++) second[i] = static_cast<uint8_t>(i % 13);
  std::vector<uint8_t> dz =
      cl::dzip_write({{"runs/a.dem", 0, first, first}, {"runs/b.dem", 0, second, second}});
  uint64_t read = 0;
  const auto from = [&](uint64_t at, std::span<uint8_t> out) {
    if (at + out.size() > dz.size()) return false;
    std::copy_n(dz.begin() + static_cast<std::ptrdiff_t>(at), out.size(), out.begin());
    read += out.size();
    return true;
  };
  const gr::ArchiveKind kind = cl::archive_kind(*game);
  CHECK(kind.ending == ".dz");
  std::vector<gr::ArchivedRecording> in;
  std::string why;
  CHECK_MSG(kind.list(from, dz.size(), in, why), why);
  CHECK(in.size() == 2 && read < dz.size() / 2);  // the head and the directory alone
  if (in.size() != 2) return;
  CHECK(in[0].name == "runs/a.dem" && in[0].bytes == first.size());
  std::vector<uint8_t> out;
  CHECK_MSG(kind.take(from, dz.size(), in[1], out, why), why);
  CHECK(out == second);
  out.clear();
  CHECK_MSG(kind.take(from, dz.size(), in[0], out, why), why);
  CHECK(out == first);
  why.clear();
  CHECK(!kind.take(from, 40, in[1], out, why) && !why.empty());
  dz[60] ^= 0x55;  // in the first one's bytes
  why.clear();
  CHECK(!kind.take(from, dz.size(), in[0], out, why) && !why.empty());
  CHECK(!kind.list(from, 3, in, why));
}

TEST(a_site_is_read_in_the_games_words) {
  const gr::SiteReading how = cl::site_reading("q1", {".mvd"});
  CHECK(how.plays == "q1" && how.endings.size() == 1);
  gr::RecordingFacts f;
  how.by_name("duel_ada_vs_gus[dm2]261018-2210.mvd", f);
  CHECK(f.map == "dm2" && f.mode == "1on1");
}
