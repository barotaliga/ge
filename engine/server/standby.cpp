// The players' words that step a match's settings before it starts (standby.hpp states the rules).
//
// ge:summary The standby words: the time and frag steps, overtime, silence and prewar
// ge:keywords standby_command standby_time_step timeup fragsup overtime overtimeup silence prewar
// ge:skill net
// ge:test tests/server_standby_test.cpp
#include "server/standby.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace ge::server {

namespace {

constexpr int kTimeCapDefault = 30;  // the steps' cap when sv_timelimit_max is 0 (no vote cap)
constexpr int kFragsMax = 100;

int whole(double x) { return std::isnan(x) ? 0 : static_cast<int>(std::lround(std::max(0.0, x))); }

double number(const StandbyRead& read, std::string_view name) {
  return read.number != nullptr ? read.number(read.ctx, name) : std::nan("");
}

// The setting the word steps, or the caller told this server has none.
bool have(const StandbyRead& read, std::string_view name, StandbyAnswer& out) {
  if (!std::isnan(number(read, name))) return true;
  out.caller = "This server has no " + std::string(name) + " to change.";
  return false;
}

std::string minutes_words(int m) { return std::to_string(m) + (m == 1 ? " minute" : " minutes"); }

const char* overtime_words(int mode) {
  switch (mode) {
    case 1:
      return "Overtime: extra time";
    case 2:
      return "Overtime: sudden death";
    case 3:
      return "Overtime: tie-break";
    case 4:
      return "Overtime: golden frag";
    default:
      return "Overtime: off";
  }
}

const char* prewar_words(int level) {
  switch (level) {
    case 0:
      return "Nobody may fire before the match";
    case 2:
      return "Players may fire and jump once they are ready";
    default:
      return "Players may fire before the match";
  }
}

// The time limit set to `minutes`, or the caller told why not.
void set_time(const StandbyRead& read, int minutes, StandbyAnswer& out) {
  const int now = whole(number(read, "timelimit"));
  if (minutes == now) {
    out.caller = "The time limit is still " + minutes_words(now) + ".";
    return;
  }
  if (minutes == 0 && whole(number(read, "fraglimit")) == 0) {
    out.caller = "A match needs a time limit or a frag limit: set a frag limit first.";
    return;
  }
  out.changes.push_back({"timelimit", std::to_string(minutes)});
  out.everyone = "Match length set to " + minutes_words(minutes) + ".";
}

void set_frags(const StandbyRead& read, int frags, StandbyAnswer& out) {
  const int now = whole(number(read, "fraglimit"));
  if (frags == now) {
    out.caller = "The frag limit is still " + std::to_string(now) + ".";
    return;
  }
  if (frags == 0 && whole(number(read, "timelimit")) == 0) {
    out.caller = "A match needs a time limit or a frag limit: set a time limit first.";
    return;
  }
  out.changes.push_back({"fraglimit", std::to_string(frags)});
  out.everyone = frags == 0 ? std::string("Frag limit off.")
                            : "Frag limit set to " + std::to_string(frags) + ".";
}

int time_cap(const StandbyRead& read) {
  const int cap = whole(number(read, "sv_timelimit_max"));
  return cap > 0 ? cap : kTimeCapDefault;
}

// `time5` .. `time30`: the minutes, or 0 for any other word.
int time_word(std::string_view word) {
  for (const int m : {5, 10, 15, 20, 25, 30})
    if (word == "time" + std::to_string(m)) return m;
  return 0;
}

}  // namespace

int standby_time_step(int minutes, bool up, int cap) {
  int next = 0;
  if (up)
    next = minutes < 1 ? 1 : minutes < 3 ? 3 : minutes < 5 ? 5 : minutes + 5;
  else
    next = minutes > 10 ? minutes - 5 : minutes > 5 ? 5 : minutes > 3 ? 3 : minutes > 1 ? 1 : 0;
  return std::clamp(next, 0, std::max(cap, 0));
}

bool standby_command(std::string_view line, const StandbyCaller& who, const StandbyRead& read,
                     StandbyAnswer& out) {
  while (!line.empty() && line.front() == ' ') line.remove_prefix(1);
  while (!line.empty() && (line.back() == ' ' || line.back() == '\n')) line.remove_suffix(1);
  const std::string_view word = line.substr(0, line.find(' '));
  const bool time = word == "timeup" || word == "timedown" || word == "timeup1" ||
                    word == "timedown1" || time_word(word) != 0;
  const bool frags = word == "fragsup" || word == "fragsdown";
  if (!time && !frags && word != "overtime" && word != "overtimeup" && word != "silence" &&
      word != "prewar")
    return false;
  out = {};
  if (word == "prewar" && !who.admin) {
    out.caller = "Only an admin or a referee may change prewar.";
    return true;
  }
  if (who.in_match && !(word == "silence" && who.admin)) {
    out.caller = "The match is on: " + std::string(word) + " waits until it is over.";
    return true;
  }
  const std::string_view setting = time                   ? "timelimit"
                                   : frags                ? "fraglimit"
                                   : word == "overtime"   ? "sv_overtime"
                                   : word == "overtimeup" ? "sv_overtime_minutes"
                                   : word == "silence"    ? "sv_spectalk"
                                                          : "sv_prewar";
  if (!have(read, setting, out)) return true;
  if (time) {
    const int now = whole(number(read, "timelimit")), cap = time_cap(read);
    int next = time_word(word);
    if (word == "timeup" || word == "timedown")
      next = standby_time_step(now, word == "timeup", cap);
    else if (word == "timeup1" || word == "timedown1")
      next = now + (word == "timeup1" ? 1 : -1);
    set_time(read, std::clamp(next, 0, cap), out);
  } else if (frags) {
    const int now = whole(number(read, "fraglimit"));
    const int next = word == "fragsup" ? std::clamp(now + 10, 1, kFragsMax)
                     : now <= 1        ? 0
                                       : std::clamp(now - 10, 1, kFragsMax);
    set_frags(read, next, out);
  } else if (word == "overtime") {
    const int mode = (whole(number(read, "sv_overtime")) + 1) % 5;
    out.changes.push_back({"sv_overtime", std::to_string(mode)});
    out.everyone = overtime_words(mode);
    if (mode == 1) {
      const int m = std::max(1, whole(number(read, "sv_overtime_minutes")));
      out.everyone += ", " + minutes_words(m) + " at a time";
    }
    out.everyone += ".";
  } else if (word == "overtimeup") {
    const int m = whole(number(read, "sv_overtime_minutes")) % 10 + 1;
    out.changes.push_back({"sv_overtime_minutes", std::to_string(m)});
    out.everyone = "Overtime length set to " + minutes_words(m) + ".";
  } else if (word == "silence") {
    const bool talk = number(read, "sv_spectalk") == 0;
    out.changes.push_back({"sv_spectalk", talk ? "1" : "0"});
    out.everyone = who.in_match ? (talk ? "Players can now hear the spectators."
                                        : "Players can no longer hear the spectators.")
                                : (talk ? "Players will hear the spectators during the match."
                                        : "Players won't hear the spectators during the match.");
  } else {  // prewar
    const int level = (whole(number(read, "sv_prewar")) + 1) % 3;
    out.changes.push_back({"sv_prewar", std::to_string(level)});
    out.everyone = std::string(prewar_words(level)) + ".";
  }
  return true;
}

}  // namespace ge::server
