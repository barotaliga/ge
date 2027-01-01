// A match recorded by the server (record.hpp).
//
// ge:summary A match recorded by the server: header, a block a second, keyframe blocks, trailer
// ge:keywords tv server-source frames keyframe block stream-writer
// ge:skill replay net
// ge:test tests/server_record_test.cpp
#include "server/record.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

#include "net/status.hpp"
#include "replay/metadata_stream.hpp"

namespace ge::server {

namespace {

int64_t ms_of(const Server& s) { return s.now_us / 1000; }

// The game's frame bytes for the server's last frame, asked of the game once whatever the number
// of recordings, so each records the same bytes and the game's own state (what it has handed out)
// moves once a frame.
const std::vector<uint8_t>& frame_bytes(const Server& s) {
  if (s.tv_frame_at != s.frame) {
    s.tv_frame_bytes.clear();
    s.game->tv_frame(s.state, s.tv_frame_bytes);
    s.tv_frame_at = s.frame;
  }
  return s.tv_frame_bytes;
}

// The players' commands of the server's last frame, asked of the game once like its frame bytes.
const std::vector<replay::PlayerCommand>& frame_commands(const Server& s) {
  if (s.tv_commands_at != s.frame) {
    s.tv_command_list.clear();
    s.game->tv_commands(s.state, s.tv_command_list);
    s.tv_commands_at = s.frame;
  }
  return s.tv_command_list;
}

// The state in `src.scratch` written as a keyframe.
void write_keyframe(Recording& src, const Server& s) {
  replay::stream_add(src.writer, kRecordKeyframeTrack, ms_of(s), src.scratch);
  src.block_keyframe = true;
  src.keyframe_bytes += src.scratch.size();
  src.keyframes++;
}

void keyframe(Recording& src, const Server& s) {
  src.scratch.clear();
  s.game->tv_keyframe(s.state, src.scratch);
  write_keyframe(src, s);
}

std::string hex(uint64_t v) {
  char b[17];
  std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(v));
  return b;
}

}  // namespace

