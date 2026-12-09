// Tests: a finished match's report (engine/net/report.hpp): written and read back field for
// field, a report past its limits refused by the writer, damage refused by the reader (every cut
// short, a count past its limit, a byte too many, another version).
//
// ge:summary Tests: the match report's bytes round trip, its limits and damage refused
// ge:keywords test match-report report_write report_read
// ge:skill net testing
#include "net/report.hpp"

#include <string>
#include <vector>

#include "check.hpp"

namespace gn = ge::net;

namespace {

gn::MatchReport sample() {
  gn::MatchReport r;
  r.id = 0x1234567890abcdefull;
  r.game = "shooters_edge";
  r.version = "1";
  r.server = "Community Night";
  r.address = "203.0.113.7:27500";
  r.mode = "2on2";
  r.map = "arena";
  r.demo_sha256 = std::string(64, 'a');
  r.start_s = 1794500000;
  r.duration_ms = 600000;
  r.ended = gn::MatchEnd::limit;
  r.columns = {"rl_hits", "damage_given"};
  r.teams = {{"red", 31, 4}, {"blue", -2, 13}};
  gn::ReportPlayer a;
  a.name = "Niclas";
  a.team = "red";
  a.account = 1;
  a.score = 30;
  a.frags = 31;
  a.deaths = 9;
  a.suicides = 1;
  a.seconds = 600;
  a.columns = {12, 4210};
  gn::ReportPlayer b;
  b.name = "bot1";
  b.team = "blue";
  b.bot = true;
  b.score = -2;
  b.deaths = 31;
  b.team_kills = 2;
  b.seconds = 580;
  b.columns = {0, 15};
  r.players = {a, b};
  return r;
}

}  // namespace

TEST(report_round_trip_field_for_field) {
  const gn::MatchReport r = sample();
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(gn::report_write(r, bytes, error), error);
  CHECK(bytes.size() < 400);
  gn::MatchReport back;
  CHECK_MSG(gn::report_read(bytes.data(), bytes.size(), back, error), error);
  CHECK(back.id == r.id && back.game == r.game && back.server == r.server &&
        back.address == r.address && back.mode == r.mode && back.map == r.map &&
        back.demo_sha256 == r.demo_sha256 && back.start_s == r.start_s &&
        back.duration_ms == r.duration_ms && back.ended == r.ended && back.columns == r.columns);
  CHECK(back.teams.size() == 2 && back.teams[1].name == "blue" && back.teams[1].score == -2 &&
        back.teams[1].colour == 13);
  CHECK(back.players.size() == 2);
  const gn::ReportPlayer& b = back.players[1];
  CHECK(b.name == "bot1" && b.team == "blue" && b.bot && b.account == 0 && b.score == -2 &&
        b.deaths == 31 && b.team_kills == 2 && b.seconds == 580);
  CHECK(back.players[0].columns == std::vector<int64_t>({12, 4210}));
  CHECK(std::string(gn::match_end_name(gn::MatchEnd::forfeit)) == "forfeit");
}

TEST(report_past_its_limits_is_refused_never_cut) {
  gn::MatchReport r = sample();
  r.players.resize(gn::kReportPlayers + 1, r.players[0]);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(!gn::report_write(r, bytes, error));
  CHECK(error.find("at most") != std::string::npos);
  r = sample();
  r.players[0].columns.pop_back();
  error.clear();
  CHECK(!gn::report_write(r, bytes, error));
  CHECK(error.find("one value per column") != std::string::npos);
}

TEST(report_damage_is_refused) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(gn::report_write(sample(), bytes, error));
  gn::MatchReport out;
  for (size_t n = 0; n < bytes.size(); n++) {
    error.clear();
    CHECK(!gn::report_read(bytes.data(), n, out, error));
    CHECK(!error.empty());
  }
  std::vector<uint8_t> more = bytes;
  more.push_back(0);
  CHECK(!gn::report_read(more.data(), more.size(), out, error));
  CHECK(error.find("past its end") != std::string::npos);
  std::vector<uint8_t> other = bytes;
  other[4] = 9;
  CHECK(!gn::report_read(other.data(), other.size(), out, error));
  CHECK(error.find("version 9") != std::string::npos);
}

