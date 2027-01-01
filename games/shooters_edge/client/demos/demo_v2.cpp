// The classic recordings' face on the replay file version 2 (demo_v2.hpp): the records read, packed
// a block at a time and unpacked back, the hub's meta, the file written and read. The walk over the
// three IOs is demo_v2_walk.cpp, the memory it predicts from demo_v2_face.hpp.
//
// ge:summary Shooter's Edge's replay v2 face: records packed by block, unpacked back, the file and
// ge:summary its meta
// ge:keywords replay-v2 face pack_demo unpack_demo unpack_more block keyframe record hub-meta
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_v2_test.cpp
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/demos/demo_v2_io.hpp"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <utility>

#include "replay/metadata_own.hpp"
#include "server/record.hpp"
#include "shooters_edge/client/demos/demo_embed.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

using namespace detail::demo_v2;

namespace {

// A record: its kind, player and where its body is (q1_demo_multiview.cpp's walk). False when the
// bytes end inside it, its kind is not one, or its length is not one.
struct Record {
  uint32_t ms = 0, type = 0, mask = 0;
  size_t body = 0, size = 0, next = 0;
  int kind() const { return static_cast<int>(type & 7u); }
};

uint32_t u32_at(std::span<const uint8_t> b, size_t at) {
  return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
         static_cast<uint32_t>(b[at + 2]) << 16 | static_cast<uint32_t>(b[at + 3]) << 24;
}

bool record_at(std::span<const uint8_t> b, size_t at, Record& r) {
  if (at + 2 > b.size()) return false;
  r.ms = b[at];
  r.type = b[at + 1];
  at += 2;
  if (r.kind() == kSet) {
    if (at + 8 > b.size()) return false;
    r.body = at;
    r.size = 8;
    r.next = at + 8;
    return true;
  }
  if (r.kind() == 0 || r.kind() > kAll) return false;
  if (r.kind() == kMultiple) {
    if (at + 4 > b.size()) return false;
    r.mask = u32_at(b, at);
    at += 4;
  }
  if (at + 4 > b.size()) return false;
  const uint32_t len = u32_at(b, at);
  if (len > kMostBody || at + 4 + len > b.size()) return false;
  r.body = at + 4;
  r.size = len;
  r.next = r.body + len;
  return true;
}

// One block of records packed: the records from `at` while the block's second lasts.
void pack_block(std::span<const uint8_t> b, Face& f, bool keyframe, size_t& at, int64_t& time,
                std::vector<uint8_t>& chunk, DemoPackReport& rep) {
  Pack io;
  io.s.b = b;
  io.rep = &rep;
  gr::rc_begin(io.w, chunk);
  if (keyframe) {
    f.restart();
    gr::put_raw(io.w, f.shape.fte, 32);
    gr::put_raw(io.w, f.shape.mvd, 32);
  }
  Models& m = *f.m;
  const int64_t start = time;
  bool first = true;
  while (at < b.size() && (first || time - start < kBlockMs)) {
    first = false;
    gr::put_bit(io.w, m.more, 1);
    Record r;
    if (!record_at(b, at, r)) {  // the bytes after the last whole record
      gr::put_bit(io.w, m.tail, 1);
      rep.tail = b.size() - at;
      gr::put_int(io.w, m.len, static_cast<int32_t>(rep.tail));
      io.s.at = at;
      io.s.end = b.size();
      bytes(io, m.raw, rep.tail);
      at = b.size();
      break;
    }
    gr::put_bit(io.w, m.tail, 0);
    rep.records++;
    io.s.at = at;
    io.s.end = r.next;
    const double head = io.mark();
    const uint8_t prev_type = f.type;
    // The kind, then the time under the last record's time.
    f.type = static_cast<uint8_t>(r.type);
    // Guessed as the kind that came after the last one last time; written when the guess misses.
    const bool hit = f.type == f.follow[prev_type];
    gr::put_bit(io.w, m.type_hit[prev_type], hit ? 0 : 1);
    if (!hit) gr::put_byte(io.w, m.type, prev_type, f.type);
    f.follow[prev_type] = f.type;
    gr::put_byte(io.w, m.ms, f.ms, static_cast<uint8_t>(r.ms));
    f.ms = static_cast<uint8_t>(r.ms);
    io.s.at += 2;
    f.clock += f.ms;
    io.part(DemoPart::record_head, head);
    time += r.ms;
    if (r.kind() == kSet) {
      f.set[0] = io.num(m.set0, 4, f.set[0]);
      f.set[1] = io.num(m.set1, 4, f.set[1]);
      rep.walked++;
      at = r.next;
      continue;
    }
    if (r.kind() == kMultiple) {
      const bool same = r.mask == f.mask;
      gr::put_bit(io.w, m.same_mask, same ? 0 : 1);
      if (same)
        io.s.at += 4;
      else
        f.mask = io.raw(4);
    }
    io.s.at += 4;  // the length: the unpacker counts the body it writes
    Probe probe{{b, r.body, r.next}, f.shape};
    const bool whole = walk_body(probe, f, r.type) && probe.s.at == r.next;
    gr::put_bit(io.w, m.walked[static_cast<size_t>(r.kind())], whole ? 0 : 1);
    if (whole) {
      walk_body(io, f, r.type);
      rep.walked++;
    } else {
      const double t0 = io.mark();
      gr::put_int(io.w, m.len, static_cast<int32_t>(r.size));
      bytes(io, m.raw, r.size);
      io.part(DemoPart::kept, t0);
      rep.kept++;
    }
    at = r.next;
  }
  gr::put_bit(io.w, m.more, 0);
  gr::rc_end(io.w);
}

const char* const kPartNames[] = {"records' heads and framing",
                                  "kept as bytes",
                                  "player: slot and bits",
                                  "player: frame",
                                  "player: origin",
                                  "player: angles",
                                  "player: model, skin, effects",
                                  "entity: number and flags",
                                  "entity: origin",
                                  "entity: angles",
                                  "entity: model, frame, skin",
                                  "text",
                                  "message ids and ends",
                                  "sounds",
                                  "stats, frags, pings"};

bool unpack_block(std::span<const uint8_t> chunk, Face& f, bool keyframe, std::vector<uint8_t>& out,
                  std::string& error) {
  Unpack io;
  io.out = &out;
  io.body = out.size();
  gr::rc_begin(io.r, chunk.data(), chunk.size());
  if (keyframe) {
    f.restart();
    f.shape.fte = gr::get_raw(io.r, 32);
    f.shape.mvd = gr::get_raw(io.r, 32);
  }
  Models& m = *f.m;
  while (gr::get_bit(io.r, m.more) != 0) {
    if (io.r.bad) break;
    io.body = out.size();
    if (gr::get_bit(io.r, m.tail) != 0) {
      const int32_t n = gr::get_int(io.r, m.len);
      if (n < 0 || static_cast<uint32_t>(n) > kMostBody) {
        error = "a block's tail is " + std::to_string(n) + " bytes; the file is damaged";
        return false;
      }
      bytes(io, m.raw, static_cast<size_t>(n));
      break;
    }
    const uint8_t prev_type = f.type;
    f.type = gr::get_bit(io.r, m.type_hit[prev_type]) == 0 ? f.follow[prev_type]
                                                           : gr::get_byte(io.r, m.type, prev_type);
    f.follow[prev_type] = f.type;
    f.ms = gr::get_byte(io.r, m.ms, f.ms);
    io.put(f.ms, 1);
    io.put(f.type, 1);
    f.clock += f.ms;
    const int kind = f.type & 7;
    if (kind == kSet) {
      f.set[0] = io.num(m.set0, 4, f.set[0]);
      f.set[1] = io.num(m.set1, 4, f.set[1]);
      continue;
    }
    if (kind == 0 || kind > kAll) {
      error = "a record of kind " + std::to_string(kind) + "; the file is damaged";
      return false;
    }
    if (kind == kMultiple) {
      if (gr::get_bit(io.r, m.same_mask) == 0)
        io.put(f.mask, 4);
      else
        f.mask = io.raw(4);
    }
    const size_t len_at = out.size();
    io.put(0, 4);
    io.body = out.size();
    if (gr::get_bit(io.r, m.walked[static_cast<size_t>(kind)]) == 0) {
      if (!walk_body(io, f, f.type)) {
        error =
            "a record at byte " + std::to_string(len_at) + " does not decode; the file is damaged";
        return false;
      }
    } else {
      const int32_t n = gr::get_int(io.r, m.len);
      if (n < 0 || static_cast<uint32_t>(n) > kMostBody) {
        error = "a record's body is " + std::to_string(n) + " bytes; the file is damaged";
        return false;
      }
      bytes(io, m.raw, static_cast<size_t>(n));
    }
    const auto len = static_cast<uint32_t>(out.size() - io.body);
    for (size_t i = 0; i < 4; i++) out[len_at + i] = static_cast<uint8_t>(len >> (8 * i));
  }
  if (io.r.bad || io.fault) {
    error = "a block's field-coded bytes end early; the file is damaged";
    return false;
  }
  return true;
}

}  // namespace

