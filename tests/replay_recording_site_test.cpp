// Tests a site with recordings: the addresses a player may type, the lists of the four kinds of
// site, the file each recording becomes, and a zip looked into where it lies.
//
// ge:summary Tests site addresses, hub, relay, archive and repository lists, kept file names
// ge:keywords test demo_sources read_site site-list file_name_of part_names zip_archives relay-list
// ge:skill replay net testing
#include "replay/recording_site.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"

using namespace ge::replay;

namespace {

SiteReading reading() {
  SiteReading how;
  how.endings = {".rec", ".pack"};
  how.archives = {zip_archives(), {.ending = ".pack", .list = {}, .take = {}}};
  how.by_name = [](const std::string& name, RecordingFacts& f) {
    f.map = name.substr(name.find('_') + 1, 3);
  };
  return how;
}

RecordingSite site(const std::string& typed) {
  RecordingSite s;
  std::string why;
  CHECK(read_site(typed, s, why));
  return s;
}

std::string kept_as(const std::string& typed) { return site(typed).words; }

std::string refused(const std::string& typed) {
  RecordingSite s;
  std::string why;
  CHECK(!read_site(typed, s, why));
  return why;
}

SiteListing list(const RecordingSite& s, const std::string& body, size_t question = 0) {
  SiteListing out;
  std::string why;
  CHECK(read_site_list(s, site_questions(s, reading())[question], body, reading(), out, why));
  return out;
}

}  // namespace

TEST(an_address_says_its_kind_by_a_word_in_front) {
  CHECK(site("relay:TV.example.org:28000").kind == SiteKind::relay);
  CHECK(kept_as("relay:TV.example.org:28000") == "relay:tv.example.org:28000");
  CHECK(site("archive:old-matches/2003").folder == "2003");
  const RecordingSite repo = site("github:someone/demos@v2/finals/2004");
  CHECK(repo.item == "someone/demos" && repo.ref == "v2" && repo.folder == "finals/2004");
  CHECK(repo.keeps == "someone_demos");
  CHECK(site("relay:tv.example.org:28000").keeps == "tv.example.org_28000");
  CHECK(site("hub:hub.example.org:8080").keeps == "hub.example.org");
}

TEST(an_address_with_no_word_is_a_hub_or_a_page_of_the_two_known_sites) {
  CHECK(kept_as(" hub.example.org ") == "hub:hub.example.org");
  CHECK(kept_as("https://hub.example.org/") == "hub:https://hub.example.org");
  CHECK(kept_as("https://archive.org/details/old-matches") == "archive:old-matches");
  CHECK(kept_as("HTTPS://GitHub.com/someone/demos/tree/main/finals") ==
        "github:someone/demos@main/finals");
  CHECK(kept_as("https://github.com/someone/demos.git") == "github:someone/demos");
}

TEST(an_address_that_is_none_is_refused_with_a_reason) {
  CHECK(refused("hub example") == "An address has no spaces in it.");
  CHECK(refused("a;b") == "One address at a time.");
  CHECK(!refused("hub:hub.example.org/demos").empty());
  CHECK(!refused("relay:tv.example.org").empty());
  CHECK(!refused("github:someone").empty());
  CHECK(!refused("hub.example.org:99999").empty());
  CHECK(!refused("").empty());
  CHECK(site_words(" hub:a ;; relay:b:1;").size() == 2);
}

TEST(a_hub_is_asked_safely_first_and_one_with_a_port_may_be_a_relay) {
  const auto plain = site_questions(site("hub.example.org"), reading());
  CHECK(plain.size() == 2 && plain[0].url.starts_with("https://hub.example.org/v1/demos?"));
  CHECK(plain[1].url.starts_with("http://"));
  CHECK(site_questions(site("https://hub.example.org"), reading()).size() == 1);
  CHECK(site_questions(site("hub.example.org:28000"), reading()).back().answers == SiteKind::relay);
}

TEST(a_hub_tells_of_the_match_and_its_file_is_named_by_it) {
  const RecordingSite hub = site("http://hub.example.org");
  const std::string body = R"({"total":4,"page":1,"pages":3,"demos":[
    {"sha256":"AB12CD34ff","plays":"q","map":"dm4","mode":"duel","server":"Fri/day","start":1796499600,
     "duration_ms":600000,"size":1234,"file":"/d/ab1/ab12.rec","kind":"demo",
     "players":[{"name":"ann","team":"","score":12},{"name":"bo","team":"","score":-1}],"teams":[]},
    {"sha256":"cc","map":"e1","file":"/r/x.inputs","kind":"run"},
    {"sha256":"dd","file":"//elsewhere.example.org/x.rec","kind":"demo"},
    {"sha256":"ee","plays":"other","file":"/d/ee.rec","kind":"demo"}],
    "relay_demos":[{"relay":"tv.example.org:28000","name":"a_dm6.rec","map":"","sides":["red","blue"],
      "time":5,"file":"http://tv.example.org:28000/demos/a_dm6.rec"},
      {"relay":"x","name":"a.rec","file":"file:///etc/x"}]})";
  SiteReading how = reading();
  how.plays = "q";
  SiteListing out;
  std::string why;
  CHECK(read_site_list(hub, site_questions(hub, how)[0], body, how, out, why));
  CHECK(out.recordings.size() == 2);
  if (out.recordings.size() != 2) return;
  const SiteRecording& r = out.recordings[0];
  CHECK(r.url == "http://hub.example.org/d/ab1/ab12.rec" && r.sha256 == "ab12cd34ff");
  CHECK(r.facts.players.size() == 2 && r.facts.players[1].score == -1);
  CHECK(kept_at(hub, r) == "hub.example.org/Fri-day/2026-12-05 1940 duel dm4.rec");
  CHECK(out.recordings[1].facts.map == "dm6" && out.recordings[1].facts.teams.size() == 2);
  CHECK(out.next.ends_with("page=2"));
  CHECK(!read_site_list(hub, site_questions(hub, how)[0], "<html>", how, out, why));
}

