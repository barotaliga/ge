// A picked folder kept across launches (engine/platform/folder_access.hpp): the store's text read
// back as written, damaged lines skipped, and on this desktop (no sandbox) both calls answering at
// once with nothing written. The bookmark and the Android permission run only on those devices.
//
// ge:summary Tests the kept folders' store and the no-sandbox answers of folder access
// ge:keywords test keep_folder_access restore_folder_access bookmark store sandbox
// ge:skill platform testing
#include "platform/folder_access.hpp"

#include <cstdio>
#include <filesystem>

#include "check.hpp"

TEST(the_store_reads_back_what_it_wrote_grant_bytes_and_all) {
  const std::string grant("\x00\x01\xfe\xff book", 9);
  const std::vector<ge::platform::KeptFolder> kept = {{"/Games/Quake", grant},
                                                      {"content://tree/id1", "content://tree/id1"}};
  const std::string text = ge::platform::write_kept_folders(kept);
  CHECK(text.find("/Games/Quake\t0001feff20626f6f6b\n") == 0);
  const auto back = ge::platform::read_kept_folders(text);
  CHECK(back.size() == 2);
  CHECK(back[0].path == "/Games/Quake" && back[0].grant == grant);
  CHECK(back[1].path == "content://tree/id1" && back[1].grant == "content://tree/id1");
}

TEST(a_damaged_line_is_skipped_and_the_rest_kept) {
  const auto back =
      ge::platform::read_kept_folders("no tab here\n\tabcd\n/odd\tabc\n/bad\tzz\n/good\t6869\r\n");
  CHECK(back.size() == 1);
  CHECK(back[0].path == "/good" && back[0].grant == "hi");
}

TEST(outside_a_sandbox_nothing_is_kept_and_nothing_comes_back) {
  if (ge::platform::folder_access_needed("/tmp")) return;  // a sandboxed run has its own path
  const std::filesystem::path store =
      std::filesystem::temp_directory_path() / "platform_folder_access_test.folders";
  std::filesystem::remove(store);
  std::string why;
  CHECK(ge::platform::keep_folder_access("/tmp", store.string(), &why));
  CHECK(why.empty());
  CHECK(!std::filesystem::exists(store));
  CHECK(ge::platform::restore_folder_access(store.string(), &why).empty());
  CHECK(ge::platform::forget_folder_access("/tmp", store.string(), &why));
}

TEST(a_kept_folder_comes_back_and_a_forgotten_one_does_not) {
  // The store as a sandboxed build leaves it; here the grant opens as the path it names.
  if (ge::platform::folder_access_needed("/tmp")) return;
  const std::filesystem::path store =
      std::filesystem::temp_directory_path() / "platform_folder_access_test2.folders";
  {
    std::FILE* f = std::fopen(store.string().c_str(), "wb");
    CHECK(f != nullptr);
    const std::string text = ge::platform::write_kept_folders({{"/a", "x"}, {"/b", "y"}});
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
  }
  std::string why;
  auto paths = ge::platform::restore_folder_access(store.string(), &why);
  CHECK(paths.size() == 2 && paths[0] == "/a" && paths[1] == "/b");
  CHECK(ge::platform::forget_folder_access("/a", store.string(), &why));
  paths = ge::platform::restore_folder_access(store.string(), &why);
  CHECK(paths.size() == 1 && paths[0] == "/b");
  std::filesystem::remove(store);
}