const char* demo_part_name(DemoPart part) {
  const auto i = static_cast<size_t>(part);
  return i < std::size(kPartNames) ? kPartNames[i] : "?";
}

void demo_hub_meta(std::span<const uint8_t> recording, gr::Meta& header, gr::Meta& final_meta) {
  Demo d;
  std::string error;
  if (!open_demo(std::vector<uint8_t>(recording.begin(), recording.end()), d, error)) return;
  struct Seen {
    std::string name, team;
    int32_t frags = 0;
  };
  std::vector<Seen> seen;  // every player, in the order first seen
  std::string map;
  const auto look = [&] {
    const DemoState& s = d.state;
    if (map.empty()) map = s.map;
    for (size_t slot = 0; slot < s.names.size(); slot++) {
      if (s.names[slot].empty() || s.spectator[slot]) continue;
      auto it = std::find_if(seen.begin(), seen.end(),
                             [&](const Seen& p) { return p.name == s.names[slot]; });
      if (it == seen.end()) it = seen.insert(seen.end(), {s.names[slot], s.teams[slot], 0});
      it->team = s.teams[slot];
      it->frags = s.frags[slot];
    }
  };
  look();
  while (next_frame(d, error) == DemoRead::frame) look();
  const DemoState& s = d.state;
  const auto info = [&](const char* key) {
    for (const auto& [k, v] : s.serverinfo)
      if (k == key) return plain_text(v);  // a page shows them: the font's bytes as ASCII
    return std::string();
  };
  for (Seen& p : seen) {
    p.name = plain_text(p.name);
    p.team = plain_text(p.team);
  }
  const auto on = [&](const char* key) { return std::atoi(info(key).c_str()) != 0; };
  const size_t players = seen.size();
  std::string mode;
  if (s.format == DemoFormat::single || (s.format == DemoFormat::q2 && s.players.size() <= 1))
    mode = "single";
  else if (on("coop"))
    mode = "coop";
  else if (on("teamplay"))
    mode = players <= 4 ? "2on2" : "4on4";
  else
    mode = players <= 2 ? "1on1" : "ffa";
  if (!map.empty()) header.emplace_back("map", map);
  header.emplace_back("mode", mode);
  if (!info("hostname").empty()) header.emplace_back("server", info("hostname"));
  std::vector<std::pair<std::string, int64_t>> teams;  // in the order first seen
  for (const Seen& p : seen) {
    header.emplace_back("player", p.team.empty() ? p.name : p.name + "\t" + p.team);
    if (p.team.empty()) continue;
    auto t =
        std::find_if(teams.begin(), teams.end(), [&](const auto& x) { return x.first == p.team; });
    if (t == teams.end()) t = teams.insert(teams.end(), {p.team, 0});
    t->second += p.frags;
  }
  for (const auto& t : teams) header.emplace_back("team", t.first);
  final_meta.emplace_back("duration_ms", std::to_string(std::llround(s.time * 1000.0)));
  if (s.format == DemoFormat::single) return;
  for (const Seen& p : seen) {
    std::string v = p.name;
    v += '\t';
    v += std::to_string(p.frags);
    final_meta.emplace_back("score", std::move(v));
  }
  for (const auto& [team, frags] : teams) {
    std::string v = team;
    v += '\t';
    v += std::to_string(frags);
    final_meta.emplace_back("team_score", std::move(v));
  }
}

