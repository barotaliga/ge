// Quake II's recordings of the listen game and its record command's words (q2_record.hpp).
//
// ge:summary Quake II's recordings of the listen game (.dm2, .mvd2) and its record words
// ge:keywords q2 record dm2 mvd2 multiview q2_listen_recording q2_joined_record q2_demo_size
// ge:skill shooter replay
// ge:test tests/shooters_edge_listen_test.cpp
#include "shooters_edge/games/q2/client/q2_record.hpp"

#include <cstdio>
#include <filesystem>
#include <utility>
#include <vector>

#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/games/q2/server/q2_mvd2.hpp"
#include "shooters_edge/games/q2/server/q2_mvd2_live.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"

namespace shooters_edge::client {

namespace {

// Whether Quake II's game `l` has company: coop on, or a companion (a bot) seated.
bool company(const Listen& l) {
  const ge::console::Cvar* coop = l.server->cvars.find("coop");
  if (coop != nullptr && coop->on()) return true;
  for (const auto& c : l.server->clients)
    if (c.active && c.bot) return true;
  return false;
}

// Who Quake II's multiview recording of `l` holds: every player, the companions with them (they
// are bots, which a server's own recorder leaves out by default), each from his own move.
sv::Mvd2Capture capture(const Listen& l) {
  sv::Mvd2Capture cap;
  cap.flags = 4;
  if (sv::Q2Server* sq = sv::q2_of(*l.rules))
    for (int i = 0; i < sh::kMaxClients; i++) cap.moves[i] = &sq->players[i].move;
  return cap;
}

// The player's view alone (slot 0), Quake II's own recording.
class Q2Recording final : public GameRecording {
 public:
  Q2Recording(const Listen& l, const sv::Q2WireOptions& opt) {
    sv::q2_record_start(rec_, *l.server, 0, opt);
  }
  bool everyone() const override { return false; }
  bool frame(const Listen& l) override {
    if (company(l)) return false;  // a companion came in: the level goes on as a multiview one
    if (sv::Q2Server* sq = l.rules ? sv::q2_of(*l.rules) : nullptr)
      sv::q2_record_frame(rec_, *l.server, static_cast<int32_t>(sq->frame_number),
                          &sq->players[0].move);
    return true;
  }
  void end(std::vector<uint8_t>& plain, int64_t& frames) override {
    sv::q2_record_stop(rec_);
    plain = std::move(rec_.bytes);
    frames = rec_.frames;
  }

 private:
  sv::Q2Recorder rec_;
};

// Every player's view, Quake II's multiview recording.
class Q2Multiview final : public GameRecording {
 public:
  Q2Multiview(const Listen& l, const sv::Q2WireOptions& opt) : opt_(opt) {
    sv::Mvd2Level level;
    sv::q2_mvd2_level(*l.server, opt_, capture(l), live_, level);
    sv::mvd2_write_magic(bytes_);
    sv::mvd2_write_level(bytes_, level);
    last_ = std::move(level.base);
    if (const sv::Q2Server* sq = sv::q2_of(*l.rules)) at_ = sq->frame_number;
  }
  bool everyone() const override { return true; }
  bool frame(const Listen& l) override {
    const sv::Q2Server* sq = l.rules ? sv::q2_of(*l.rules) : nullptr;
    if (sq == nullptr || sq->frame_number == at_) return true;
    sv::Mvd2Frame now;
    sv::q2_mvd2_frame(*l.server, opt_, capture(l), live_, now);
    sv::mvd2_write_frame(bytes_, last_, now);
    last_ = std::move(now);
    at_ = sq->frame_number;
    frames_++;
    return true;
  }
  void end(std::vector<uint8_t>& plain, int64_t& frames) override {
    sv::mvd2_write_end(bytes_);
    plain = std::move(bytes_);
    frames = frames_;
  }

