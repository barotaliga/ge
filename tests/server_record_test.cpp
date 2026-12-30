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
  CHECK(md::known(broken.matches).size() == 3 && md::known(broken.players).size() == 3);
  CHECK(broken.recording && broken.recording->complete == false);
  CHECK(broken.start == "2004-01-01T00:00:00Z" && broken.duration_ms >= ends.back());
  sv::record_finish(src, s);
  md::Demo d;
  CHECK_MSG(md::demo_of_stream(src.bytes, d, error), error);
  CHECK(d.game == "sample_game" && d.start == "2004-01-01T00:00:00Z");
  CHECK(d.duration_ms == s.now_us / 1000 - began);
  const std::vector<md::Match>& all = md::known(d.matches);
  CHECK(all.size() == 3 && ends.size() == 3 && md::known(d.players).size() == 3);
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
  CHECK(last[0].player == 3 && last[1].score == 300 && last[1].player < 3);
  sv::server_close(s);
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
    CHECK(own.matches && own.matches->front().map == "ring" && !own.matches->front().end_ms);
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
  CHECK_MSG(sv::server_open(s, sv::sample_game(), c, nullptr, nullptr, error), error);
  const sv::ServerGame& g = sv::sample_game();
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
