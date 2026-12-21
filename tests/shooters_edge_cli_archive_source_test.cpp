// The Internet Archive source of `secli bots train` (games/shooters_edge/cli/archive_source.hpp),
// without the network: an item's metadata read into the recordings a run trains on (other files
// left out, sorted by name, the SHA-1 kept in lower case, a .tar kept to list), an archive's
// listing page read into its members, an item with no files refused with the reason, a file's
// address escaped (a member's folders too), and a zip's recordings unpacked in memory.
//
// ge:summary Tests the archive source: an item's metadata read, recordings kept, the file address
// ge:keywords test internet-archive metadata files sha1 download-url bots-train tar zip members
// ge:skill agent-interface shooterbots testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/cli/archive_source.hpp"
#include "vfs/zip.hpp"

namespace cli = shooters_edge::cli;

namespace {

TEST(only_recordings_a_run_trains_on_are_wanted) {
  CHECK(cli::archive_wanted("dm4/duel_1.qwd"));
  CHECK(cli::archive_wanted("MATCH.QWD"));
  CHECK(cli::archive_wanted("server/dm2-20261206.ged"));
  CHECK(!cli::archive_wanted("dm4/duel_1.mvd"));
  CHECK(cli::archive_wanted("pack.zip"));
  CHECK(!cli::archive_wanted("pack.qwz"));
  CHECK(!cli::archive_wanted("demos_meta.xml"));
}

TEST(an_items_metadata_gives_its_recordings_sorted_with_size_and_hash) {
  const std::string metadata = R"({"created": 1,
    "files": [
      {"name": "zz/last.qwd", "size": "1200", "sha1": "ABCDEF0123"},
      {"name": "item_meta.xml", "size": "800", "sha1": "11"},
      {"name": "aa/first.qwd", "size": "64"},
      {"name": "mid/server.ged", "size": "9000", "sha1": "fe"},
      {"name": "everything.tar", "size": "17269207040"}
    ],
    "metadata": {"identifier": "sample"}})";
  std::vector<cli::ArchiveFile> files;
  std::vector<std::string> containers;
  std::string error;
  CHECK(cli::archive_files_of(metadata, files, containers, error));
  CHECK(containers.size() == 1 && containers[0] == "everything.tar");
  CHECK(files.size() == size_t{3});
  CHECK(files[0].name == std::string("aa/first.qwd"));
  CHECK(files[0].size == int64_t{64});
  CHECK(files[0].sha1 == std::string());
  CHECK(files[1].name == std::string("mid/server.ged"));
  CHECK(files[2].name == std::string("zz/last.qwd"));
  CHECK(files[2].size == int64_t{1200});
  CHECK(files[2].sha1 == std::string("abcdef0123"));
}

TEST(an_item_with_no_files_or_no_json_is_refused_with_the_reason) {
  std::vector<cli::ArchiveFile> files;
  std::vector<std::string> containers;
  std::string error;
  CHECK(!cli::archive_files_of("{}", files, containers, error));
  CHECK(error.find("no such item") != std::string::npos);
  CHECK(!cli::archive_files_of("not json", files, containers, error));
  CHECK(error.find("not JSON") != std::string::npos);
}

TEST(a_files_address_is_escaped_but_keeps_its_folders) {
  CHECK(cli::archive_file_url("qw-demos", "dm4/a b#1.qwd") ==
        std::string("https://archive.org/download/qw-demos/dm4/a%20b%231.qwd"));
}

TEST(an_archives_listing_page_gives_its_members_with_sizes) {
  const std::string page =
      R"(<table><tr><td><a href="//archive.org/download/it/all.tar/d%2Fb%26c.zip">d/b&amp;c.zip</a>)"
      R"(<td><td>2011-01-22<td id="size">4378858</tr>)"
      R"(<tr><td><a href="//archive.org/download/it/all.tar/d%2Fnotes.txt">d/notes.txt</a>)"
      R"(<td><td>2011-01-22<td id="size">12</tr>)"
      R"(<tr><td><a href="//archive.org/download/it/all.tar/a.qwd">a.qwd</a><td><td>x</tr>)"
      R"(<a href="/details/it">back</a></table>)";
  std::vector<cli::ArchiveFile> members;
  cli::archive_members_of(page, "all.tar", members);
  CHECK(members.size() == 2);
  CHECK(members[0].name == "a.qwd" && members[0].size == -1);
  CHECK(members[1].name == "d/b&c.zip" && members[1].size == 4378858);
  CHECK(members[1].container == "all.tar");
  CHECK(cli::archive_file_url("it", members[1].name, members[1].container) ==
        "https://archive.org/download/it/all.tar/d%2Fb%26c.zip");
}

