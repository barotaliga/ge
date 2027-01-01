// Tests: a match recorded by the server (engine/server/record.hpp) and played back
// (engine/server/playback.hpp). The core's sample game runs with
// its broadcast fed to a TV node as it is written; a viewer from the start and one who joins after
// the second keyframe each keep the ring off the stream (server/sample.hpp's `SampleWatch`) and
// reach the server's digest at its last frame; the late one is sent the blocks from the newest
// keyframe only. A game with no broadcast, or none for what it plays now, is refused with the
// reason. A recording played back
// gives every player's view at every frame as the live game gave it, from the start and from a
// seek into the middle.
//
// ge:summary Tests: a match recorded by the server, watched through a TV node and played back
// ge:keywords test tv server-source broadcast sample-game late-joiner keyframe digest playback
// ge:keywords player-view seek
// ge:skill replay net testing
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/report.hpp"
#include "replay/commands.hpp"
#include "replay/metadata_stream.hpp"
#include "replay/stream.hpp"
#include "server/playback.hpp"
#include "server/record.hpp"
#include "server/sample.hpp"
#include "server/server.hpp"
#include "tv/node.hpp"

namespace md = ge::replay::metadata;
namespace sv = ge::server;
namespace tv = ge::tv;
namespace rp = ge::replay;

namespace {

// The ring as a viewer keeps it off a stream: the blocks from its first keyframe on.
sv::SampleWatch watch_stream(const std::vector<uint8_t>& stream, int64_t& first_block) {
  sv::SampleWatch w;
  rp::StreamReader r;
  std::string error;
  first_block = -1;
  CHECK_MSG(rp::read_stream_header(stream, r, error), error);
  rp::Block b;
  while (rp::next_block(r, b, error)) {
    if (first_block < 0) first_block = b.index;
    for (const rp::Chunk& c : b.chunks) {
      if (c.track == sv::kRecordCommandsTrack) continue;
      const bool ok = c.track == sv::kRecordKeyframeTrack ? sv::sample_watch_keyframe(w, c.bytes)
                                                          : sv::sample_watch_frame(w, c.bytes);
      CHECK_MSG(ok, w.error);
    }
  }
  CHECK_MSG(error.empty(), error);
  return w;
}

}  // namespace

TEST(viewers_of_the_sample_game_reach_the_servers_digest_through_a_tv_node) {
  sv::ServerConfig c;
  c.map = "ring";
  c.bots = 10;
  c.maxclients = 16;
  c.seed = 7;
  c.offline = true;
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, sv::sample_game(), c, nullptr, nullptr, error), error);
  sv::Recording src;
  CHECK_MSG(sv::record_begin(src, s, error), error);
  tv::Node node;
  std::map<int, tv::Watch> watch;
  const tv::Send send = [&](int link, std::span<const uint8_t> m) {
    return tv::watch_receive(watch[link], m);
  };
  tv::tv_join(node, 1);
  CHECK(tv::tv_receive(node, 1, tv::tv_hello("early", false)));
  for (int f = 0; f < 25 * 60; f++) {
    sv::server_frame(s);
    sv::record_frame(src, s);
    if (f == 22 * 60) {  // after the keyframe at 20 s
      tv::tv_join(node, 2);
      CHECK(tv::tv_receive(node, 2, tv::tv_hello("late", false)));
    }
    CHECK_MSG(tv::tv_feed(node, sv::record_fresh(src), s.now_us / 1000), node.error);
    tv::tv_update(node, s.now_us / 1000, send);
  }
  sv::record_finish(src, s);
  CHECK(tv::tv_feed(node, sv::record_fresh(src), s.now_us / 1000));
  tv::tv_update(node, s.now_us / 1000 + 1000, send);
  CHECK(watch[1].ended && watch[2].ended);
  CHECK(src.keyframes == 3);  // at 0, 10 and 20 s
  for (int link : {1, 2}) {
    int64_t first = -1;
    const sv::SampleWatch w = watch_stream(watch[link].stream, first);
    CHECK(w.frames == s.frame);
    CHECK(sv::sample_watch_hash(w) == sv::server_digest(s));
    CHECK(first == (link == 1 ? 0 : 20));
  }
  CHECK(watch[2].stream.size() * 3 < watch[1].stream.size());
  // The file itself: the trailer holds the frames and the digest.
  const auto t = rp::read_trailer(src.bytes);
  CHECK(t.has_value() && t->index.size() == 25);
  sv::server_close(s);
}