namespace {

// The recording's own description into the trailer, and into the header's words when it began.
void describe(std::span<const uint8_t> recording, const DemoPackOptions& options, gr::Meta& header,
              gr::Meta& final_meta) {
  md::Demo told = options.told;
  const auto said = std::ranges::find(header, "start", &gr::Meta::value_type::first);
  if (said != header.end()) told.start = md::date_text(std::atoll(said->second.c_str()));
  for (const auto& [key, value] : options.meta) {
    if (key == "title" && !told.title) told.title = value;
    if (key == "tag" && !options.told.tags) {
      if (!told.tags) told.tags.emplace();
      told.tags->push_back(value);
    }
  }
  md::Demo demo;
  if (!describe_recording(recording, options.name, std::move(told), demo)) return;
  if (options.ended_s != 0 && !options.told.start && said == header.end())
    began_at(demo, md::date_text(options.ended_s - (demo.duration_ms.value_or(0) + 500) / 1000));
  if (said == header.end() && demo.start && demo.start->size() >= 19)
    if (const int64_t start = date_here(*demo.start); start != 0)
      header.emplace_back("start", std::to_string(start));
  md::put_own(final_meta, demo);
}

}  // namespace

std::string recording_game(std::span<const uint8_t> recording) {
  Demo d;
  std::string error;
  if (!open_demo({recording.begin(), recording.end()}, d, error)) return "";
  const ClientModule* m = d.state.module;
  if (m == nullptr || m->metadata_games.empty()) return "";
  const bool alone = d.state.format == DemoFormat::single;
  return std::string(alone ? m->metadata_games.front() : m->metadata_games.back());
}