namespace {

// Player `number` (from 1) of a description whose list `who_is` has begun.
replay::metadata::Player& player_at(replay::metadata::Demo& d, int64_t number) {
  std::vector<replay::metadata::Player>& all = d.players ? *d.players : d.players.emplace();
  return all[static_cast<size_t>(number - 1)];
}

// `one`'s open stretch closed into the player's own; one that began this moment is no stretch.
void end_stretch(replay::metadata::Demo& d, Seen& one, int64_t now) {
  if (one.stretch.from_ms < now) {
    replay::metadata::Player& p = player_at(d, one.player);
    std::vector<replay::metadata::Stretch>& all = p.present ? *p.present : p.present.emplace();
    one.stretch.to_ms = now;
    all.push_back(one.stretch);
  }
  one.stretch.to_ms = -1;  // the next begins
}

// The number of somebody new on the server: the player of that name who was here before, unless
// another of the name is here now.
int64_t who_is(replay::metadata::Demo& d, std::string_view raw, const std::vector<Seen>& here,
               const std::vector<Seen>& before, replay::metadata::PlainName plain) {
  const auto taken = [](const std::vector<Seen>& all, int64_t id) {
    return std::any_of(all.begin(), all.end(), [id](const Seen& x) { return x.player == id; });
  };
  for (const replay::metadata::Player& p : replay::metadata::known(d.players))
    if (replay::metadata::is_named(p, raw, plain) && !taken(here, p.id) && !taken(before, p.id))
      return p.id;
  return replay::metadata::add_player(d, raw, plain).id;
}

// Who is on the server, looked for a few times a second: a stretch for each while they stay, play
// or watch, and keep their team. A row has no number of its own, so somebody is known by their
// name, and two of one name by their order.
void look_who_is_here(Recording& src, const Server& s) {
  if (s.game->fill_status == nullptr) return;
  if (src.looked_at >= 0 && s.frame - src.looked_at < std::max<int64_t>(1, src.per_block / 4))
    return;
  src.looked_at = s.frame;
  namespace md = replay::metadata;
  const int64_t now = ms_of(s) - src.first_ms;
  src.seen = {};
  net::Status& st = src.seen;
  s.game->fill_status(s.state, st);
  // Whether a match is on. A game that does not say has one until it reports the first.
  if (st.phase == net::StatusPhase::playing ||
      (st.phase == net::StatusPhase::unknown && src.last_report == src.reports_before)) {
    if (src.running_from < 0) src.running_from = now;
  } else if (st.phase != net::StatusPhase::intermission) {
    src.running_from = -1;
  }
  std::vector<Seen> here;
  for (const net::StatusPlayer& row : st.players) {
    if ((row.flags & net::kPlayerViewer) != 0) continue;
    const bool watches = (row.flags & net::kPlayerSpectator) != 0;
    const std::string_view as = watches ? "spectator" : "player";
    md::Text team;
    if (!watches && !row.team.empty()) team = md::plain_name(row.team, s.game->plain_name);
    Seen one;
    const auto had = std::find_if(src.here.begin(), src.here.end(),
                                  [&row](const Seen& x) { return x.raw == row.name; });
    if (had != src.here.end()) {
      one = std::move(*had);
      src.here.erase(had);
      if (one.stretch.as != as || one.stretch.team != team) end_stretch(src.about, one, now);
    } else {
      one.raw = row.name;
      one.stretch.to_ms = -1;
      one.player = who_is(src.about, row.name, here, src.here, s.game->plain_name);
    }
    if (md::Player& p = player_at(src.about, one.player); !p.bot)
      p.bot = (row.flags & net::kPlayerBot) != 0;
    if (one.stretch.to_ms < 0) {
      one.stretch = {};
      one.stretch.from_ms = now;
      one.stretch.as = as;
      one.stretch.team = team;
    }
    if (row.ping_ms > 0) one.stretch.ping_ms = row.ping_ms;
    here.push_back(std::move(one));
  }
  for (Seen& gone : src.here) end_stretch(src.about, gone, now);
  src.here = std::move(here);
}

// The description with those still here in it up to `now`.
replay::metadata::Demo told_at(const Recording& src, int64_t now) {
  replay::metadata::Demo d = src.about;
  d.duration_ms = now;
  for (Seen one : src.here) end_stretch(d, one, now);
  return d;
}

// A match reported since the last frame, with its place in the recording. It ended in this frame.
// False: none was.
bool take_match(Recording& src, const Server& s) {
  if (s.reports.empty() || s.reports.back().id == src.last_report) return false;
  namespace md = replay::metadata;
  const net::MatchReport& r = s.reports.back();
  src.last_report = r.id;
  src.running_from = -1;
  md::Match& m = md::add_match(src.about, r, s.game->plain_name);
  if (m.map.empty()) m.map = server_map(s);
  const int64_t end = ms_of(s) - src.first_ms, start = end - r.duration_ms;
  m.end_ms = end;
  m.start_ms = std::max<int64_t>(start, 0);
  if (start < 0) m.cut_start = true;
  if (s.game->demo_match != nullptr) s.game->demo_match(s.state, r, src.about, m);
  return true;
}

// The match that is on when the recording stops, told as far as it went: nothing reports it.
void take_running_match(Recording& src, const Server& s) {
  if (s.game->fill_status == nullptr) return;
  src.looked_at = -1;  // the scores of this moment, not a quarter second old
  look_who_is_here(src, s);
  const int64_t now = ms_of(s) - src.first_ms;
  if (src.running_from < 0 || src.running_from >= now) return;
  namespace md = replay::metadata;
  net::MatchReport r;
  r.mode = src.seen.mode;
  r.map = src.seen.map.empty() ? server_map(s) : src.seen.map;
  r.ended = net::MatchEnd::broken;
  for (const net::StatusTeam& t : src.seen.teams) r.teams.push_back({t.name, t.score, t.colour});
  for (const net::StatusPlayer& p : src.seen.players) {
    if ((p.flags & (net::kPlayerSpectator | net::kPlayerViewer)) != 0) continue;
    net::ReportPlayer& row = r.players.emplace_back();
    row.name = p.name;
    row.team = p.team;
    row.bot = (p.flags & net::kPlayerBot) != 0;
    row.score = p.score;
    row.ping_avg = p.ping_ms;
  }
  if (r.players.empty()) return;
  md::Match& m = md::add_match(src.about, r, s.game->plain_name);
  // The recording ends before the match does: its end, and what only a report counts, are unknown.
  m.start_ms = src.running_from;
  m.end_ms = now;
  m.cut_end = true;
  m.end.reset();
  m.duration_ms.reset();
  if (m.players)
    for (md::MatchPlayer& p : *m.players) {
      p.deaths.reset();
      p.played_ms.reset();
      p.stats.reset();
    }
}

}  // namespace