TEST(a_stream_that_saw_a_match_end_closes_with_its_report) {
  // The sample game with a match that ends at its 300th frame, reported once.
  static int frames = 0;
  sv::ServerGame g = sv::sample_game();
  g.match_report = [](void*, ge::net::MatchReport& out) {
    if (++frames != 300) return false;
    out.mode = "ffa";
    out.duration_ms = 2500;
    out.teams = {{"red", 7, 0}};
    ge::net::ReportPlayer p;
    p.name = "walker";
    p.team = "red";
    p.score = 7;
    out.players = {p};
    return true;
  };
  sv::ServerConfig c;
  c.map = "ring";
  c.bots = 2;
  c.offline = true;
  c.hostname = "Ring Night";
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, g, c, nullptr, nullptr, error), error);
  sv::Recording src;
  CHECK_MSG(sv::record_begin(src, s, error), error);
  for (int f = 0; f < 400; f++) {
    sv::server_frame(s);
    sv::record_frame(src, s);
  }
  sv::record_finish(src, s);
  CHECK(src.summarised && s.reports.size() == 1);
  const auto t = rp::read_trailer(src.bytes);
  CHECK(t.has_value());
  if (!t) return;
  std::string report_hex;
  bool scored = false, team_scored = false;
  for (const auto& [k, v] : t->meta) {
    if (k == "report") report_hex = v;
    scored |= k == "score" && v == "walker\t7";
    team_scored |= k == "team_score" && v == "red\t7";
  }
  CHECK(scored && team_scored);
  ge::net::MatchReport back;
  CHECK_MSG(ge::net::report_from_text(report_hex, back, error), error);
  CHECK(back.id == s.reports.back().id && back.server == "Ring Night" && back.mode == "ffa");
  // A stream begun after that match closes without it.
  sv::Recording later;
  CHECK_MSG(sv::record_begin(later, s, error), error);
  sv::server_frame(s);
  sv::record_frame(later, s);
  sv::record_finish(later, s);
  CHECK(!later.summarised);
  sv::server_close(s);
}

