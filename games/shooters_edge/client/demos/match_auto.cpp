// A match recorded on its own in every mode (match_auto.hpp): its start and end, the recording kept
// or waiting.
//
// ge:summary A match recorded on its own: the lifecycle a joined server and a hosted match share
// ge:keywords match_auto_frame match_auto_start match_auto_end match_auto_save temp-recording
// ge:skill net replay
// ge:test tests/shooters_edge_match_auto_test.cpp
#include "shooters_edge/client/demos/match_auto.hpp"

#include <cstdlib>
#include <system_error>

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace con = ge::console;

namespace {

fs::path temp_file(const MatchAuto& m) { return m.dir / "temp" / ("_match_." + m.extension); }

// The waiting recording moved to its name; the line said.
std::string save_match(MatchAuto& m) {
  m.waiting = false;
  const std::string stem = free_match_file(m.dir, m.name, m.taken);
  if (stem.empty()) return "Every name from " + m.name + "_000 to _999 is taken; nothing saved.";
  const fs::path to = m.dir / (stem + "." + m.extension);
  std::error_code ec;
  fs::create_directories(to.parent_path(), ec);
  fs::rename(temp_file(m), to, ec);
  if (ec)
    return "Couldn't save the match's recording as " + to.string() + " (" + ec.message() + ").";
  m.saved = to;
  return "Match recording saved to " + stem + "." + m.extension + ".";
}

}  // namespace

int match_setting(const con::Console& c, const char* name, int fallback) {
  const con::Cvar* v = c.cvars().find(name);
  return v != nullptr ? std::atoi(v->value.c_str()) : fallback;
}

void match_auto_end(MatchAuto& m, con::Console& c, const MatchCalls& calls, double now_s,
                    bool cut) {
  if (!m.running) return;
  if (cut && m.end_at_s >= 0) cut = false;  // its scores are in: an end
  m.running = false;
  m.end_at_s = -1;
  const bool short_cut = cut && now_s - m.began_s <= match_setting(c, "match_auto_minlength", 30);
  if (m.recording) {
    m.recording = false;
    if (calls.close) calls.close();
    m.waiting = true;
    if (m.mode == 1) {
      c.print("The match's recording is complete; type match_save to keep it.");
    } else if (short_cut) {
      c.print("The match's recording was cut short, so it isn't saved (match_save keeps it).");
    } else {
      c.print(save_match(m));
    }
  }
}

void match_auto_start(MatchAuto& m, con::Console& c, const MatchSignals& s, const MatchCalls& calls,
                      double now_s) {
  if (m.running) match_auto_end(m, c, calls, now_s, true);
  if (s.spectating && match_setting(c, "match_auto_spectating", 0) == 0) return;
  const int mode = match_setting(c, "match_auto_record", 0);
  if (mode == 0) return;
  if (!calls.folder) return;
  const fs::path dir = calls.folder();
  if (dir.empty()) return;
  m.dir = dir;
  m.name = calls.name ? calls.name() : std::string("match");
  m.extension = calls.extension;
  m.taken = calls.taken.empty() ? std::vector<std::string>{calls.extension} : calls.taken;
  m.mode = mode;
  m.began_s = now_s;
  m.end_at_s = -1;
  m.level = s.level;
  if (s.recording_by_hand) {
    c.print("The match isn't recorded on its own: you are recording already.");
  } else if (calls.open) {
    std::string error;
    if (calls.open(temp_file(m), error)) {
      m.recording = true;
      m.waiting = false;
      c.print("Recording the match.");
    } else {
      c.print(error);
    }
  }
  m.running = m.recording;
}

void match_auto_frame(MatchAuto& m, con::Console& c, const MatchSignals& s, const MatchCalls& calls,
                      double now_s) {
  if (!s.in_game) {
    if (m.running) match_auto_end(m, c, calls, now_s, true);
    m.standby = false;
    m.level = -1;
    return;
  }
  if (m.level != s.level) {  // a new level: the old one's match is over
    if (m.running) match_auto_end(m, c, calls, now_s, true);
    m.standby = false;
    m.level = s.level;
  }
  if (m.running && m.end_at_s >= 0 && now_s >= m.end_at_s)
    match_auto_end(m, c, calls, now_s, false);
  if (m.running && s.standby) match_auto_end(m, c, calls, now_s, true);
  if (!m.running && m.standby && !s.standby && !s.intermission)
    match_auto_start(m, c, s, calls, now_s);
  if (m.running && s.intermission && m.end_at_s < 0) m.end_at_s = now_s + kMatchEndHoldS;
  m.standby = s.standby;
}

std::vector<std::string> match_auto_save(MatchAuto& m) {
  std::vector<std::string> said;
  if (!m.waiting) return said;
  said.emplace_back("Saving the match...");
  said.push_back(save_match(m));
  return said;
}

}  // namespace shooters_edge::client