bool record_begin(Recording& src, const Server& s, std::string& error) {
  if (s.game == nullptr || s.state == nullptr) {
    error = "cannot record: the server is not running yet";
    return false;
  }
  if (s.game->tv_frame == nullptr || s.game->tv_keyframe == nullptr) {
    error = std::string(s.game->title) + " has no broadcast, so its matches cannot be recorded";
    return false;
  }
  // The frame's bytes taken first, so a keyframe of a game that keeps its viewers' state off them
  // is of this frame, not the one before, when a recording begins on a running server.
  frame_bytes(s);
  // A game may broadcast some of what it plays and not the rest: it gives no state for the rest,
  // and a stream that opens with none has nothing a viewer could start from.
  std::vector<uint8_t> state;
  s.game->tv_keyframe(s.state, state);
  if (state.empty()) {
    error = std::string(s.game->title) +
            " has no broadcast for what it is playing now, so it cannot be recorded; start a match "
            "it broadcasts, or leave the recording and the TV off";
    return false;
  }
  const int keyframe_seconds = src.keyframe_seconds;
  src = Recording{};
  src.keyframe_seconds = keyframe_seconds;
  src.reports_before = src.last_report = s.reports.empty() ? 0 : s.reports.back().id;
  src.first_ms = ms_of(s);
  const int64_t start_s = s.config.unix_us != nullptr ? s.config.unix_us() / 1000000 : 0;
  src.per_block = std::max<int64_t>(1, std::llround(1.0 / s.frame_s));
  replay::StreamHeader h;
  h.game = s.game->recorded_game != nullptr ? s.game->recorded_game(s.state) : s.game->binary;
  h.game_version = static_cast<int32_t>(s.game->version);
  h.meta = {{"map", server_map(s)},
            {"seed", std::to_string(s.config.seed)},
            {"server", s.config.hostname},
            {"frame_us", std::to_string(std::llround(s.frame_s * 1e6))},
            {"start_frame", std::to_string(s.frame)}};
  if (!s.config.hostname.empty())
    replay::metadata::give_name(src.about.server.emplace(), s.config.hostname, s.game->plain_name);
  if (start_s > 0) {
    h.meta.emplace_back("start", std::to_string(start_s));
    src.about.start = replay::metadata::date_text(start_s);
  }
  if (s.game->variant != nullptr) {
    if (std::string v = s.game->variant(s.state); !v.empty()) h.meta.emplace_back("variant", v);
  }
  h.tracks = {
      {kRecordKeyframeTrack, replay::TrackKind::keyframe, replay::TrackCodec::zstd, "state"},
      {kRecordFramesTrack, replay::TrackKind::state, replay::TrackCodec::zstd, "frames"},
      {kRecordMetadataTrack, replay::TrackKind::meta, replay::TrackCodec::stored,
       std::string(replay::metadata::kMetadataWord)}};
  src.commands = s.game->tv_commands != nullptr && s.config.demo_inputs != 0;
  if (src.commands) {
    replay::CommandLayout layout;
    layout.buttons = s.game->command_buttons;
    if (s.game->command_view != nullptr) layout.view = s.game->command_view;
    if (s.game->command_move != nullptr) layout.move = s.game->command_move;
    if (s.game->command_weapons != nullptr) layout.weapons = s.game->command_weapons;
    replay::commands_meta(layout, h.meta);
    h.tracks.push_back(
        {kRecordCommandsTrack, replay::TrackKind::commands, replay::TrackCodec::zstd, "commands"});
  }
  replay::stream_begin(src.writer, h, src.bytes);
  src.open = true;
  src.scratch = std::move(state);
  write_keyframe(src, s);
  look_who_is_here(src, s);
  return true;
}