TEST(a_recording_keeps_every_match_that_ended_while_it_ran) {
  // Matches end at frames 100, 200 and 300; the recording begins at 40, with a clock to date it.
  static int frames = 0;
  sv::ServerGame g = sv::sample_game();
  g.match_report = [](void*, ge::net::MatchReport& out) {
    frames++;
    if (frames % 100 != 0 || frames > 300) return false;
    out.mode = "duel";
    out.map = "ring" + std::to_string(frames / 100);
    out.duration_ms = 1000;
    ge::net::ReportPlayer a, b, c;
    a.name = "walker";
    a.score = frames;
    b.name = "walker";  // another of the same name
    b.score = -1;
    c.name = "late";
    out.players = {a, b};
    if (frames == 300) out.players = {c, a};
    return true;
  };
  g.demo_match = [](const void*, const ge::net::MatchReport& r, md::Demo& d, md::Match& m) {
    d.game = "sample_game";
    if (m.players) m.players->front().stats.emplace().kills = r.players.front().score;
  };
  sv::ServerConfig c;
  c.map = "ring";
  c.bots = 2;
  c.offline = true;
  c.hostname = "Ring Night";
  c.unix_us = [] { return int64_t{1072915200} * 1000000; };
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, g, c, nullptr, nullptr, error), error);
  for (int f = 0; f < 40; f++) sv::server_frame(s);
  sv::Recording src;
  CHECK_MSG(sv::record_begin(src, s, error), error);
  const int64_t began = s.now_us / 1000;
  std::vector<int64_t> ends;
  for (int f = 40; f < 360; f++) {
    const size_t before = s.reports.size();
    sv::server_frame(s);
    if (s.reports.size() != before) ends.push_back(s.now_us / 1000 - began);
    sv::record_frame(src, s);
  }
  // Broken off here: the matches that had ended are told still.
  md::Demo broken;
  CHECK_MSG(md::demo_of_stream(src.bytes, broken, error), error);
  CHECK(md::known(broken.matches).size() == 3 && md::known(broken.players).size() == 5);
  CHECK(broken.recording && broken.recording->complete == false);
  CHECK(broken.start == "2004-01-01T00:00:00Z" && broken.duration_ms >= ends.back());
  sv::record_finish(src, s);
  md::Demo d;
  CHECK_MSG(md::demo_of_stream(src.bytes, d, error), error);
  CHECK(d.game == "sample_game" && d.start == "2004-01-01T00:00:00Z");
  CHECK(d.duration_ms == s.now_us / 1000 - began);
  const std::vector<md::Match>& all = md::known(d.matches);
  CHECK(all.size() == 3 && ends.size() == 3 && md::known(d.players).size() == 5);
  if (all.size() != 3 || ends.size() != 3) return;
  for (size_t i = 0; i < 3; i++) {
    CHECK(all[i].map == "ring" + std::to_string(i + 1) && all[i].end_ms == ends[i]);
    CHECK(all[i].start_ms == std::max<int64_t>(ends[i] - 1000, 0));
    CHECK(md::known(all[i].players).size() == 2);
  }
  const std::vector<md::MatchPlayer>& second = md::known(all[1].players);
  CHECK(second[0].score == 200 && second[1].score == -1 && second[0].player != second[1].player);
  CHECK(md::known(second[0].stats).kills == 200);
  const std::vector<md::MatchPlayer>& last = md::known(all[2].players);
  CHECK(last[0].player == 5 && last[1].score == 300 && last[1].player < 5);
  sv::server_close(s);
}

TEST(a_server_stopped_before_its_match_ended_tells_who_played) {
  // A match from frame 60 on, after a lobby; the server stops at 150.
  static int frame = 0;
  frame = 0;
  sv::ServerGame g = sv::sample_game();
  g.fill_status = [](const void*, ge::net::Status& st) {
    st.phase = frame < 60 ? ge::net::StatusPhase::lobby : ge::net::StatusPhase::playing;
    st.mode = "2on2";
    st.map = "ring";
    ge::net::StatusPlayer a, b, c;
    a.name = "a";
    a.team = "red";
    a.score = frame;
    b.name = "b";
    b.team = "blue";
    c.name = "c";
    c.flags = ge::net::kPlayerSpectator;
    st.players = {a, b, c};
    st.teams = {{"red", frame, 0}, {"blue", 0, 0}};
  };
  g.match_report = [](void*, ge::net::MatchReport&) {
    frame++;
    return false;
  };
  g.demo_game = [](const void*, md::Demo& d) { d.game = "ringball"; };
  for (const int stop : {40, 150}) {
    frame = 0;
    sv::ServerConfig c;
    c.map = "ring";
    c.offline = true;
    sv::Server s;
    std::string error;
    CHECK_MSG(sv::server_open(s, g, c, nullptr, nullptr, error), error);
    sv::Recording src;
    CHECK_MSG(sv::record_begin(src, s, error), error);
    for (int f = 0; f < stop; f++) {
      sv::server_frame(s);
      sv::record_frame(src, s);
    }
    sv::record_finish(src, s);
    md::Demo d;
    CHECK_MSG(md::demo_of_stream(src.bytes, d, error), error);
    CHECK(d.game == "ringball" && md::known(d.players).size() == 3);
    const std::vector<md::Match>& all = md::known(d.matches);
    CHECK(all.size() == 1);
    // Stopped in the lobby, it tells of no match, and is not believed over its frames.
    CHECK(md::says_too_little(d) == (stop == 40));
    if (stop == 150 && all.size() == 1) {
      const md::Match& m = all[0];
      CHECK(m.map == "ring" && m.mode_name == "2on2" && m.cut_end == true && !m.end && !m.winner);
      CHECK(m.start_ms > 1 && m.end_ms == d.duration_ms &&
            m.start_ms.value_or(-1) < m.end_ms.value_or(-1));
      CHECK(md::known(m.teams).size() == 2 && md::known(m.teams)[0].score == 150);
      const std::vector<md::MatchPlayer>& rows = md::known(m.players);
      CHECK(rows.size() == 2);
      if (rows.size() == 2) CHECK(rows[0].score == 150 && !rows[0].deaths && !rows[0].stats);
    }
    sv::server_close(s);
  }
}