bool pack_demo(std::span<const uint8_t> recording, std::vector<uint8_t>& out, std::string& error,
               const DemoPackOptions& options, DemoPackReport* report) {
  // A description inside the demo is no part of it: the replay file tells its own, and takes from
  // the demo's what no one can read off the game (a caller's own word stands before it).
  if (const auto own = demo_own_bytes(recording); own.size() != recording.size()) {
    DemoPackOptions told = options;
    if (DemoSelf self = demo_self(recording); self.says) {
      if (!told.told.start) told.told.start = std::move(self.told.start);
      if (!told.told.title) told.told.title = std::move(self.told.title);
      if (!told.told.tags) told.told.tags = std::move(self.told.tags);
    }
    return pack_demo(own, out, error, told, report);
  }
  DemoPackReport rep;
  gr::StreamHeader h;
  h.game = recording_game(recording);
  h.game_version = kCoder;
  const bool multiview = is_multiview(recording);
  const ReplayFace* face = nullptr;  // a game module's own recording
  if (!multiview)
    for (const ClientModule* m : client_modules())
      if (m->replay != nullptr && m->replay->is(recording)) {
        face = m->replay;
        break;
      }
  rep.format = multiview ? "multiview" : face ? face->format : "bytes";
  h.meta = {{"format", rep.format},
            {"bytes", std::to_string(recording.size())},
            {"keyframe_seconds", std::to_string(options.keyframe_seconds)}};
  gr::Meta final_meta;
  gr::Meta face_meta;  // the hub's words for a module's recording, after its face's own
  if (!face) {
    demo_hub_meta(recording, h.meta, final_meta);
  } else {
    demo_hub_meta(recording, face_meta, final_meta);
    std::erase_if(final_meta, [](const auto& kv) { return kv.first == "duration_ms"; });
  }
  gr::Meta callers = options.meta;
  if (options.describe) describe(recording, options, callers, final_meta);
  h.meta.insert(h.meta.end(), callers.begin(), callers.end());
  if (multiview)
    h.tracks = {{kMultiviewTrack, gr::TrackKind::messages, gr::TrackCodec::field, "multiview"}};
  else if (face)
    h.tracks = {{face->track, gr::TrackKind::messages, gr::TrackCodec::field, face->format}};
  else
    h.tracks = {{kBytesTrack, gr::TrackKind::messages, gr::TrackCodec::zstd, "recording"}};
  // A client recording's own commands go onto the commands track as well (demo_commands.hpp).
  std::vector<CommandFrame> commands;
  if (!multiview && !face) {
    gr::CommandLayout layout;
    if (demo_commands(recording, layout, commands)) {
      size_t n = 0;  // the pointer's counts, command by command, where the recording was made here
      for (CommandFrame& f : commands)
        for (ge::replay::PlayerCommand& c : f.commands) {
          if (n >= options.mouse.size()) break;
          c.mouse[0] = options.mouse[n][0];
          c.mouse[1] = options.mouse[n++][1];
        }
      gr::commands_meta(layout, h.meta);
      h.tracks.push_back(
          {kCommandsTrack, gr::TrackKind::commands, gr::TrackCodec::zstd, "commands"});
    }
  }
  out.clear();
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  const int every = std::max(1, options.keyframe_seconds);
  if (multiview) {
    Face f;
    size_t at = 0;
    int64_t time = 0;
    for (int64_t block = 0; at < recording.size(); block++) {
      const bool keyframe = block % every == 0;
      const int64_t start = time;
      std::vector<uint8_t> chunk;
      pack_block(recording, f, keyframe, at, time, chunk, rep);
      gr::stream_add(w, kMultiviewTrack, start, chunk);
      gr::stream_end_block(w, keyframe);
      rep.blocks++;
      if (keyframe) rep.keyframes++;
    }
    // The records' own clock is the duration (the reader's may stop at a disconnect).
    std::erase_if(final_meta, [](const auto& kv) { return kv.first == "duration_ms"; });
    final_meta.insert(final_meta.begin(), {"duration_ms", std::to_string(time)});
    final_meta.emplace_back("records", std::to_string(rep.records));
    gr::stream_finish(w, final_meta);
  } else if (face) {
    face_meta.insert(face_meta.end(), callers.begin(), callers.end());
    face->pack(recording, every, face_meta, final_meta, out, rep);  // the module's own writer
    error.clear();
    if (report != nullptr) *report = rep;
    return true;
  } else {
    for (size_t at = 0; at < recording.size(); at += kBytesBlock) {
      const size_t n = std::min(kBytesBlock, recording.size() - at);
      gr::stream_add(w, kBytesTrack, static_cast<int64_t>(rep.blocks), recording.subspan(at, n));
      gr::stream_end_block(w, true);
      rep.blocks++;
      rep.keyframes++;
    }
    if (!commands.empty()) write_command_blocks(w, kCommandsTrack, commands);
    gr::stream_finish(w, final_meta);
  }
  error.clear();
  if (report != nullptr) *report = rep;
  return true;
}

