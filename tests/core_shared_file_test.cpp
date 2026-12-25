// engine/core/shared_file: two holders of one file share its bytes, by any name the file has; a
// file replaced or grown is a new file to the next who asks while the old holders keep theirs; the
// bytes outlive the file's removal; and a missing file or a folder is refused.
//
// ge:summary Test: a file's bytes shared by its holders, a replaced file told apart, threads
// ge:keywords test shared-file share_file mmap one-copy replaced grown removed threads
// ge:skill testing
#include "core/shared_file.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "check.hpp"
#include "core/replace_file.hpp"

namespace {

namespace fs = std::filesystem;
using ge::core::FileBytes;
using ge::core::share_file;

struct Folder {
  fs::path at = fs::temp_directory_path() / "ge_core_shared_file_test";
  Folder() {
    fs::remove_all(at);
    fs::create_directories(at);
  }
  ~Folder() {
    std::error_code ec;
    fs::remove_all(at, ec);
  }
};

void put(const fs::path& p, std::string_view text, std::ios::openmode how = std::ios::trunc) {
  std::ofstream(p, std::ios::binary | std::ios::out | how) << text;
}

std::string text(const FileBytes& b) { return {b.begin(), b.end()}; }

TEST(every_holder_of_a_file_shares_one_copy) {
  const Folder dir;
  put(dir.at / "a", "the bytes");
  put(dir.at / "same", "the bytes");
  FileBytes one, two, other;
  CHECK(share_file(dir.at / "a", one));
  CHECK(share_file(dir.at / "." / "a", two));
  CHECK(share_file(dir.at / "same", other));
  CHECK(text(one) == "the bytes");
  CHECK(one.data() == two.data());
  CHECK(one.data() != other.data());  // alike, and still another file
  const uint8_t* at = one.data();
  one = {};
  CHECK(text(two) == "the bytes");
  const FileBytes copy = two;
  CHECK(copy.data() == at);
  const FileBytes part = copy.part(std::span<const uint8_t>(copy).subspan(4, 5));
  CHECK(text(part) == "bytes");
}

TEST(a_file_written_again_is_a_new_file) {
  const Folder dir;
  put(dir.at / "a", "first");
  FileBytes first, second, third;
  CHECK(share_file(dir.at / "a", first));
  std::string why;
  CHECK_MSG(ge::core::replace_file(dir.at / "a", std::string_view("other, longer"), &why), why);
  CHECK(share_file(dir.at / "a", second));
  CHECK(text(first) == "first");
  CHECK(text(second) == "other, longer");
  put(dir.at / "a", " and grown", std::ios::app);
  CHECK(share_file(dir.at / "a", third));
  CHECK(text(third) == "other, longer and grown");
  CHECK(text(second) == "other, longer");
  fs::remove(dir.at / "a");
  CHECK(text(third) == "other, longer and grown");
}

TEST(what_cannot_be_read_is_refused) {
  const Folder dir;
  FileBytes b;
  put(dir.at / "empty", "");
  put(dir.at / "a", "x");
  CHECK(share_file(dir.at / "a", b));
  CHECK(!share_file(dir.at / "missing", b));
  CHECK(b.empty());
  CHECK(!share_file(dir.at, b));
  CHECK(share_file(dir.at / "empty", b));
  CHECK(b.empty());
}

TEST(many_threads_ask_for_one_file) {
  const Folder dir;
  const std::string wrote(300'000, 'q');
  put(dir.at / "a", wrote);
  std::vector<FileBytes> got(8);
  std::vector<std::thread> threads;
  threads.reserve(got.size());
  for (FileBytes& g : got) {
    threads.emplace_back([&g, &dir] {
      for (int i = 0; i < 50; ++i) share_file(dir.at / "a", g);
    });
  }
  for (std::thread& t : threads) t.join();
  FileBytes now;
  CHECK(share_file(dir.at / "a", now));
  CHECK(text(now) == wrote);
  CHECK(std::all_of(got.begin(), got.end(),
                    [&](const FileBytes& g) { return g.data() == now.data(); }));
}

}  // namespace