TEST(a_recording_closed_in_the_frame_of_the_report_has_that_match_alone) {
  static int frame = 0;
  frame = 0;
  sv::ServerGame g = sv::sample_game();
  g.fill_status = [](const void*, ge::net::Status& st) {
    st.phase = ge::net::StatusPhase::playing;
    st.players.resize(1);
    st.players[0].name = "a";
  };
  g.match_report = [](void*, ge::net::MatchReport& out) {
    if (++frame != 90) return false;
    out.duration_ms = 500;
    out.players.resize(1);
    out.players[0].name = "a";
    out.players[0].score = 7;
    return true;
  };
  sv::ServerConfig c;
  c.map = "ring";
  c.offline = true;
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, g, c, nullptr, nullptr, error), error);
  sv::Recording src;
  CHECK_MSG(sv::record_begin(src, s, error), error);
  for (int f = 0; f < 90; f++) {
    sv::server_frame(s);
    if (f < 89) sv::record_frame(src, s);  // the last is not recorded, as when a match's own ends
  }
  sv::record_finish(src, s);
  md::Demo d;
  CHECK_MSG(md::demo_of_stream(src.bytes, d, error), error);
  const std::vector<md::Match>& all = md::known(d.matches);
  CHECK(s.reports.size() == 1 && all.size() == 1);
  if (all.size() == 1)
    CHECK(all[0].end == "limit" && !all[0].cut_end && md::known(all[0].players)[0].score == 7);
  sv::server_close(s);
}