 private:
  sv::Q2WireOptions opt_;
  sv::Mvd2Live live_;
  sv::Mvd2Frame last_;          // the frame written last (the game state's at the start)
  std::vector<uint8_t> bytes_;  // the recording so far
  int64_t frames_ = 0;
  int64_t at_ = -1;  // the rules frame written last
};

}  // namespace

std::unique_ptr<GameRecording> q2_listen_recording(const Listen& l,
                                                   const ge::shooter::Locs* places) {
  if (l.rules == nullptr || sv::q2_of(*l.rules) == nullptr) return nullptr;
  sv::Q2WireOptions opt;
  opt.server_count = static_cast<int32_t>(l.maps_started) + 1;
  if (l.map) opt.map_checksum = sv::q2_map_checksum(l.map->file);
  if (l.map && l.map->spec.brushes) sv::q2_sky(*l.map->spec.brushes, opt);
  if (places != nullptr) opt.stuffed = ge::classic::recorded_loc_lines(*places);
  opt.stuffed.insert(opt.stuffed.begin(), ge::classic::recorded_start_now());
  if (company(l)) return std::make_unique<Q2Multiview>(l, opt);  // the companions' views too
  return std::make_unique<Q2Recording>(l, opt);
}

// `n` bytes as Quake II says a recording's size: decimal units, a tenth below ten of them.
std::string q2_demo_size(int64_t n) {
  char text[32];
  if (n >= 1000000000)
    std::snprintf(text, sizeof text, "%.1f GB", static_cast<double>(n) / 1e9);
  else if (n >= 10000000)
    std::snprintf(text, sizeof text, "%lld MB", static_cast<long long>(n / 1000000));
  else if (n >= 1000000)
    std::snprintf(text, sizeof text, "%.1f MB", static_cast<double>(n) / 1e6);
  else if (n >= 1000)
    std::snprintf(text, sizeof text, "%lld kB", static_cast<long long>(n / 1000));
  else
    std::snprintf(text, sizeof text, n == 1 ? "%lld byte" : "%lld bytes",
                  static_cast<long long>(n));
  return text;
}

// -e and -s set the original's frame buffer; ours copies the server's messages whole, so they
// change nothing.
void q2_joined_record(ge::console::Console& c, const ge::console::Args& a, JoinedRecord& j) {
  bool gzip = false;
  std::string name;
  for (size_t i = 1; i < a.size(); i++) {
    const std::string& w = a[i];
    if (w == "-h" || w == "--help") {
      c.print(
          "Usage: record [-h] [-z] [-e] [-s] <filename>\nBegin client demo recording.\n"
          "-h | --help: display this message\n-z | --compress: compress demo with gzip\n"
          "-e | --extended: use extended packet size\n-s | --standard: use standard packet "
          "size");
      return;
    }
    if (w == "-z" || w == "--compress") {
      gzip = true;
    } else if (w == "-e" || w == "--extended" || w == "-s" || w == "--standard") {
    } else if (w.size() > 1 && w[0] == '-') {
      c.print("Unknown option: " + w + ".\nTry record --help for more information.");
      return;
    } else {
      name = w;
    }
  }
  if (const std::string now = j.path(); !now.empty()) {
    c.print("Already recording (" + q2_demo_size(j.bytes ? j.bytes() : 0) + ").");
    return;
  }
  if (name.empty()) {
    c.print("Missing filename argument.\nTry record --help for more information.");
    return;
  }
  for (char& ch : name)  // what a file's name may not hold becomes an underscore
    if (ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' ||
        ch == '>' || ch == '|' || static_cast<unsigned char>(ch) < 32)
      ch = '_';
  if (name.size() < 4 || name.compare(name.size() - 4, 4, ".dm2") != 0) name += ".dm2";
  if (gzip) name += ".gz";
  const std::filesystem::path file = std::filesystem::path(j.folder()) / name;
  std::string error;
  if (!j.open(file, error))
    c.print("Couldn't open " + name + ": " + error);
  else
    c.print("Recording client demo to " + file.string() + ".");
}

}  // namespace shooters_edge::client