struct DemoUnpacker::State {
  gr::StreamReader r;
  Face face;
  // A game module's track met, and its unpacker (`seen`: the one that read a chunk).
  std::vector<std::pair<uint32_t, std::unique_ptr<ReplayChunks>>> modules;
  ReplayChunks* seen = nullptr;
  bool opened = false, started = false;
  bool server = false;  // the server core's recording of a match, not one `pack_demo` wrote
  const ClientModule* from = nullptr;  // the game whose frames hold a part (server_block)
  ReplayChunks* module_of(uint32_t track) {
    for (auto& [t, u] : modules)
      if (t == track) return u.get();
    for (const ClientModule* m : client_modules())
      if (m->replay != nullptr && m->replay->track == track)
        return modules.emplace_back(track, m->replay->unpacker()).second.get();
    return nullptr;
  }
};

namespace {

// THE SERVER CORE'S OWN RECORDING (engine/server/record.hpp: `sv_autorecord`, `serverrecord`,
// `--record`): the state a viewer starts from on one track, every frame of the broadcast on
// another. Told by its tracks: its header names the game as a packed recording's does.
bool server_recording(const gr::StreamHeader& h) {
  bool state = false, frames = false;
  for (const gr::TrackInfo& t : h.tracks) {
    state = state || (t.id == ge::server::kRecordKeyframeTrack && t.name == "state");
    frames = frames || (t.id == ge::server::kRecordFramesTrack && t.name == "frames");
  }
  return state && frames;
}

// A block of it as the match's multiview recording: the broadcast is that recording itself
// (QuakeWorld's), or each frame holds a part of it (`ClientModule::broadcast_part`, `from` once
// found). The first keyframe opens the match and every frame goes on from there, so the later
// keyframes say nothing new. False when the broadcast has no such recording.
bool server_block(const gr::Block& b, bool& started, const ClientModule*& from,
                  BroadcastClock& clock, std::vector<uint8_t>& out, std::string& error) {
  for (const gr::Chunk& c : b.chunks) {
    const bool keyframe = c.track == ge::server::kRecordKeyframeTrack;
    if (keyframe ? started : !started || c.track != ge::server::kRecordFramesTrack) continue;
    std::span<const uint8_t> bytes = c.bytes;
    if (keyframe && !is_multiview(bytes)) {
      for (const ClientModule* m : client_modules())
        if (from == nullptr && m->broadcast_part != nullptr && m->broadcast_part(c.bytes, bytes))
          from = m;
      if (from == nullptr) {
        error =
            "a server's record of where every player was, which has no picture of the match: "
            "record matches to watch with sv_demo_pov 1 (each player's own demo) or the game's "
            "own server recording (Quake II: mvdrecord)";
        return false;
      }
    } else if (from != nullptr && !from->broadcast_part(c.bytes, bytes)) {
      continue;  // a frame with nothing new
    }
    // A record's first byte is the time since the one before it, none in a keyframe's.
    if (from != nullptr)
      clock.parts.push_back(c.time_ms);
    else if (keyframe || (!clock.told && !bytes.empty()))
      clock.ahead = (keyframe ? 0 : bytes[0]) - c.time_ms;
    clock.told = !keyframe && (clock.told || !bytes.empty());
    started = true;
    out.insert(out.end(), bytes.begin(), bytes.end());
  }
  return true;
}

}  // namespace