TEST(a_recording_tells_who_was_there_when_and_who_won) {
  // Names are written with a code letter in front of each ("^"), which the game takes off. `^b`
  // watches first, plays for a team from frame 100 and leaves at 200, before the match ends at 240.
  static int frame = 0;
  frame = 0;
  sv::ServerGame g = sv::sample_game();
  g.plain_name = [](std::string_view raw) {
    return std::string(raw.starts_with('^') ? raw.substr(1) : raw);
  };
  g.fill_status = [](const void*, ge::net::Status& st) {
    ge::net::StatusPlayer a, b, tv;
    a.name = "^a";
    a.team = "^red";
    a.flags = ge::net::kPlayerBot;
    b.name = "^b";
    b.flags = frame < 100 ? ge::net::kPlayerSpectator : 0;
    if (frame >= 100) b.team = "blue";
    b.ping_ms = frame < 50 ? 90 : 44;
    tv.name = "far";
    tv.flags = ge::net::kPlayerViewer | ge::net::kPlayerSpectator;
    st.players = {a, tv};
    if (frame < 200) st.players.push_back(b);
  };
  g.match_report = [](void*, ge::net::MatchReport& out) {
    if (++frame != 240) return false;
    out.mode = "2on2";
    out.duration_ms = 1000;
    out.teams = {{"blue", 9, 0}, {"^red", 12, 0}};
    ge::net::ReportPlayer a, b;
    a.name = "^a";
    a.team = "^red";
    a.bot = true;
    b.name = "^b";
    b.team = "blue";
    out.players = {b, a};
    return true;
  };
  sv::ServerConfig c;
  c.map = "ring";
  c.offline = true;
  c.hostname = "^Night";
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, g, c, nullptr, nullptr, error), error);
  sv::Recording src;
  CHECK_MSG(sv::record_begin(src, s, error), error);
  for (int f = 0; f < 300; f++) {
    sv::server_frame(s);
    sv::record_frame(src, s);
  }
  sv::record_finish(src, s);
  md::Demo d;
  CHECK_MSG(md::demo_of_stream(src.bytes, d, error), error);
  CHECK(d.server && d.server->name == "Night" && d.server->raw_name == "^Night");
  const std::vector<md::Player>& all = md::known(d.players);
  CHECK(all.size() == 2 && md::known(d.matches).size() == 1);
  if (all.size() != 2 || md::known(d.matches).size() != 1) return;
  CHECK(all[0].name == "a" && all[0].raw_name == "^a" && all[0].bot == true);
  const std::vector<md::Stretch>&there = md::known(all[0].present), &b = md::known(all[1].present);
  CHECK(there.size() == 1 && b.size() == 2);
  if (there.size() != 1 || b.size() != 2) return;
  CHECK(there[0].from_ms == 0 && there[0].to_ms == d.duration_ms && there[0].as == "player");
  CHECK(there[0].team == "red");
  CHECK(b[0].from_ms == 0 && b[0].as == "spectator" && !b[0].team);
  CHECK(b[0].ping_ms == 44 && !there[0].ping_ms);  // the last one told
  CHECK(b[1].from_ms == b[0].to_ms && b[1].as == "player" && b[1].team == "blue");
  // Looked for four times a second.
  const auto near = [&s](int64_t ms, int at) {
    const double want = at * s.frame_s * 1000;
    return static_cast<double>(ms) > want - 40 && static_cast<double>(ms) < want + 300;
  };
  CHECK(near(b[0].to_ms, 100) && near(b[1].to_ms, 200));
  const md::Match& m = md::known(d.matches)[0];
  CHECK(m.mode == "team" && m.mode_name == "2on2");
  CHECK(m.winner && m.winner->team == "red" && !m.winner->player);
  CHECK(md::known(m.teams)[1].raw_name == "^red" && md::known(m.players)[1].team == "red");
  CHECK(md::known(m.players)[0].player == 2 && md::known(m.players)[1].player == 1);
  sv::server_close(s);
}

TEST(a_duel_with_level_scores_is_a_draw_and_a_broken_one_has_no_winner) {
  ge::net::MatchReport r;
  r.mode = "1on1";
  ge::net::ReportPlayer a, b;
  a.name = "a";
  b.name = "b";
  a.score = b.score = 5;
  r.players = {a, b};
  md::Demo d;
  const md::Match draw = md::add_match(d, r);
  CHECK(draw.mode == "duel" && draw.winner && !draw.winner->player && !draw.winner->team);
  r.players[1].score = 6;
  const md::Match won = md::add_match(d, r);
  CHECK(won.winner && won.winner->player == 2);
  r.ended = ge::net::MatchEnd::broken;
  CHECK(!md::add_match(d, r).winner);
  r.ended = ge::net::MatchEnd::limit;
  r.mode = "race";
  CHECK(!md::add_match(d, r).winner);
}

