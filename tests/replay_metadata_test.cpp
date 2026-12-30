// Tests: demo metadata read and written: every example of the standard comes back member for
// member, what is written holds to the schema, unknown members are kept and unknown values stay
// unknown, a wrong document is refused with the place, sources by the closest word, dates, raw
// names.
//
// ge:summary Tests: demo metadata's reader and writer against the standard's examples and schema
// ge:keywords test demo-metadata round-trip schema sources date raw_name refused
// ge:skill replay testing
// ge:test tests/replay_metadata_test.cpp
#include "replay/metadata.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "check.hpp"
#include "golden.hpp"
#include "json_schema.hpp"

namespace md = ge::replay::metadata;
using ge::core::JsonNode;

namespace {

std::string text_of(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

JsonNode parsed(const std::string& text) {
  JsonNode v;
  std::string error;
  CHECK(ge::core::parse_json(text, v, error));
  return v;
}

// The order of members means nothing (§ 3), and nor do a number's trailing noughts.
JsonNode sorted(JsonNode v) {
  for (JsonNode& i : v.items) i = sorted(std::move(i));
  for (auto& m : v.members) m.value = sorted(std::move(m.value));
  std::sort(v.members.begin(), v.members.end(),
            [](const auto& a, const auto& b) { return a.key < b.key; });
  if (v.kind == JsonNode::Kind::number) v = JsonNode::of_number(v.number());
  return v;
}
std::string plain(const std::string& text) { return ge::core::dump_json(sorted(parsed(text))); }

std::string why(const std::string& text) {
  md::Metadata m;
  std::string error;
  CHECK(!md::read_metadata(text, m, error));
  return error;
}

}  // namespace

TEST(every_example_comes_back_whole) {
  const JsonNode schema =
      parsed(text_of(ge::test::root_path("docs/demo-metadata/demo-metadata.schema.json")));
  int files = 0;
  for (const auto& e :
       std::filesystem::directory_iterator(ge::test::root_path("docs/demo-metadata/examples"))) {
    const std::string text = text_of(e.path().string());
    md::Metadata m;
    std::string error;
    if (!md::read_metadata(text, m, error))
      ge::test::fail(e.path().filename().string().c_str(), 0, error);
    const std::string again = m.index ? md::write_index(m) : md::write_metadata(m.demos.at(0));
    CHECK(plain(again) == plain(text));
    ge::test::SchemaCheck check(schema, true);
    check.run(parsed(again));
    for (const std::string& f : check.faults) ge::test::fail("written", 0, f);
    files++;
  }
  CHECK(files == 7);
}

TEST(what_is_unknown_stays_unknown_and_what_is_not_ours_stays) {
  md::Metadata m;
  std::string error;
  CHECK(md::read_metadata(
      R"({"format":"demo-metadata","version":"1.4","filename":"a.dem","game":null,"title":null,
          "x_site_rating":5,"matches":[{"map":"dm6","later":{"a":[1]},"players":[
          {"player":1,"score":-3,"deaths":0,"stats":{"weapons":{"lg":{"hits":7.0,"x_a_b":true}}}}]}]})",
      m, error));
  const md::Demo& d = m.demos.at(0);
  CHECK(!d.game && !d.title && !d.players);
  const md::MatchPlayer& p = md::known(md::known(d.matches).at(0).players).at(0);
  CHECK(p.score == -3 && p.deaths == 0 && !p.ping_ms);
  CHECK(md::known(p.stats).weapons.at(0).first == "lg" &&
        md::known(p.stats).weapons.at(0).second.hits == 7);
  const std::string again = md::write_metadata(d);
  CHECK(again.find("\"game\":null") != std::string::npos);
  CHECK(again.find("title") == std::string::npos);
  CHECK(again.find("\"x_site_rating\":5") != std::string::npos);
  CHECK(again.find("\"later\":{\"a\":[1]}") != std::string::npos);
  CHECK(again.find("\"x_a_b\":true") != std::string::npos);
}

TEST(a_wrong_document_is_refused_with_the_place) {
  const std::string head =
      R"({"format":"demo-metadata","version":"1.0","filename":"a","game":"q",)";
  CHECK(why("[]") == "not a JSON object");
  CHECK(why("{").starts_with("not JSON"));
  CHECK(why(R"({"format":"demo-metadata","version":"2.0"})").find("2.0") != std::string::npos);
  CHECK(why(R"({"format":"demo-metadata","version":"1.0","game":"q"})") ==
        "the document: has no \"filename\"");
  CHECK(
      why(head + R"("matches":[{"map":"a","players":[{"player":1},{"player":2,"score":"x"}]}]})") ==
      "matches[0].players[1].score: not a number");
  CHECK(why(head + R"("matches":[{"map":"a","players":[{"score":1}]}]})") ==
        "matches[0].players[0]: has no \"player\"");
  CHECK(why(head + R"("size":1.5})") == "size: not a whole number");
  CHECK(why(head + R"("start":"yesterday"})") == "start: not a date: \"yesterday\"");
  CHECK(
      why(R"({"format":"demo-metadata-index","version":"1.0","demos":[{"filename":"../a","game":null}]})")
          .starts_with("demos[0].filename"));
}

TEST(the_closest_word_says_where_a_value_is_from) {
  const md::Sources match = {{"*", "inferred"}, {"players", "calculated"}};
  const md::Sources row = {{"stats", "external"}, {"stats.weapons.lg", "recorded"}};
  CHECK(md::source_of({}, "score") == "recorded");
  CHECK(md::source_of(match, "map") == "inferred");
  const std::string_view outer = md::source_of(match, "players");
  CHECK(md::source_of(row, "score", outer) == "calculated");
  CHECK(md::source_of(row, "stats.kills", outer) == "external");
  CHECK(md::source_of(row, "stats.weapons.lg.hits", outer) == "recorded");
  CHECK(md::source_of(row, "stats.weapons.lgx", outer) == "external");
}

TEST(dates_are_read_as_far_as_they_go) {
  CHECK(md::date_text(1072915200) == "2004-01-01T00:00:00Z");
  CHECK(md::date_text(-1) == "1969-12-31T23:59:59Z");
  for (const char* s : {"2004", "2004-01", "2004-01-01", "2004-01-01T00:00:00",
                        "2004-01-01T01:30:00.25+01:30", "2003-12-31T23:00:00-01:00"})
    CHECK(md::is_date(s) && md::date_seconds(s) == 1072915200);
  for (const char* s : {"", "04", "2004-13", "2004-02-30", "2004-01-01T", "2004-01-01 00:00:00",
                        "2004-01-01T24:00:00", "2004-01-01T00:00:00.", "2004-01-01T00:00:00+1",
                        "2004-01-01T00:00:00x", "2004-0"})
    CHECK(!md::is_date(s));
}

TEST(a_names_own_bytes_are_kept) {
  std::string all;
  for (int i = 0; i < 256; i++) all += static_cast<char>(i);
  CHECK(md::raw_bytes(md::raw_text(all)) == all);
  CHECK(md::raw_text("\xc1") == "\xc3\x81");
}
