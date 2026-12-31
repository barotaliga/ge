// engine/vfs/write_archive.hpp: the pack's own bytes while every path fits one, a zip the search
// path mounts when one does not, and what neither holds refused.
//
// ge:summary Test: files written as one mountable archive, a pack or a zip by their paths' length
// ge:keywords test vfs write_archive pack zip long-path
// ge:skill vfs testing
#include "vfs/write_archive.hpp"

#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace vfs = ge::vfs;

TEST(an_archive_is_a_pack_until_a_path_is_too_long_for_one) {
  using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;
  const std::string fits(55, 'a'), past(56, 'b');
  Files files = {{fits, {1, 2}}};
  std::vector<uint8_t> out, pak;
  std::string error;
  CHECK(vfs::write_archive(files, &out, &error) && vfs::write_pak(files, &pak, &error));
  CHECK(out == pak);
  files.push_back({past, {3, 4, 5}});
  CHECK_MSG(vfs::write_archive(files, &out, &error), error);
  vfs::SearchPath sp;
  CHECK_MSG(vfs::add_archive(&sp, "one", out, "", &error), error);
  for (const auto& [name, data] : files) {
    const vfs::FileRef* f = vfs::find(sp, name);
    std::vector<uint8_t> got;
    CHECK(f != nullptr && vfs::read(sp, *f, &got, &error) && got == data);
  }
  CHECK(!vfs::write_archive({{past, {}}, {"", {}}}, &out, &error));
  CHECK(!vfs::write_archive({{std::string(70000, 'c'), {}}}, &out, &error) &&
        error.find("70000 bytes") != std::string::npos);
}