void record_frame(Recording& src, const Server& s) {
  if (!src.open || src.finished) return;
  look_who_is_here(src, s);
  // The match's end marked in the stream: what is told so far, for a recording that breaks off.
  if (take_match(src, s))
    replay::stream_add(src.writer, kRecordMetadataTrack, ms_of(s),
                       replay::metadata::pack_own(told_at(src, ms_of(s) - src.first_ms)));
  const std::vector<uint8_t>& bytes = frame_bytes(s);
  replay::stream_add(src.writer, kRecordFramesTrack, ms_of(s), bytes);
  src.frame_bytes += bytes.size();
  if (src.commands) {
    // A frame in which no player's command ran writes no chunk.
    const std::vector<replay::PlayerCommand>& commands = frame_commands(s);
    if (!commands.empty()) {
      src.scratch.clear();
      replay::commands_chunk(src.command_state, commands, src.scratch);
      replay::stream_add(src.writer, kRecordCommandsTrack, ms_of(s), src.scratch);
      src.command_bytes += src.scratch.size();
      src.command_count += commands.size();
    }
  }
  if (++src.in_block < src.per_block) return;
  replay::stream_end_block(src.writer, src.block_keyframe);
  replay::commands_reset(src.command_state);
  src.block_keyframe = false;
  src.in_block = 0;
  if (src.keyframe_seconds > 0 && src.writer.blocks % src.keyframe_seconds == 0) keyframe(src, s);
}

std::span<const uint8_t> record_fresh(Recording& src) {
  const std::span<const uint8_t> out = std::span<const uint8_t>(src.bytes).subspan(src.fresh_at);
  src.fresh_at = src.bytes.size();
  return out;
}

void record_finish(Recording& src, const Server& s) {
  if (!src.open || src.finished) return;
  replay::stream_end_block(src.writer, src.block_keyframe);
  replay::Meta fin = {{"frames", std::to_string(s.frame)}, {"digest", hex(server_digest(s))}};
  // THE CLOSING SUMMARY: the last match the game reported while this stream ran, whole, and its
  // scores in the hub's meta words, so a demo's stats and the hub's are the same record.
  if (!s.reports.empty() && s.reports.back().id != src.reports_before) {
    const net::MatchReport& r = s.reports.back();
    std::string text, error;
    if (net::report_text(r, text, error)) {
      fin.emplace_back("report", std::move(text));
      fin.emplace_back("duration_ms", std::to_string(r.duration_ms));
      for (const net::ReportTeam& t : r.teams)
        fin.emplace_back("team_score", t.name + "\t" + std::to_string(t.score));
      for (const net::ReportPlayer& p : r.players)
        fin.emplace_back("score", p.name + "\t" + std::to_string(p.score));
      src.summarised = true;
    }
  }
  take_match(src, s);  // a recording that closes in the frame its match was reported in
  take_running_match(src, s);
  if (!src.about.game && s.game->demo_game != nullptr) s.game->demo_game(s.state, src.about);
  // THE RECORDING'S OWN DESCRIPTION, whole: a list reads it off the file's end alone.
  src.about = told_at(src, ms_of(s) - src.first_ms);
  src.here.clear();
  replay::metadata::HowRecorded& how = src.about.recording.emplace();
  how.type = "ged";
  how.view = "multiview";
  how.complete = true;
  replay::metadata::add_header(src.about, src.writer.header);
  replay::metadata::put_own(fin, src.about);
  replay::stream_finish(src.writer, fin);
  src.finished = true;
}

}  // namespace ge::server