TEST(a_recording_names_the_game_its_match_is_of_when_the_game_says) {
  // A program of many games says which one a match is of; the header carries it as `variant`, so
  // a hub files the recording under that game. A game that says nothing writes no such word.
  for (const bool says : {false, true}) {
    sv::ServerGame g = sv::sample_game();
    if (says) g.variant = [](const void*) { return std::string("q2"); };
    sv::ServerConfig c;
    c.map = "ring";
    c.bots = 2;
    c.offline = true;
    sv::Server s;
    std::string error;
    CHECK_MSG(sv::server_open(s, g, c, nullptr, nullptr, error), error);
    sv::Recording src;
    CHECK_MSG(sv::record_begin(src, s, error), error);
    sv::server_frame(s);
    sv::record_frame(src, s);
    sv::record_finish(src, s);
    rp::StreamReader r;
    CHECK_MSG(rp::read_stream_header(src.bytes, r, error), error);
    std::string variant;
    for (const auto& [k, v] : r.header.meta) {
      if (k == "variant") variant = v;
    }
    CHECK(variant == (says ? "q2" : ""));
    // It ended before its match did, and still says which map was on.
    md::Demo own;
    const std::optional<rp::Trailer> end = rp::read_trailer(src.bytes);
    CHECK(end && md::take_own(end->meta, own) && md::known(own.matches).size() == 1);
    CHECK(own.matches && own.matches->front().map == "ring" &&
          own.matches->front().cut_end == true);
    CHECK(own.matches && md::known(own.matches->front().players).size() == 2);
    CHECK(own.matches && own.matches->front().end_ms == own.duration_ms);
    sv::server_close(s);
  }
}

TEST(a_game_with_no_broadcast_is_refused_with_the_reason) {
  sv::ServerGame g = sv::sample_game();
  g.tv_frame = nullptr;
  sv::ServerConfig c;
  c.map = "ring";
  c.bots = 2;
  c.offline = true;
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, g, c, nullptr, nullptr, error), error);
  sv::Recording src;
  CHECK(!sv::record_begin(src, s, error));
  CHECK_MSG(error.find("has no broadcast") != std::string::npos, error);
  sv::server_close(s);
}

TEST(a_game_that_broadcasts_nothing_of_what_it_plays_now_is_refused_until_it_does) {
  sv::ServerGame g = sv::sample_game();
  g.tv_keyframe = [](const void*, std::vector<uint8_t>&) {};
  sv::ServerConfig c;
  c.map = "ring";
  c.bots = 2;
  c.offline = true;
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, g, c, nullptr, nullptr, error), error);
  sv::Recording src;
  src.keyframe_seconds = 3;
  CHECK(!sv::record_begin(src, s, error));
  CHECK_MSG(error.find("no broadcast for what it is playing now") != std::string::npos, error);
  CHECK(!src.open);
  CHECK(src.bytes.empty());
  CHECK(src.keyframe_seconds == 3);
  // The same recording begins once the game gives a state to start from.
  g.tv_keyframe = sv::sample_game().tv_keyframe;
  error.clear();
  CHECK_MSG(sv::record_begin(src, s, error), error);
  CHECK(src.open);
  CHECK(src.keyframes == 1);
  sv::server_close(s);
}

