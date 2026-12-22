// Tests: a file replaced whole or left as it was (engine/core/replace_file.hpp): new and old files,
// a link followed, permissions kept or narrowed, and a failed write leaving the old file alone with
// nothing beside it.
//
// ge:summary Tests: replace_file on new, old, linked and failing files
// ge:keywords test replace-file atomic-write symlink permissions
// ge:skill testing
#include "core/replace_file.hpp"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
using ge::core::FileGuard;
using ge::core::replace_file;

namespace {

std::string text_of(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

size_t files_in(const fs::path& dir) {
  return static_cast<size_t>(std::distance(fs::directory_iterator(dir), fs::directory_iterator()));
}

}  // namespace

TEST(a_file_is_made_and_replaced_with_nothing_left_beside_it) {
  const fs::path dir = fs::temp_directory_path() / "ge_core_replace_file";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  std::string why;
  CHECK_MSG(replace_file(dir / "a.cfg", "one\n", &why), why);
  CHECK(text_of(dir / "a.cfg") == "one\n");
  CHECK_MSG(replace_file(dir / "a.cfg", "", &why), why);
  CHECK(text_of(dir / "a.cfg").empty() && files_in(dir) == 1);
  ge::test::clear_dir(dir);
}

TEST(a_failed_write_says_why_and_leaves_the_old_file) {
  const fs::path dir = fs::temp_directory_path() / "ge_core_replace_file_fail";
  ge::test::clear_dir(dir);
  fs::create_directories(dir / "folder");
  std::string why;
  CHECK(!replace_file(dir / "none" / "a.cfg", "x", &why));
  CHECK(why.find("folder exists") != std::string::npos);
  CHECK(!replace_file(dir / "folder", "x", &why));
  CHECK(why.find("is a folder") != std::string::npos);
  CHECK(files_in(dir) == 1);
  ge::test::clear_dir(dir);
}

TEST(writers_at_once_all_succeed_and_leave_one_whole_file) {
  const fs::path dir = fs::temp_directory_path() / "ge_core_replace_file_race";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  const fs::path path = dir / "config.cfg";
  std::atomic<int> failed{0};
  std::vector<std::thread> writers;
  for (char c = 'a'; c < 'e'; ++c)
    writers.emplace_back([&failed, &path, c] {
      for (int i = 0; i < 40; ++i)
        if (!replace_file(path, std::string(5000, c))) ++failed;
    });
  for (std::thread& w : writers) w.join();
  CHECK(failed == 0);
  const std::string text = text_of(path);
  CHECK(text.size() == 5000 && text == std::string(5000, text[0]));
  CHECK(files_in(dir) == 1);
  ge::test::clear_dir(dir);
}

#if defined(__linux__)
TEST(a_full_disk_is_said) {
  std::string why;
  CHECK(!replace_file("/dev/full", "x", &why));
  CHECK(why.find("could not write all") != std::string::npos);
  CHECK(replace_file("/dev/null", "x"));
}
#endif

#if !defined(_WIN32)
TEST(a_link_is_followed_and_permissions_are_kept) {
  const fs::path dir = fs::temp_directory_path() / "ge_core_replace_file_link";
  ge::test::clear_dir(dir);
  fs::create_directories(dir / "kept");
  const fs::path real = dir / "kept" / "real.cfg", link = dir / "config.cfg";
  CHECK(replace_file(real, "old"));
  const fs::perms group = fs::perms::owner_read | fs::perms::owner_write | fs::perms::group_read;
  fs::permissions(real, group);
  fs::create_symlink(real, link);
  CHECK(replace_file(link, "new"));
  CHECK(fs::is_symlink(link) && text_of(real) == "new");
  CHECK(fs::status(real).permissions() == group);
  CHECK(replace_file(real, "secret", nullptr, FileGuard::kOwnerOnly));
  CHECK(fs::status(real).permissions() == (fs::perms::owner_read | fs::perms::owner_write));
  ge::test::clear_dir(dir);
}
#endif
