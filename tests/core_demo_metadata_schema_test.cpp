// THE DEMO METADATA STANDARD HELD TO ITSELF (docs/demo-metadata/): every example, and the one the
// text shows, is as the schema says and uses no member the schema lacks; what the text forbids, the
// schema refuses; and what a schema cannot check holds in the examples too.
//
// It is a standard for any program and any game, so nothing in it names this repository's own.
//
// ge:summary Test: the demo metadata standard's examples and text against its JSON Schema
// ge:keywords test demo metadata standard json schema examples index filename date
// ge:skill replay testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/json_tree.hpp"
#include "json_schema.hpp"

namespace {

namespace fs = std::filesystem;
using ge::core::JsonNode;
using ge::test::SchemaCheck;

const std::string kFolder = "docs/demo-metadata/";

std::string text_of(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

JsonNode parsed(const std::string& text, const std::string& what) {
  JsonNode v;
  std::string error;
  if (!ge::core::parse_json(text, v, error)) ge::test::fail(what.c_str(), 0, error);
  return v;
}

const JsonNode& schema() {
  static const JsonNode s = parsed(
      text_of(ge::test::root_path((kFolder + "demo-metadata.schema.json").c_str())), "schema");
  return s;
}

// The first JSON block of the text.
JsonNode shown() {
  const std::string text = text_of(ge::test::root_path((kFolder + "README.md").c_str()));
  const std::string open = "```json\n";
  const size_t from = text.find(open) + open.size();
  return parsed(text.substr(from, text.find("```", from) - from), "README.md");
}

void hold(const JsonNode& doc, const std::string& what) {
  SchemaCheck check(schema(), true);
  check.run(doc);
  for (const std::string& f : check.faults) ge::test::fail(what.c_str(), 0, f);
}

bool refused(JsonNode doc, const std::string& member, const JsonNode& value) {
  doc.at(member) = value;
  return !SchemaCheck(schema()).run(doc);
}
bool refused(const JsonNode& doc, const std::string& member, const std::string& value) {
  return refused(doc, member, JsonNode::of_string(value));
}

// What § 5 to § 7 say and no schema can: who is named is there, times are in order.
void hold_together(const JsonNode& demo, const std::string& what) {
  std::vector<double> ids;
  if (const JsonNode* players = demo.find("players")) {
    for (const JsonNode& p : players->items) {
      const double id = p.find("id")->number();
      if (std::find(ids.begin(), ids.end(), id) != ids.end())
        ge::test::fail(what.c_str(), 0, "an id twice");
      ids.push_back(id);
      double last = 0;
      if (const JsonNode* present = p.find("present")) {
        for (const JsonNode& s : present->items) {
          if (s.find("from_ms")->number() < last ||
              s.find("to_ms")->number() < s.find("from_ms")->number())
            ge::test::fail(what.c_str(), 0, "a stretch out of order");
          last = s.find("to_ms")->number();
        }
      }
      if (last > demo.find("duration_ms")->number())
        ge::test::fail(what.c_str(), 0, "a stretch past the end");
    }
  }
  const JsonNode* matches = demo.find("matches");
  if (!matches) return;
  for (const JsonNode& m : matches->items) {
    const JsonNode* maps = demo.find("maps");
    if (std::none_of(maps->items.begin(), maps->items.end(),
                     [&](const JsonNode& n) { return n.text == m.find("map")->text; }))
      ge::test::fail(what.c_str(), 0, "a match's map is not in maps");
    for (const JsonNode& p : m.find("players")->items) {
      if (std::find(ids.begin(), ids.end(), p.find("player")->number()) == ids.end())
        ge::test::fail(what.c_str(), 0, "a match's player is not in players");
      const JsonNode* team = p.find("team");
      if (!team) continue;
      const JsonNode* teams = m.find("teams");
      if (!teams || std::none_of(teams->items.begin(), teams->items.end(), [&](const JsonNode& t) {
            return t.find("name")->text == team->text;
          }))
        ge::test::fail(what.c_str(), 0, "a player's team is not in teams");
    }
  }
}

}  // namespace

TEST(every_example_is_as_the_schema_says) {
  int seen = 0;
  for (const auto& e :
       fs::directory_iterator(ge::test::root_path((kFolder + "examples").c_str()))) {
    const std::string name = e.path().filename().string();
    const JsonNode doc = parsed(text_of(e.path()), name);
    hold(doc, name);
    if (const JsonNode* demos = doc.find("demos")) {
      std::string last;
      for (const JsonNode& d : demos->items) {
        hold_together(d, name);
        CHECK(last < d.find("filename")->text);
        last = d.find("filename")->text;
      }
    } else {
      hold_together(doc, name);
    }
    seen++;
  }
  CHECK(seen >= 7);  // one a game, an index
}

TEST(the_text_shows_what_the_schema_takes) {
  hold(shown(), "README.md");
  hold_together(shown(), "README.md");
}

TEST(it_is_nobodys_own) {
  for (const auto& f :
       fs::recursive_directory_iterator(ge::test::root_path("docs/demo-metadata"))) {
    if (!f.is_regular_file()) continue;
    std::string text = text_of(f.path());
    for (char& c : text)
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    for (const char* ours : {".ged", "\"ged\"", "`ged`", "engine", "shooter", "barotaliga", "_cli"})
      if (text.find(ours) != std::string::npos)
        ge::test::fail(f.path().filename().string().c_str(), 0,
                       std::string("the standard names something of ours: ") + ours);
  }
}

TEST(a_file_name_leads_nowhere_else) {
  const JsonNode doc = shown();
  for (const char* bad : {"", "/a", "../a", "a/../b", "a//b", "C:/x", "a\\b", "a/", ".", "a/.."})
    CHECK(refused(doc, "filename", bad));
  for (const char* good : {"a.mvd", "a..b/c", ".hidden", "x/y.z", "a.zip!/b"})
    CHECK(!refused(doc, "filename", good));
}

TEST(a_date_is_said_as_far_as_it_is_known) {
  const JsonNode doc = shown();
  for (const char* good : {"2004", "2004-03", "2004-03-19", "2004-03-19T21:05:00",
                           "2004-03-19T21:05:00Z", "2004-03-19T21:05:00.25+01:00"})
    CHECK(!refused(doc, "start", good));
  for (const char* bad : {"", "04", "2004-13", "2004-3-1", "19/03/2004", "2004-03-19 21:05",
                          "2004-03-19T21:05Z", "2004-03-19T24:00:00Z"})
    CHECK(refused(doc, "start", bad));
}

TEST(what_the_text_forbids_is_refused) {
  JsonNode doc = shown();
  CHECK(refused(doc, "format", "demo"));
  CHECK(refused(doc, "version", "2.0"));
  CHECK(!refused(doc, "version", "1.7"));
  CHECK(refused(doc, "duration_ms", JsonNode::of_number(-1)));
  CHECK(refused(doc, "duration_ms", JsonNode::of_number(0.5)));
  CHECK(!refused(doc, "start", JsonNode{}));  // null: not known
  CHECK(refused(doc, "sha256", "ABC"));
  CHECK(refused(doc, "sources", parsed(R"({"start": "guessed"})", "sources")));
  CHECK(!refused(doc, "sources",
                 parsed(R"({"*": "calculated", "server.name": "external"})", "sources")));
  CHECK(!refused(doc, "x_mysite_rating", JsonNode::of_number(5)));  // anyone's own
  CHECK(!refused(doc, "later", JsonNode::of_number(5)));            // a reader passes over it
  doc.at("later") = JsonNode::of_number(5);
  CHECK(!SchemaCheck(schema(), true).run(doc));  // but we do not write it
  doc.erase("later");
  doc.erase("filename");
  CHECK(!SchemaCheck(schema()).run(doc));
}
