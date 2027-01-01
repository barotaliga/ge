// QuakeWorld Hub's archive asked for matches (games/q1/client/qw_hub_site.hpp), off answers written
// here in its shape: the way in read off its page, a player's words as its question, its matches
// read, and a key that is in the request's headers and nowhere else.
//
// ge:summary Tests QuakeWorld Hub as a site with demos: the way in, the question, the matches
// ge:keywords test quakeworld-hub hub-archive demo-source question key headers
// ge:skill replay testing
#include "check.hpp"

#include "replay/library_search.hpp"
#include "shooters_edge/games/q1/client/qw_hub_site.hpp"

namespace cl = shooters_edge::client;
namespace gr = ge::replay;

namespace {

constexpr const char* kPage =
    "<script type=\"module\" src=\"/assets/games-1.js\"></script>"
    "<link rel=\"modulepreload\" href=\"/assets/hooks-2.js\">"
    "<script src=\"https://elsewhere.example/hooks.js\"></script>";
constexpr const char* kScript =
    "var c={supabaseUrl:`https://ask.example`,supabaseAnonKey:`not-a-key`,"
    "demosCloudfrontUrl:`https://demos.example`};";
constexpr const char* kSha = "ab3e2bca1beb6f5f27669adb55cec269b179cd0573040f39ebe9b3f63895372f";

std::string games() {
  return std::string(
             "[{\"id\":7,\"timestamp\":\"2026-11-02T20:15:30+00:00\",\"mode\":\"4on4\","
             "\"matchtag\":\"ladder\",\"map\":\"dm3\",\"teams\":[{\"name\":\"left\",\"frags\":170},"
             "{\"name\":\"right\",\"frags\":153}],\"players\":[{\"name\":\"ann\",\"team\":\"left\","
             "\"frags\":57,\"ping\":26,\"color\":[13,4]},{\"name\":\"bo\",\"team\":\"right\","
             "\"frags\":-2}],\"demo_sha256\":\"") +
         kSha +
         "\",\"server_hostname\":\"Ours\",\"demo_source_url\":"
         "\"http://s.example/demos/4on4_left_vs_right%5Bdm3%5D20261102-2015.mvd\"},"
         "{\"id\":8,\"timestamp\":null,\"map\":\"dm2\",\"demo_sha256\":null}]";
}

}  // namespace

TEST(a_match_is_found_and_the_key_stays_in_the_headers) {
  std::vector<std::string> asked;
  const ge::replay::SiteGet get = [&](const std::string& url, const auto& headers,
                                      std::string& body, std::string&) {
    asked.push_back(url);
    CHECK(headers.empty() == url.starts_with(cl::kHubPage));
    if (!headers.empty()) CHECK(headers[0].first == "apikey" && headers[0].second == "not-a-key");
    body = url.ends_with("/games/")      ? kPage
           : url.ends_with("hooks-2.js") ? kScript
           : url.ends_with(".js")        ? "nothing"
                                         : games();
    return true;
  };
  std::vector<gr::SiteRecording> out;
  std::string why;
  CHECK_MSG(cl::find_at_hub(get, "left vs right", 20000, out, why), why);
  CHECK(asked.size() == 3);  // its page, the one script, the question
  for (const std::string& url : asked) CHECK(url.find("not-a-key") == std::string::npos);
  CHECK(out.size() == 1);  // the one with no demo is none
  const gr::SiteRecording& r = out[0];
  CHECK(r.facts.path == "https://hub.quakeworld.nu/games/?gameId=7");
  CHECK_MSG(r.facts.name == "4on4_left_vs_right[dm3]20261102-2015.mvd.gz", r.facts.name);
  CHECK(r.url == std::string("https://demos.example/ab3/") + kSha + ".mvd.gz");
  CHECK(r.facts.map == "dm3" && r.facts.mode == "4on4" && r.facts.server == "Ours");
  CHECK(r.facts.event == "ladder" && r.facts.start_s == 1793650530);
  CHECK(r.facts.teams.size() == 2 && r.facts.teams[0].score == 170);
  CHECK(r.facts.players.size() == 2 && r.facts.players[1].score == -2);
  CHECK(r.facts.players[0].top == 13 && r.facts.players[0].bottom == 4);

  // Words it can not be asked with: no request.
  asked.clear();
  CHECK(cl::find_at_hub(get, "-left is:new", 20000, out, why) && asked.empty());
}

TEST(a_players_words_are_the_hubs_question) {
  const cl::HubWay way{"https://ask.example", "k", "https://demos.example"};
  const auto has = [&](std::string_view words, std::string_view what) {
    return cl::hub_question(way, words, 20000).find(what) != std::string::npos;
  };
  CHECK(has("9 vs dr", "team_names.cs.%7B%229%22%2C%22dr%22%7D"));
  CHECK(has("9 vs dr map:dm3", "map.ilike.%22%2Adm3%2A%22"));
  CHECK(has("mode:1on1", "mode.eq.%221on1%22"));
  CHECK(has("player:\"Red Alert\"", "plfts%28simple%29.%22red%20alert%22"));
  CHECK(has("date:2004-03-19", "timestamp.gte.2004-03-18%2Ctimestamp.lt.2004-03-21"));
  CHECK(has("event:final", "matchtag.ilike"));
  // What a word may not do: end its own condition, or stand for any text.
  CHECK(!has("map:\"a*b,c\"", "a%2Ab"));
  CHECK(!has("-dm3 4on4", "dm3"));
}

TEST(a_page_that_says_no_way_in_did_not_answer) {
  const ge::replay::SiteGet get = [](const std::string&, const auto&, std::string& body,
                                     std::string&) {
    body = kPage;
    return true;
  };
  std::vector<gr::SiteRecording> out;
  std::string why;
  CHECK(!cl::find_at_hub(get, "dm3", 20000, out, why));
  CHECK(!why.empty());
  CHECK(!cl::read_hub_games("{\"message\":\"no\"}", {}, out, why));
}
