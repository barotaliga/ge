// Recording a QuakeWorld server joined (qw_match_record.hpp).
//
// ge:summary The joined game's recording file, the match recorded on its own, their commands
// ge:keywords remote_record_open remote_record_close remote_match_frame match_save match_forcestart
// ge:skill net replay
// ge:test tests/shooters_edge_remote_test.cpp
#include "shooters_edge/q1/net/qw_match_record.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <iterator>
#include <system_error>
#include <vector>

#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo_commands.hpp"
#include "shooters_edge/client/demo_v2.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/q1/net/qw_remote.hpp"

namespace shooters_edge::net {

namespace fs = std::filesystem;
namespace con = ge::console;
namespace sh = ge::shooter;

namespace {

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

bool joined_qw(const Remote& r) { return r.active && !r.watch && r.joined == nullptr; }
bool joined_any(const Remote& r) { return r.active && !r.watch; }
// The match's phase a server joined says, in every game's words (Standby, Countdown, In progress,
// End): QuakeWorld's server info, Quake II's svc 116 (`*ge_ext` bit 65536), any other game's
// server info as its stream reads it (Quake III's). `told` false: this server says none.
std::string match_phase(const Remote& r, bool& told) {
  std::string status;
  if (joined_qw(r)) {
    status = info_get(r.end.serverinfo, "status");
  } else if (r.demo.match_told) {
    status = r.demo.match_status;
  } else {
    for (const auto& [key, value] : r.demo.state.serverinfo)
      if (lower(key) == "status") status = value;
  }
  told = joined_qw(r) || r.demo.match_told || !status.empty();
  return status;
}

// A game joined whose match can be followed: one whose server says its phase.
bool joined_match(const Remote& r) {
  bool told = false;
  match_phase(r, told);
  return joined_any(r) && told;
}

void close_file(Remote& r);
client::MatchFacts facts_of(const Remote& r);

// What the joined server tells the match this frame (client/match_auto.hpp).
client::MatchSignals match_signals(const Remote& r) {
  client::MatchSignals s;
  s.in_game = joined_match(r);
  s.level = static_cast<int>(r.levels);
  bool told = false;
  s.standby = lower(match_phase(r, told)) == "standby";
  s.intermission = r.demo.state.intermission;
  s.spectating = r.end.cfg.spectator;
  s.recording_by_hand = !r.file.path.empty() && !r.match.recording;
  return s;
}

// The joined server's recording as the match uses it.
client::MatchCalls match_calls(Remote& r) {
  client::MatchCalls k;
  k.extension = r.joined != nullptr ? r.joined->record_ext : "qwd";  // Quake II's .dm2
  k.taken = client::recording_extensions({"qwd", "qwz", "mvd", "dm2", "dm_68"});
  k.open = [&r](const fs::path& file, std::string& error) {
    return remote_record_open(r, file, error);
  };
  k.close = [&r] { close_file(r); };
  k.folder = [&r] {
    return r.joined_record.folder ? fs::path(r.joined_record.folder()) : fs::path();
  };
  k.name = r.joined_record.match_name;
  k.facts = [&r] { return facts_of(r); };
  k.screenshot = r.joined_record.screenshot;
  return k;
}

double wall_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The newest level's first byte in the level kept, the joined game's.
size_t* level_from(Remote& r) {
  if (JoinedEnd* j = joined_end(r)) return &j->level_from;
  return &r.end.level_from;
}

// The file closed, nothing said.
// `n` bytes into the recording's file: as they are, or through gzip for a `.gz` file.
void put(JoinedFile& f, const uint8_t* bytes, size_t n) {
  if (!f.gzip) {
    f.out.write(reinterpret_cast<const char*>(bytes), static_cast<std::streamsize>(n));
    return;
  }
  std::vector<uint8_t> packed;
  ge::core::deflate_sync(f.zip, std::span<const uint8_t>(bytes, n), packed);
  f.out.write(reinterpret_cast<const char*>(packed.data()),
              static_cast<std::streamsize>(packed.size()));
}

client::MatchFacts facts_of(const Remote& r) { return match_facts(r); }

void close_file(Remote& r) {
  if (r.file.path.empty()) return;
  remote_record_flush(r);
  if (r.file.module != nullptr) {  // a module's recording's end (Quake II's: a block of length -1)
    const std::vector<uint8_t> tail = r.file.module->record_tail();
    if (!tail.empty()) put(r.file, tail.data(), tail.size());
  }
  if (r.file.gzip) {
    std::vector<uint8_t> tail;
    ge::core::deflate_finish(r.file.zip, tail);
    r.file.out.write(reinterpret_cast<const char*>(tail.data()),
                     static_cast<std::streamsize>(tail.size()));
  }
  r.file.out.close();
  r.file.path.clear();
}

}  // namespace

client::MatchFacts match_facts(const Remote& r) {
  client::MatchFacts f;
  const QwClientEnd& e = r.end;
  if (r.joined != nullptr) {  // a module's: the players' names as the recording says them
    for (const std::string& name : r.demo.state.names) f.players.push_back({name, "", false});
    f.me = r.demo.state.player;
    f.map = r.demo.state.map;
    f.gamedir = r.joined->base_folder;
  }
  for (const std::string& u : e.userinfos) {
    if (r.joined != nullptr) break;
    client::NamedPlayer p;
    p.name = info_get(u, "name");
    p.team = info_get(u, "team");
    p.spectator = !info_get(u, "*spectator").empty() && info_get(u, "*spectator") != "0";
    f.players.push_back(p);
  }
  if (r.joined == nullptr) {
    f.me = e.playernum;
    f.spectating = e.cfg.spectator;
    f.map = r.demo.state.map;
    f.gamedir = e.gamedir.empty() ? "qw" : e.gamedir;
  }
  const auto num = [&](const char* key, int fallback) {
    const std::string v = info_get(e.serverinfo, key);
    return v.empty() ? fallback : std::atoi(v.c_str());
  };
  f.teamplay = num("teamplay", 0);
  f.timelimit = num("timelimit", 0);
  f.fraglimit = num("fraglimit", 0);
  f.deathmatch = num("deathmatch", 1);
  f.race = !f.map.empty() && info_get(e.serverinfo, "race") == f.map;
  f.fortress = lower(f.gamedir) == "fortress";
  const std::time_t now = std::time(nullptr);
  std::tm local{};
#if defined(_WIN32)
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  f.year = local.tm_year + 1900;
  f.month = local.tm_mon + 1;
  f.day = local.tm_mday;
  f.hour = local.tm_hour;
  f.minute = local.tm_min;
  f.second = local.tm_sec;
  return f;
}

bool remote_record_open(Remote& r, const fs::path& file, std::string& error) {
  if (!joined_any(r)) {
    error = "Join a server first.";
    return false;
  }
  close_file(r);
  r.file.module = r.joined;
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  r.file.out.open(file, std::ios::binary | std::ios::trunc);
  if (!r.file.out) {
    error = "Couldn't write " + file.string() + ". Check that the folder is writable.";
    return false;
  }
  r.file.path = file;
  r.file.gzip = file.extension() == ".gz";
  r.file.zip = {};
  r.file.zip.wrap = ge::core::DeflateWrap::gzip;
  r.file.written = 0;  // the level so far goes first
  r.file.bytes = 0;
  remote_record_flush(r);
  return true;
}

std::string remote_record_close(Remote& r, con::Console& c, double now_s) {
  if (r.match.recording) {
    client::match_auto_end(r.match, c, match_calls(r), now_s, false);
    return " ";  // said by the match's end
  }
  if (r.file.path.empty()) return "";
  const std::string path = r.file.path.string();
  const NetModule* module = r.file.module;
  const bool plain = !r.file.gzip;
  close_file(r);
  if (module != nullptr) return module->record_stopped(path, r.file.bytes);
  const long kib = std::lround(static_cast<double>(r.file.bytes) / 1024);
  std::string line = "Recorded " + path + " (" + std::to_string(kib) +
                     " KiB). Play it with playdemo " + path + ".";
  fs::path ged;
  std::string error;
  if (plain && remote_write_inputs(r, path, ged, error))
    line += " Your input is in " + ged.string() + ".";
  else if (plain)
    line += " Your input could not be kept: " + error;
  return line;
}

void remote_record_restart(Remote& r) {
  if (!r.file.path.empty()) {  // a recording of the last server ends with it
    remote_record_flush(r);
    r.file.out.close();
    r.file.path.clear();
  }
  r.sent.clear();
  r.mouse_x = r.mouse_y = 0;
  r.file.level = ClientRecorder{};
  record_start(r.file.level, false);
  r.file.written = 0;
  r.end.level_record = r.joined != nullptr ? nullptr : &r.file.level;
  r.end.level_from = 0;
  if (JoinedEnd* j = joined_end(r)) {
    j->level_record = &r.file.level.bytes;
    j->level_from = 0;
  }
}

void remote_record_flush(Remote& r) {
  JoinedFile& f = r.file;
  std::vector<uint8_t>& b = f.level.bytes;
  if (!f.path.empty() && f.written < b.size()) {
    put(f, b.data() + f.written, b.size() - f.written);
    f.out.flush();
    f.bytes += static_cast<int64_t>(b.size() - f.written);
    f.written = b.size();
  }
  if (r.file.module != r.joined && !f.path.empty()) return;  // the game it was begun in left
  size_t& at = *level_from(r);
  const size_t from = std::min(at, b.size());  // the older levels let go
  if (from == 0) return;
  b.erase(b.begin(), b.begin() + static_cast<std::ptrdiff_t>(from));
  f.written = f.written > from ? f.written - from : 0;
  at = 0;
}

void remote_match_frame(Remote& r, con::Console& c, double now_s) {
  if (!joined_match(r)) {
    client::match_auto_frame(r.match, c, match_signals(r), match_calls(r), now_s);  // ended
    // Left the server: its recording ends. A Quake II join keeps its own `record` going.
    if (!joined_any(r) && !r.file.path.empty()) close_file(r);
    return;
  }
  if (!r.rerecord.empty()) {  // `rerecord`: the join just started, recorded from its first byte
    std::string error;
    if (remote_record_open(r, r.rerecord, error))
      c.print("recording to " + r.rerecord.string() + ".");
    else
      c.print("ERROR: couldn't open.");
    r.rerecord.clear();
  }
  client::match_auto_frame(r.match, c, match_signals(r), match_calls(r), now_s);
}

void add_match_record_commands(con::Console& c, Remote& r) {
  client::add_match_cvars(c);
  client::JoinedRecord& j = r.joined_record;
  j.joined = [&r] { return joined_any(r); };
  j.extension = [&r] { return std::string(r.joined != nullptr ? r.joined->record_ext : "qwd"); };
  j.open = [&r](const fs::path& file, std::string& error) {
    return remote_record_open(r, file, error);
  };
  const auto wall = [] {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
  };
  j.close = [&r, &c, wall] {
    const std::string line = remote_record_close(r, c, wall());
    return line == " " ? std::string() : line;
  };
  j.path = [&r] { return r.file.path.string(); };
  j.bytes = [&r] { return r.file.bytes; };
  j.automatic = [&r] { return r.match.recording; };
  j.match_name = [&r, &c] {
    return client::match_name(match_facts(r), client::match_words(c.cvars()),
                              [&c](const std::string& name) {
                                const con::Cvar* v = c.cvars().find(name);
                                return v != nullptr ? v->value : std::string();
                              });
  };
  // `rerecord <name>`: the recording stopped, the last server joined again and recorded from the
  // start of the join (`<game folder>/<name>`, .qwd added when it has no extension).
  c.add_command(
      "rerecord", "rerecord <name>: Joins the last server again and records it from the start.",
      [&r](con::Console& cc, const con::Args& a) {
        if (a.size() != 2) {
          cc.print("rerecord <demoname>");
          return;
        }
        if (r.server_name.empty()) {
          cc.print("No server to reconnect to...");
          return;
        }
        if (r.joined_record.close) {
          const std::string done = r.joined_record.close();
          if (!done.empty()) cc.print(done);
        }
        fs::path file =
            fs::path(r.joined_record.folder ? r.joined_record.folder() : std::string(".")) / a[1];
        if (!file.has_extension()) file += ".qwd";
        r.rerecord = file;
        cc.execute("reconnect");
      });
  c.set_command_related("rerecord", "record reconnect");
  // `match_save` and `match_forcestart` are the window's (listen_record.cpp), for a server joined
  // and a match hosted here alike.
  j.match = &r.match;
  j.match_start = [&r, &c] {
    if (!joined_match(r)) return false;
    client::match_auto_start(r.match, c, match_signals(r), match_calls(r), wall_s());
    return true;
  };
}

void remote_keep_sent(Remote& r, const sh::MoveCmd& m) {
  SentCommand c;
  c.cmd = m;
  c.mouse[0] = static_cast<int32_t>(std::lround(r.mouse_x));
  c.mouse[1] = static_cast<int32_t>(std::lround(r.mouse_y));
  r.mouse_x = r.mouse_y = 0;
  if (r.sent.size() >= kSentKept)
    r.sent.erase(r.sent.begin(), r.sent.begin() + static_cast<std::ptrdiff_t>(kSentKept / 2));
  r.sent.push_back(c);
}

bool remote_write_inputs(const Remote& r, const fs::path& qwd, fs::path& ged, std::string& error) {
  std::ifstream in(qwd, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
  ge::replay::CommandLayout layout;
  std::vector<client::CommandFrame> frames;
  if (!client::demo_commands(bytes, layout, frames)) {
    error = "the recording holds none of your commands.";
    return false;
  }
  // Each of the recording's commands matched to one sent, in order, by what it asked for.
  client::DemoPackOptions options;
  size_t at = 0;
  constexpr size_t kLookAhead = 64;
  for (const client::CommandFrame& f : frames)
    for (const ge::replay::PlayerCommand& c : f.commands) {
      std::array<int32_t, 2> counts = {0, 0};
      for (size_t k = at; k < r.sent.size() && k < at + kLookAhead; k++) {
        const sh::MoveCmd& s = r.sent[k].cmd;
        if (s.angles.x == c.view[0] && s.angles.y == c.view[1] && s.angles.z == c.view[2] &&
            float(s.forward) == c.move[0] && float(s.side) == c.move[1] &&
            float(s.up) == c.move[2] && uint32_t(s.buttons) == c.buttons) {
          counts = {r.sent[k].mouse[0], r.sent[k].mouse[1]};
          at = k + 1;
          break;
        }
      }
      options.mouse.push_back(counts);
    }
  std::vector<uint8_t> packed;
  if (!client::pack_demo(bytes, packed, error, options)) return false;
  ged = qwd;
  ged.replace_extension(".ged");
  std::ofstream out(ged, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(packed.data()),
            static_cast<std::streamsize>(packed.size()));
  if (!out) {
    error = "couldn't write " + ged.string() + ".";
    return false;
  }
  return true;
}

}  // namespace shooters_edge::net