TEST(a_recording_plays_back_as_every_player_saw_the_match) {
  sv::ServerConfig c;
  c.map = "ring";
  c.bots = 6;
  c.maxclients = 16;
  c.seed = 11;
  c.offline = true;
  sv::Server s;
  std::string error;
  // A program of several games: the header names the one played, not the program.
  sv::ServerGame g = sv::sample_game();
  g.recorded_game = [](const void*) { return std::string("ring-game"); };
  g.plays_recording_of = [](std::string_view game) { return game == "ring-game"; };
  CHECK_MSG(sv::server_open(s, g, c, nullptr, nullptr, error), error);
  sv::Recording rec;
  rec.keyframe_seconds = 2;
  CHECK_MSG(sv::record_begin(rec, s, error), error);
  // Every player's view at every frame, as the live game gives it.
  std::vector<std::vector<std::vector<uint8_t>>> live;
  const auto views = [&] {
    std::vector<std::vector<uint8_t>> row(6);
    for (int p = 0; p < 6; p++) g.player_view(s.state, p, row[static_cast<size_t>(p)]);
    live.push_back(std::move(row));
  };
  views();
  for (int f = 0; f < 60 * 7; f++) {
    sv::server_frame(s);
    sv::record_frame(rec, s);
    views();
  }
  sv::record_finish(rec, s);
  sv::server_close(s);

  sv::Playback pb;
  CHECK(!sv::playback_open(pb, sv::sample_game(), rec.bytes, error));
  CHECK_MSG(error.starts_with("the recording is ring-game's"), error);
  error.clear();
  CHECK_MSG(sv::playback_open(pb, g, rec.bytes, error), error);
  CHECK_MSG(pb.frames.size() == 420, std::to_string(pb.frames.size()) + " frames, not 420");
  CHECK_MSG(pb.keys.size() >= 3, std::to_string(pb.keys.size()) + " keyframes");
  CHECK(sv::playback_players(pb) == 6);
  int wrong = 0;
  const auto same = [&](int64_t frame) {
    for (int p = 0; p < 6; p++) {
      std::vector<uint8_t> v;
      sv::playback_view(pb, p, v);
      if (v != live[static_cast<size_t>(frame)][static_cast<size_t>(p)]) wrong++;
    }
  };
  same(0);
  while (sv::playback_step(pb, error)) same(pb.at);
  CHECK_MSG(error.empty(), error);
  CHECK_MSG(wrong == 0, std::to_string(wrong) + " views differ from the live game's");
  // A seek into the middle starts at the keyframe before it and agrees too.
  for (const int64_t at : {1, 130, 299, 420}) {
    CHECK_MSG(sv::playback_seek(pb, at, error), error);
    same(at);
  }
  CHECK_MSG(wrong == 0, std::to_string(wrong) + " views differ after a seek");
  CHECK(!sv::playback_seek(pb, 421, error));
}

TEST(a_recording_keeps_every_players_commands_unless_the_server_says_no) {
  // The sample game's walkers hand their steps over as commands; the recording keeps them frame
  // by frame, and a file read back gives each walker's steps, which walk the ring to where the
  // server left it.
  for (const int inputs : {1, 0}) {
    sv::ServerConfig c;
    c.map = "ring";
    c.bots = 6;
    c.seed = 3;
    c.offline = true;
    c.demo_inputs = inputs;
    sv::Server s;
    std::string error;
    CHECK_MSG(sv::server_open(s, sv::sample_game(), c, nullptr, nullptr, error), error);
    sv::Recording a, b;  // two recordings at once take the same commands
    CHECK_MSG(sv::record_begin(a, s, error), error);
    CHECK_MSG(sv::record_begin(b, s, error), error);
    for (int f = 0; f < 150; f++) {
      sv::server_frame(s);
      sv::record_frame(a, s);
      sv::record_frame(b, s);
    }
    sv::record_finish(a, s);
    sv::record_finish(b, s);
    CHECK(a.bytes == b.bytes);
    rp::CommandLayout layout;
    std::vector<rp::TimedCommand> got;
    const bool has = rp::stream_commands(a.bytes, layout, got, error);
    CHECK(has == (inputs == 1));
    if (inputs == 0) {
      CHECK(a.command_count == 0 && error.find("sv_demo_inputs") != std::string::npos);
    } else {
      CHECK(layout.by == "server" && layout.buttons == "left right");
      CHECK(got.size() == size_t{150} * 6 && a.command_count == got.size());
      // Each walker's moves to the right, summed, are how far it went: its last command's view is
      // its cell at the server's last frame.
      int64_t first = -1;
      const sv::SampleWatch w = watch_stream(a.bytes, first);
      for (uint32_t p = 0; p < 6; p++) {
        float yaw = -1.0F;
        int held = 0;
        for (const rp::TimedCommand& t : got)
          if (t.command.player == p) {
            yaw = t.command.view[1];
            held += t.command.buttons != 0 ? 1 : 0;
            CHECK((t.command.buttons == 2U) == (t.command.move[1] > 0.0F));
          }
        CHECK(yaw == static_cast<float>(w.at[p]) * 0.36F);
        CHECK(held > 50);
      }
    }
    sv::server_close(s);
  }
}