DemoUnpacker::DemoUnpacker() : state(std::make_unique<State>()) {}
DemoUnpacker::~DemoUnpacker() = default;
DemoUnpacker::DemoUnpacker(DemoUnpacker&&) noexcept = default;
DemoUnpacker& DemoUnpacker::operator=(DemoUnpacker&&) noexcept = default;

bool unpack_more(DemoUnpacker& u, std::span<const uint8_t> file, std::vector<uint8_t>& out,
                 std::string& error) {
  DemoUnpacker::State& st = *u.state;
  error.clear();
  if (!st.opened) {
    if (!gr::read_stream_header(file, st.r, error)) return false;
    st.server = server_recording(st.r.header);
    const std::string& game = st.r.header.game;  // "": bytes no game read when they were packed
    if (!st.server && !game.empty() && module_of_recordings(game) == nullptr) {
      error = "a replay file of the game \"" + game + "\", which this build does not play";
      return false;
    }
    if (st.server) {
      // The server's own version: the core's frames are read whatever it is.
    } else if (st.r.header.game_version < 1 || st.r.header.game_version > kCoder) {
      error = "a replay file of coder " + std::to_string(st.r.header.game_version) +
              ", newer than this build reads (" + std::to_string(kCoder) +
              "): update the game to play it";
      return false;
    }
    st.face.coder = st.r.header.game_version;
    st.opened = true;
  }
  st.r.bytes = file;  // the same file, grown: the reader goes on from its last whole block
  gr::Block b;
  for (;;) {
    const size_t at = st.r.at;
    if (!gr::next_block(st.r, b, error)) {
      st.r.at = at;  // a block not whole yet is read again when more has come
      break;
    }
    u.blocks++;
    if (st.server) {
      if (!server_block(b, st.started, st.from, u.clock, out, error)) return false;
      continue;
    }
    for (const gr::Chunk& c : b.chunks) {
      if (c.track == kCommandsTrack) continue;  // the players' input: no recording's bytes
      if (c.track == kBytesTrack) {
        out.insert(out.end(), c.bytes.begin(), c.bytes.end());
      } else if (c.track == kMultiviewTrack) {
        if (!st.started && !b.keyframe) continue;  // a stream joined late starts at a keyframe
        st.started = true;
        if (!unpack_block(c.bytes, st.face, b.keyframe, out, error)) {
          error += " (the block at " + std::to_string(b.time_ms) + " ms)";
          return false;
        }
      } else if (ReplayChunks* m = st.module_of(c.track)) {  // a game module's own track
        if (!st.started && !b.keyframe) continue;
        st.started = true;
        st.seen = m;
        if (!m->chunk(c.bytes, b.keyframe, out, error)) {
          error += " (the block at " + std::to_string(b.time_ms) + " ms)";
          return false;
        }
      }
    }
  }
  return true;
}

bool unpack_demo(std::span<const uint8_t> file, std::vector<uint8_t>& out, std::string& error,
                 BroadcastClock* clock) {
  out.clear();
  DemoUnpacker u;
  if (!unpack_more(u, file, out, error)) return false;
  // A module's recording given its end (Quake II's length of -1); a cut file stops at its last
  // whole block.
  if (u.state->seen != nullptr && error.empty()) u.state->seen->end(out);
  if (clock != nullptr) *clock = std::move(u.clock);
  return true;  // a cut file: what its whole blocks held, `error` naming the cut
}

}  // namespace shooters_edge::client