TEST(report_as_text_round_trips_and_refuses_what_is_not_hex) {
  std::string text, err;
  CHECK(gn::report_text(sample(), text, err));
  CHECK(text.rfind("67654d52", 0) == 0);  // "geMR"
  gn::MatchReport back;
  CHECK(gn::report_from_text(text, back, err));
  CHECK(back.id == sample().id && back.players.size() == 2 && back.players[0].name == "Niclas");
  CHECK(!gn::report_from_text(text.substr(1), back, err) && !err.empty());  // odd length
  std::string bad = text;
  bad[4] = 'g';
  CHECK_MSG(!gn::report_from_text(bad, back, err) && err.find("not hex") != std::string::npos, err);
}

TEST(report_a_flagged_player_is_kept_in_version_2_and_a_clean_report_stays_version_1) {
  gn::MatchReport r;
  r.id = 4;
  r.game = "id1";
  gn::ReportPlayer p;
  p.name = "Ann";
  p.account = 7;
  r.players = {p, p};
  std::vector<uint8_t> clean, flagged;
  std::string error;
  CHECK(gn::report_write(r, clean, error) && clean[4] == 1);
  r.players[1].flagged = "motion x6; worst score 48.0; out";
  CHECK(gn::report_write(r, flagged, error) && flagged[4] == 2);
  gn::MatchReport back;
  CHECK_MSG(gn::report_read(flagged.data(), flagged.size(), back, error), error);
  CHECK(back.players.size() == 2 && back.players[0].flagged.empty() &&
        back.players[1].flagged == "motion x6; worst score 48.0; out");
  CHECK(gn::report_read(clean.data(), clean.size(), back, error) &&
        back.players[1].flagged.empty());
}

TEST(report_rivals_round_trip_in_version_3_follow_a_sort_and_name_the_most_damaged) {
  gn::MatchReport r = sample();
  r.players.push_back(r.players[1]);
  r.players[2].name = "Bea";
  r.players[2].score = 40;  // sorts first
  r.players[0].rivals = {{1, 120, 30}, {2, 80, 200}};
  r.players[1].rivals = {{0, 30, 120}};
  r.players[2].rivals = {{0, 200, 80}};
  CHECK(gn::report_most_damaged(r.players[0]) == 1 &&
        gn::report_most_damaged_by(r.players[0]) == 2);
  CHECK(gn::report_most_damaged(gn::ReportPlayer{}) == -1);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(gn::report_write(r, bytes, error), error);
  CHECK(bytes[4] == 3);
  gn::MatchReport back;
  CHECK_MSG(gn::report_read(bytes.data(), bytes.size(), back, error), error);
  CHECK(back.players[0].rivals == r.players[0].rivals &&
        back.players[2].rivals == r.players[2].rivals);
  for (size_t n = 0; n < bytes.size(); n++) CHECK(!gn::report_read(bytes.data(), n, back, error));
  // Sorted, Bea first: Niclas's rivals now name Bea at 0 and bot1 at 2.
  gn::report_sort_players(r);
  CHECK(r.players[0].name == "Bea" && r.players[1].name == "Niclas" && r.players[2].name == "bot1");
  CHECK(r.players[1].rivals == std::vector<gn::ReportRival>({{2, 120, 30}, {0, 80, 200}}));
  CHECK(r.players[0].rivals[0].player == 1 && r.players[2].rivals[0].player == 1);
  // A rival past the players is refused by the writer, and by the reader.
  r.players[0].rivals[0].player = 9;
  CHECK(!gn::report_write(r, bytes, error) && error.find("place 9") != std::string::npos);
}
