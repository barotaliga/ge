// A match recorded on its own in every mode (match_auto.hpp): its start and end, the recording kept
// or waiting, the console's log and the scores' screenshot.
//
// ge:summary A match recorded on its own: the lifecycle a joined server and a hosted match share
// ge:keywords match_auto_frame match_auto_start match_auto_end match_auto_save temp-recording
// ge:skill net replay
// ge:test tests/shooters_edge_match_auto_test.cpp
#include "shooters_edge/client/match_auto.hpp"

#include <cstdlib>
#include <fstream>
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
  return "Match recording saved to " + stem + "." + m.extension + ".";
}

// The waiting log written to its name; the line said.
std::string save_log(MatchAuto& m) {
  m.log_waiting = false;
  const std::string stem = free_match_file(m.dir, m.name, {"log"});
  std::string text;
  text.swap(m.log);
  if (stem.empty())
    return "Every log name from " + m.name + "_000 to _999 is taken; nothing saved.";
  const fs::path to = m.dir / (stem + ".log");
  std::error_code ec;
  fs::create_directories(to.parent_path(), ec);
  std::ofstream out(to, std::ios::binary | std::ios::trunc);
  out.write(text.data(), static_cast<std::streamsize>(text.size()));
  if (!out) return "Couldn't write the match's console log to " + to.string() + ".";
  return "Match console log saved to " + stem + ".log.";
}

// The console's lines kept from now on (the console's tap).
void start_log(MatchAuto& m, con::Console& c) {
  m.log.clear();
  m.log_waiting = false;
  m.logging = true;
  c.set_tap([&m](std::string_view line) {
    m.log.append(line);
    m.log.push_back('\n');
  });
}

void stop_log(MatchAuto& m, con::Console& c) {
  if (!m.logging) return;
  m.logging = false;
  c.set_tap(nullptr);
}

// match_auto_sshot: at an intermission's start, the screenshot set for three frames on.
void match_shot(MatchAuto& m, con::Console& c, const MatchCalls& calls, bool intermission) {
  if (intermission && !m.intermission && match_setting(c, "match_auto_sshot", 0) != 0 &&
      calls.screenshot && calls.facts) {
    const MatchFacts f = calls.facts();
    const std::string type = match_type(f);
    bool kind = false;
    for (const char* k : {"duel", "ffa", "2on2", "3on3", "4on4", "tdm", "multiteam", "arena",
                          "tfduel", "tfclanwar"})
      kind = kind || type == k;
    int others = 0;
    for (size_t i = 0; i < f.players.size(); i++)
      if (!f.players[i].spectator && static_cast<int>(i) != f.me) others++;
    if (kind && others == 0) {
      c.print("Auto screenshot cancelled.");
    } else if (kind) {
      m.shot_name = m.running ? m.name : calls.name ? calls.name() : std::string();
      m.shot_frames = 3;
    }
  }
  m.intermission = intermission;
  if (m.shot_frames <= 0) return;
  m.shot_frames--;
  if (m.shot_frames == 0 && intermission) {
    std::string why;
    if (!calls.screenshot(m.shot_name, why)) c.print(why);
  }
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
  const bool logged = m.logging;
  stop_log(m, c);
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
  if (logged) {
    m.log_waiting = true;
    if (m.log_mode == 2 && short_cut) {
      c.print("The match's console log was cut short, so it isn't saved (match_save keeps it).");
    } else if (m.log_mode == 2) {
      c.print(save_log(m));
    }
  }
}

void match_auto_start(MatchAuto& m, con::Console& c, const MatchSignals& s, const MatchCalls& calls,
                      double now_s) {
  if (m.running) match_auto_end(m, c, calls, now_s, true);
  if (s.spectating && match_setting(c, "match_auto_spectating", 0) == 0) return;
  const int mode = match_setting(c, "match_auto_record", 0);
  const int log_mode = match_setting(c, "match_auto_logconsole", 1);
  if (mode == 0 && log_mode == 0) return;
  if (!calls.folder) return;
  const fs::path dir = calls.folder();
  if (dir.empty()) return;
  m.dir = dir;
  m.name = calls.name ? calls.name() : std::string("match");
  m.extension = calls.extension;
  m.taken = calls.taken.empty() ? std::vector<std::string>{calls.extension} : calls.taken;
  m.mode = mode;
  m.log_mode = log_mode;
  m.began_s = now_s;
  m.end_at_s = -1;
  m.level = s.level;
  if (mode != 0 && s.recording_by_hand) {
    c.print("The match isn't recorded on its own: you are recording already.");
  } else if (mode != 0 && calls.open) {
    std::string error;
    if (calls.open(temp_file(m), error)) {
      m.recording = true;
      m.waiting = false;
      c.print("Recording the match.");
    } else {
      c.print(error);
    }
  }
  if (log_mode != 0) {
    c.print("Logging the match's console.");
    start_log(m, c);
  }
  m.running = m.recording || m.logging;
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
  match_shot(m, c, calls, s.intermission);
  if (m.running && s.standby) match_auto_end(m, c, calls, now_s, true);
  if (!m.running && m.standby && !s.standby && !s.intermission)
    match_auto_start(m, c, s, calls, now_s);
  if (m.running && s.intermission && m.end_at_s < 0) m.end_at_s = now_s + kMatchEndHoldS;
  m.standby = s.standby;
}

std::vector<std::string> match_auto_save(MatchAuto& m) {
  std::vector<std::string> said;
  if (!m.waiting && !m.log_waiting) return said;
  said.emplace_back("Saving the match...");
  if (m.waiting) said.push_back(save_match(m));
  if (m.log_waiting) said.push_back(save_log(m));
  return said;
}

}  // namespace shooters_edge::client