TEST(a_relay_lists_names_and_the_last_word_of_a_line_counts) {
  const RecordingSite relay = site("relay:tv.example.org:28000");
  const SiteListing out =
      list(relay, "d41d8 one_dm4.rec\r\n../two.rec\nthree.txt\n .hidden.rec\nfo ur_e1m.rec.gz\n");
  CHECK(out.recordings.size() == 2);
  CHECK(out.recordings[0].url == "http://tv.example.org:28000/demos/one_dm4.rec");
  CHECK(out.recordings[1].facts.name == "ur_e1m.rec.gz");
}

TEST(an_item_lists_recordings_and_archives_to_look_into) {
  const SiteListing out = list(site("archive:old/2003"), R"({"files":[
    {"name":"2003/day 1/x_dm3.rec","size":"77","mtime":"1000","sha1":"AA"},
    {"name":"2003/finals.zip","size":"5000"},{"name":"2003/a.rec.zip","size":"50"},
    {"name":"2003/all.pack","size":"60"},{"name":"2003/readme.txt","size":"5"},
    {"name":"1999/y.rec","size":"5"}]})");
  CHECK(out.recordings.size() == 2 && out.archives.size() == 2);
  const SiteRecording& r = out.recordings[0];
  CHECK(r.url == "https://archive.org/download/old/2003/day%201/x_dm3.rec");
  CHECK(r.facts.bytes == 77 && r.facts.written_s == 1000 && r.sha1 == "aa");
  CHECK(kept_at(site("archive:old"), r) == "old/2003_day 1/x_dm3.rec");
  SiteListing got;
  add_archived(out.archives[0], {{"day1\\final_dm2.rec", 9, {}}, {"notes.txt", 2, {}}}, reading(),
               got);
  add_whole(out.archives[1], reading(), got);
  CHECK(got.recordings.size() == 2);
  CHECK(got.recordings[0].folder == "2003_finals.zip_day1" && got.recordings[0].archive == 0);
  CHECK(got.recordings[1].facts.name == "all.pack" && got.recordings[1].archive == -1);
}

TEST(a_repository_lists_its_files_at_the_version_asked_for) {
  const SiteListing out = list(site("github:someone/demos"), R"({"sha":"x","tree":[
    {"path":"finals","type":"tree"},{"path":"finals/x_dm3.rec","type":"blob","size":9,"sha":"ab"}]})");
  CHECK(out.recordings.size() == 1 && out.recordings[0].blob);
  CHECK(out.recordings[0].url ==
        "https://raw.githubusercontent.com/someone/demos/HEAD/finals/x_dm3.rec");
}

TEST(names_are_made_for_every_system_and_told_apart) {
  CHECK(file_name_of("a:b/c?.rec") == "a_b_c_.rec");
  CHECK(file_name_of("  .. ") == "_");
  const std::string longest = file_name_of(std::string(400, 'x') + ".rec.gz");
  CHECK(longest.size() == 150 && longest.ends_with("x.rec.gz"));
  std::vector<SiteRecording> all(3);
  for (SiteRecording& r : all) r.facts.name = "Same.rec";
  all[1].sha256 = "0123456789";
  all[2].folder = "other";
  part_names(all);
  CHECK(all[0].facts.name == "Same.rec" && all[1].facts.name == "Same 01234567.rec");
  CHECK(all[2].facts.name == "Same.rec");
}

TEST(a_zip_is_listed_and_read_by_place_alone) {
  const std::vector<uint8_t> zip =
      ge::vfs::write_stored_zip({{"a/x.rec", {1, 2, 3}}, {"y.rec", {4, 5}}});
  size_t asked = 0;
  const ge::vfs::BytesAt from = [&](uint64_t at, std::span<uint8_t> out) {
    asked++;
    if (at + out.size() > zip.size()) return false;
    std::copy_n(zip.begin() + static_cast<std::ptrdiff_t>(at), out.size(), out.begin());
    return true;
  };
  std::vector<ArchivedRecording> inside;
  std::string why;
  const ArchiveKind kind = zip_archives();
  CHECK(kind.list(from, zip.size(), inside, why) && inside.size() == 2 && inside[1].bytes == 2);
  std::vector<uint8_t> bytes;
  CHECK(kind.take(from, zip.size(), inside[1], bytes, why));
  CHECK(bytes == std::vector<uint8_t>({4, 5}));
  CHECK(asked == 6);  // the end and the directory twice, the file's head and its bytes
  CHECK(!kind.list([](uint64_t, std::span<uint8_t>) { return false; }, zip.size(), inside, why));
}
