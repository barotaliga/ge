// Demo sources (engine/tv/web_source.hpp) and their playlists (web_store.hpp's
// playlists_from_index): the three address forms and their refusals, endings, keys, and a listing
// grouped into playlists.
//
// ge:summary Tests: demo source addresses, recording endings and keys, playlists from a listing
// ge:keywords test tv demo source archive github hub ending key playlist folder
// ge:skill net testing
// ge:test tests/tv_web_source_test.cpp
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "mod/sha256.hpp"
#include "tv/web_source.hpp"
#include "tv/web_store.hpp"

namespace gt = ge::tv;

namespace {

gt::RecordingKinds kinds() {
  gt::RecordingKinds k;
  k.endings = {"mvd", "qwd", "dm2"};
  return k;
}

gt::WebRecording demo(const std::string& path) {
  gt::WebRecording d;
  d.path = path;
  d.key = gt::stable_id("archive:x", path);
  d.bytes = 100;
  return d;
}

}  // namespace

// One accepted address and the five things it must come back as.
struct Accepted {
  const char* text;
  gt::WebKind kind;
  const char* item;
  const char* path;
  const char* files;
  const char* listing;
  const char* page;
};

const Accepted kAccepted[] = {
    {"Archive:Old_Demos/2021/finals/", gt::WebKind::archive, "Old_Demos", "2021/finals",
     "https://archive.org/download/Old_Demos/", "https://archive.org/metadata/Old_Demos",
     "https://archive.org/details/Old_Demos"},
    {"github:me/demos@v2/cup final", gt::WebKind::github, "me/demos", "cup final",
     "https://raw.githubusercontent.com/me/demos/v2/cup final/",
     "https://api.github.com/repos/me/demos/git/trees/v2:cup%20final/?recursive=1",
     "https://github.com/me/demos/tree/v2/cup final"},
    {"github:me/demos", gt::WebKind::github, "me/demos", "",
     "https://raw.githubusercontent.com/me/demos/HEAD/",
     "https://api.github.com/repos/me/demos/git/trees/HEAD:?recursive=1",
     "https://github.com/me/demos/tree/HEAD"},
    {"hub:  hub.example.org:8080// ", gt::WebKind::hub, "hub.example.org", "",
     "http://hub.example.org:8080/",
     "http://hub.example.org:8080/v1/demos?per=500&page=", "http://hub.example.org:8080/demos"},
};

const char* const kRefused[] = {
    "archive:",
    "archive:bad item",
    "github:me",
    "github:me/demos@",
    "hub:hub.example.org/demos",
    "ftp://example.org/x",
    "",
};

TEST(every_address_form_reads_into_its_urls) {
  for (const Accepted& want : kAccepted) {
    gt::WebSource got;
    CHECK(gt::read_web_source(want.text, got));
    CHECK(got.kind == want.kind);
    CHECK(got.item == want.item);
    CHECK(got.path == want.path);
    CHECK(got.files == want.files);
    CHECK(got.listing == want.listing);
    CHECK(got.page == want.page);
  }
}

TEST(long_forms_of_the_addresses_read_too) {
  gt::WebSource page;
  CHECK(gt::read_web_source("https://github.com/me/demos.git/tree/main/a/b", page));
  const std::string parts[] = {page.repo, page.ref, page.path};
  const std::string want[] = {"demos", "main", "a/b"};
  CHECK(std::ranges::equal(parts, want));
  gt::WebSource item;
  const bool read = gt::read_web_source("http://archive.org/download/a.b-c_d", item);
  CHECK(read && item.item == "a.b-c_d");
  // A source keeps the name it was given, letters' case and slashes as typed.
  gt::WebSource kept;
  gt::read_web_source("Archive:Old_Demos/2021/finals/", kept);
  CHECK(kept.name == "Archive:Old_Demos/2021/finals/");
}

TEST(addresses_of_no_known_form_are_refused) {
  for (const char* text : kRefused) {
    gt::WebSource got;
    CHECK(!gt::read_web_source(text, got));
  }
}

TEST(endings_and_keys) {
  const gt::RecordingKinds k = kinds();
  CHECK(gt::file_extension("a/b/Final.MVD") == "mvd" && gt::file_extension("v1.2/readme").empty());
  CHECK(gt::is_recording(k, "x.qwd") && !gt::is_recording(k, "x.txt"));
  CHECK(!gt::is_recording(k, "mvd"));
  const std::string text = "github:me/d\nfinals/one.mvd";
  CHECK(gt::stable_id("github:me/d", "finals/one.mvd") ==
        ge::mod::sha256_hex(text.data(), text.size()));
}

TEST(a_listing_groups_by_folder_into_playlists) {
  gt::WebIndex l;
  gt::read_web_source("archive:Cup", l.source);
  l.title = "The cup";
  for (const char* p : {"b/2.mvd", "top.mvd", "b/1.mvd", "a/x.mvd"})
    l.recordings.push_back(demo(p));
  std::vector<std::string> taken = {"cup-a"};
  const std::vector<gt::NamedPlaylist> lists = gt::playlists_from_index(l, taken);
  CHECK(lists.size() == 3);
  CHECK(lists[0].id == "cup-all" && lists[0].title == "The cup" &&
        lists[0].description == "The cup");
  CHECK(lists[1].id == "cup-a-2" && lists[1].title == "a" && lists[1].description == "The cup: a");
  CHECK(lists[2].id == "cup-b" && lists[2].list.entries.size() == 2);
  CHECK(lists[2].list.entries[0].name == "1.mvd" && lists[2].list.entries[0].bytes == 100);
  CHECK(lists[2].list.entries[1].sha256 == gt::stable_id("archive:x", "b/2.mvd"));
  CHECK(taken.size() == 4);
}

TEST(a_folder_too_long_for_one_playlist_is_cut) {
  gt::WebIndex l;
  gt::read_web_source("archive:Big", l.source);
  l.title = "Big";
  for (size_t i = 0; i <= gt::kMostPlaylist; ++i)
    l.recordings.push_back(demo("all/" + std::to_string(i) + ".mvd"));
  std::vector<std::string> taken;
  const std::vector<gt::NamedPlaylist> lists = gt::playlists_from_index(l, taken);
  CHECK(lists.size() == 2 && lists[0].id == "big-all-1" && lists[1].id == "big-all-2");
  CHECK(lists[0].title == "all (1 of 2)" && lists[1].list.entries.size() == 1);
}