TEST(a_zips_recordings_are_unpacked_and_other_bytes_pass_through) {
  const std::vector<uint8_t> qwd = {1, 2, 3, 4, 5}, text = {'h', 'i'};
  const std::vector<uint8_t> zip =
      ge::vfs::write_stored_zip({{"match/duel.qwd", qwd}, {"readme.txt", text}});
  std::vector<cli::ArchiveRecording> found;
  std::string error;
  CHECK(cli::recordings_in("archive:it/x.zip", zip, found, error));
  CHECK(found.size() == 1);
  CHECK(found[0].name == "archive:it/x.zip#match/duel.qwd" && found[0].bytes == qwd);
  CHECK(cli::recordings_in("plain.qwd", qwd, found, error));
  CHECK(found.size() == 1 && found[0].name == "plain.qwd" && found[0].bytes == qwd);
}

TEST(a_folder_keeps_its_files_at_any_depth_and_inside_archives) {
  cli::ArchiveFile plain{"qw/2006/duel.qwd", 1, "", ""};
  cli::ArchiveFile member{"site/qw/x.zip", 1, "", "all.tar"};
  cli::ArchiveFile in_dir_tar{"x.zip", 1, "", "qw/old.tar"};
  CHECK(cli::archive_in_folder(plain, ""));
  CHECK(cli::archive_in_folder(plain, "qw"));
  CHECK(cli::archive_in_folder(plain, "qw/2006/"));
  CHECK(!cli::archive_in_folder(plain, "q"));
  CHECK(!cli::archive_in_folder(plain, "nq"));
  CHECK(cli::archive_in_folder(member, "site/qw"));
  CHECK(cli::archive_in_folder(member, "all.tar"));
  CHECK(!cli::archive_in_folder(member, "site/nq"));
  CHECK(cli::archive_in_folder(in_dir_tar, "qw"));
}

TEST(web_addresses_are_told_from_paths_and_pages_from_recordings) {
  CHECK(cli::url_source("https://example.org/demos/"));
  CHECK(cli::url_source("HTTP://example.org/a.qwd"));
  CHECK(!cli::url_source("demos/new"));
  CHECK(!cli::url_source("archive:qw-demos"));
  const auto bytes = [](std::string_view s) { return std::vector<uint8_t>(s.begin(), s.end()); };
  CHECK(cli::looks_like_page(bytes("\n<!DOCTYPE html><html><body></body></html>")));
  CHECK(cli::looks_like_page(bytes("<a href=\"x.qwd\">x</a>")));
  CHECK(!cli::looks_like_page(bytes("PK\x03\x04 zip")));
  CHECK(!cli::looks_like_page(std::vector<uint8_t>{0x1a, 0x00, '<', 'a', ' '}));
}

TEST(a_pages_links_to_recordings_are_read_against_its_address) {
  const std::string page =
      "<html><a href=\"?C=N;O=D\">Name</a> <a href=\"/demos/\">Parent</a>"
      "<a href=\"duel%201.qwd\">duel 1</a><A HREF='../old/pack.zip'>pack</A>"
      "<a href=/srv/x.ged>x</a> <a href=\"//mirror.example.net/b.QWD#top\">b</a>"
      "<a href=\"https://other.example.com/c.qwd?dl=1&amp;v=2\">c</a>"
      "<a href=\"notes.txt\">notes</a><a href=\"mailto:a@b.qwd\">m</a>"
      "<a href=\"duel%201.qwd\">again</a><a href=\"./sub/./d.mvd\">mvd</a></html>";
  const std::vector<std::string> links =
      cli::page_links_of(page, "https://example.org/demos/2006/index.html?sort=1");
  CHECK(links.size() == size_t{5});
  CHECK(links[0] == "https://example.org/demos/2006/duel%201.qwd");
  CHECK(links[1] == "https://example.org/demos/old/pack.zip");
  CHECK(links[2] == "https://example.org/srv/x.ged");
  CHECK(links[3] == "https://mirror.example.net/b.QWD");
  CHECK(links[4] == "https://other.example.com/c.qwd?dl=1&v=2");
  CHECK(cli::page_links_of("<a href=\"a.qwd\">", "http://host")[0] == "http://host/a.qwd");
}

TEST(the_proxy_named_wins_over_the_environment) {
  CHECK(cli::archive_net("127.0.0.1:3128").proxy == std::string("127.0.0.1:3128"));
}

}  // namespace
