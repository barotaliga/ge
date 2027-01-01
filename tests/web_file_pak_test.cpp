// engine/web/file_pak.hpp: what a browser lacks asked for in parts, and a pak that is not theirs.
//
// ge:summary Test: the files a browser lacks as paks: the parts, the URL both ways, the split
// ge:keywords test web file_pak pak_asks pak_hashes split_pak
// ge:skill net testing
#include "web/file_pak.hpp"

#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "vfs/pak.hpp"

namespace gw = ge::web;

namespace {

std::string sha(size_t i) {
  const std::string n = std::to_string(i);
  return std::string(8 - n.size(), '0') + n + std::string(56, 'a');
}

}  // namespace

TEST(parts_end_at_a_number_of_files_and_at_a_size) {
  std::vector<gw::ListedFile> files;
  std::vector<size_t> which;
  for (size_t i = 0; i < 120; i++) files.push_back({sha(i), 10, "f"});
  files[3].bytes = gw::kPakBytes + 1;  // alone
  for (size_t i = 1; i < 120; i++) which.push_back(i);
  const auto asks = gw::pak_asks(files, which);
  CHECK(asks.size() == 5 && asks[0].files == std::vector<size_t>({1, 2}));
  CHECK(asks[1].files == std::vector<size_t>({3}) && asks[2].files.size() == gw::kPakFiles);
  CHECK(asks[3].files.size() == gw::kPakFiles && asks[4].files.size() == 16);
  std::vector<std::string> shas;
  CHECK(asks[2].url.size() < 4096 && asks[2].url.rfind("/content/pak?f=", 0) == 0);
  CHECK(gw::pak_hashes(asks[2].url.substr(asks[2].url.find('=') + 1), shas));
  CHECK(shas == asks[2].shas);
  CHECK(gw::pak_asks(files, {}).empty());
}

TEST(only_hashes_are_asked_for) {
  std::vector<std::string> shas, many;
  for (const std::string& bad : {std::string(), sha(1) + ",", sha(1) + "," + "../x",
                                 sha(1) + sha(2), std::string(64, 'A'), sha(1).substr(1)})
    CHECK_MSG(!gw::pak_hashes(bad, shas), bad);
  std::string f;
  for (size_t i = 0; i <= gw::kPakFiles; i++) f += (i ? "," : "") + sha(i);
  CHECK(!gw::pak_hashes(f, shas));
}

TEST(a_pak_of_other_files_is_refused) {
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{gw::pak_name(sha(1)), {1}}, {gw::pak_name(sha(2)), {2, 2}}}, &pak,
                           &error));
  std::vector<std::span<const uint8_t>> out;
  CHECK(gw::split_pak(pak, {sha(1), sha(2)}, out, error) && out.size() == 2 && out[1].size() == 2);
  CHECK(!gw::split_pak(pak, {sha(2), sha(1)}, out, error));
  CHECK(!gw::split_pak(pak, {sha(1)}, out, error));
  pak.resize(pak.size() - 1);
  CHECK(!gw::split_pak(pak, {sha(1), sha(2)}, out, error));
}
