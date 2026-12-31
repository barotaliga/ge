// Any shooter's demo transport (demo_transport.hpp).
//
// ge:summary Any shooter's demo transport: speed, pause, seek, skips, highlights, the console words
// ge:keywords demo playback transport add_demo_transport parse_clock
// ge:skill shooter replay console
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#include "shooter/demo_transport.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace ge::shooter {

double parse_clock(const std::string& text) {
  if (text.empty()) return -1;
  double total = 0;
  size_t at = 0;
  int parts = 0;
  while (at <= text.size()) {
    const size_t colon = text.find(':', at);
    const std::string part = text.substr(at, colon == std::string::npos ? colon : colon - at);
    char* end = nullptr;
    const double v = std::strtod(part.c_str(), &end);
    if (part.empty() || end == part.c_str() || *end != '\0' || v < 0) return -1;
    total = total * 60 + v;
    parts++;
    if (colon == std::string::npos) break;
    at = colon + 1;
  }
  return parts > 3 ? -1 : total;
}

double parse_tenths_clock(const std::string& text) {
  const auto digits = [](const std::string& d) {
    if (d.empty() || d.size() > 9) return -1.0;
    double v = 0;
    for (char c : d) {
      if (c < '0' || c > '9') return -1.0;
      v = v * 10 + (c - '0');
    }
    return v;
  };
  const size_t colon = text.find(':');
  const size_t dot = text.find('.');
  if (colon != std::string::npos &&
      (text.find(':', colon + 1) != std::string::npos || (dot != std::string::npos && dot < colon)))
    return -1;
  if (dot != std::string::npos && text.find('.', dot + 1) != std::string::npos) return -1;
  const size_t s_from = colon == std::string::npos ? 0 : colon + 1;
  const double m = colon == std::string::npos ? 0 : digits(text.substr(0, colon));
  const double sec = digits(text.substr(s_from, dot == std::string::npos ? dot : dot - s_from));
  const double tenths = dot == std::string::npos ? 0 : digits(text.substr(dot + 1));
  if (m < 0 || sec < 0 || tenths < 0) return -1;
  return m * 60 + sec + tenths / 10;
}

namespace {

// Quake II's `seek [+-]<timespec|percent>[%]` into the asks (parse_tenths_clock).
void q2_seek(console::Console& c, DemoTransport& p, const console::Args& a, bool playing) {
  const std::string w = a.size() > 1 ? a[1] : "";
  if (a.size() != 2 || w.empty()) {
    c.print("Usage: seek [+-]<timespec|percent>[%]");
    return;
  }
  if (!playing) {
    c.print("Not playing a demo.");
    return;
  }
  const bool rel = w[0] == '+' || w[0] == '-';
  const double sign = w[0] == '-' ? -1 : 1;
  const std::string body = rel ? w.substr(1) : w;
  if (!body.empty() && body.back() == '%') {
    char* end = nullptr;
    const std::string n = body.substr(0, body.size() - 1);
    const double v = std::strtod(n.c_str(), &end);
    if (n.empty() || end == n.c_str() || *end != '\0' || !(v >= 0)) {
      c.print("Invalid percentage.");
      return;
    }
    if (rel)
      p.share_skip_ask += sign * v / 100;
    else
      p.share_ask = std::min(v, 100.0) / 100;
    return;
  }
  const double t = parse_tenths_clock(body);
  if (t < 0) {
    c.print(rel ? "Invalid relative timespec." : "Invalid absolute timespec.");
    return;
  }
  if (rel)
    p.skip_ask += sign * t;
  else
    p.seek_ask = t;
}

// `demo_match`: the matches listed (`word` ""), or the demo sent to one of them.
void to_match(console::Console& c, DemoTransport& p, const DemoCalls& calls,
              const std::string& word) {
  if (calls.playing && !calls.playing()) {
    c.print("No demo is playing.");
    return;
  }
  const std::vector<DemoMatch> all = calls.matches ? calls.matches() : std::vector<DemoMatch>{};
  if (all.empty()) {
    c.print("This demo has no match to go to.");
    return;
  }
  const double now = calls.now_s ? calls.now_s() : 0;
  constexpr double kJustBegun = 2;  // s into a match, `prev` still means the one before it
  int to = -1;
  if (word.empty()) {
    for (size_t i = 0; i < all.size(); i++) {
      const int s = static_cast<int>(all[i].start_s);
      char at[32];
      std::snprintf(at, sizeof at, "%d  %d:%02d  ", static_cast<int>(i) + 1, s / 60, s % 60);
      c.print(at + all[i].what);
    }
    return;
  }
  if (word == "next") {
    for (size_t i = all.size(); i-- > 0;)
      if (all[i].start_s > now) to = static_cast<int>(i);
    if (to < 0) c.print("This is the last match.");
  } else if (word == "prev") {
    to = 0;
    for (size_t i = 0; i < all.size(); i++)
      if (all[i].start_s < now - kJustBegun) to = static_cast<int>(i);
  } else {
    to = std::atoi(word.c_str()) - 1;
    if (to < 0 || to >= static_cast<int>(all.size())) {
      to = -1;
      c.print("This demo has " + std::to_string(all.size()) +
              (all.size() == 1 ? " match." : " matches."));
    }
  }
  if (to >= 0) p.seek_ask = all[static_cast<size_t>(to)].start_s;
}

}  // namespace

void add_demo_transport(console::Console& console, DemoTransport& p, const DemoCalls& calls) {
  using Con = console::Console;
  using CArgs = console::Args;
  console.add_command("demo_speed",
                      "demo_speed <x>: Sets the playing demo's speed, from 0 to 20; 0 pauses it.",
                      [&p](Con& c, const CArgs& a) {
                        if (a.size() > 1) {
                          char* end = nullptr;
                          const double x = std::strtod(a[1].c_str(), &end);
                          if (end == a[1].c_str() || *end != '\0' || !std::isfinite(x)) {
                            c.print("demo_speed takes a number from 0 to 20 (demo_speed 2)");
                            return;
                          }
                          p.speed = std::clamp(x, 0.0, 20.0);
                        }
                        char said[48];
                        std::snprintf(said, sizeof said, "demo_speed %g", p.speed);
                        c.print(said);
                      });
  console.set_command_related("demo_speed", "demo_pause");
  console.add_command(
      "demo_track",
      "demo_track <slot>: Makes a multiview demo's view follow the player in that slot.",
      [&p, calls](Con& c, const CArgs& a) {
        if (a.size() > 1) p.track = std::atoi(a[1].c_str());
        if (calls.tracked) calls.tracked(p.track);
        c.print("demo_track " + std::to_string(p.track) +
                (p.track < 0 ? " (the lowest slot playing)" : ""));
      });
  console.set_command_related("demo_track", "autotrack");
  console.add_command("demo_pause",
                      "demo_pause [0|1]: Pauses or plays the demo playing; 1 holds it, 0 plays it.",
                      [&p](Con& c, const CArgs& a) {
                        const bool was = p.paused;
                        p.paused = a.size() > 1 ? a[1] != "0" : !p.paused;
                        if (a.size() < 2 || p.paused != was)
                          c.print(p.paused ? "demo paused" : "demo playing");
                      });
  console.set_command_related("demo_pause", "demo_speed demo_seek");
  console.add_command(
      "demo_seek",
      "demo_seek <time>: Moves the playing demo to a time, in seconds or minutes and seconds.",
      [&p](Con& c, const CArgs& a) {
        const double at = parse_clock(a[1]);
        if (at < 0)
          c.print("demo_seek: name a time (demo_seek 83, demo_seek 1:23)");
        else
          p.seek_ask = at;
      });
  console.set_command_related("demo_seek", "demo_snapshots demo_pause");
  console.add_command(
      "demo_jump",
      "demo_jump [+|-][m:]<s>: Moves the playing demo to a time, or on or back by that much.",
      [&p, calls](Con& c, const CArgs& a) {
        if (a[0].size() == 4 && (a[0][0] | 0x20) == 's' && (a[0][1] | 0x20) == 'e' &&
            (a[0][2] | 0x20) == 'e' &&
            (a[0][3] | 0x20) == 'k') {  // Quake II's spelling takes its own forms
          q2_seek(c, p, a, !calls.playing || calls.playing());
          return;
        }
        const std::string w = a.size() > 1 ? a[1] : "";
        const bool rel = !w.empty() && (w[0] == '+' || w[0] == '-');
        const double t = parse_clock(rel ? w.substr(1) : w);
        if (a.size() != 2 || t < 0 || std::count(w.begin(), w.end(), ':') > 1) {
          c.print("Usage: demo_jump [+|-][m:]<s> (seconds)");
          return;
        }
        if (!rel)
          p.seek_ask = t;
        else
          p.skip_ask += w[0] == '-' ? -t : t;
      });
  console.add_command("demo_jump_end",
                      "demo_jump_end: Moves the playing demo to two seconds before its end.",
                      [&p](Con&, const CArgs&) { p.end_ask = true; });
  console.add_command(
      "demo_skip",
      "demo_skip <s>: Moves the playing demo on by that many seconds, or back when negative.",
      [&p](Con& c, const CArgs& a) {
        if (a.size() < 2)
          c.print("demo_skip: name the seconds (demo_skip 15, demo_skip -5)");
        else
          p.skip_ask += std::atof(a[1].c_str());
      });
  console.add_command("demo_next", "demo_next: Moves the playing demo to its next highlight.",
                      [&p](Con&, const CArgs&) { p.jump_ask++; });
  console.set_command_related("demo_next", "demo_prev demo_highlights");
  console.add_command("demo_prev",
                      "demo_prev: Moves the playing demo back to the last highlight before now.",
                      [&p](Con&, const CArgs&) { p.jump_ask--; });
  console.set_command_related("demo_prev", "demo_next demo_highlights");
  console.add_command("demo_highlights",
                      "demo_highlights [all]: Lists the playing demo's highlights, the tracked "
                      "player's or everyone's.",
                      [calls](Con& c, const CArgs& a) {
                        if (!calls.highlights) return;
                        for (const std::string& line : calls.highlights(a[1] == "all"))
                          c.print(line);
                      });
  console.set_command_related("demo_highlights", "demo_next demo_prev");
  console.add_command(
      "demo_match",
      "demo_match [<number>|next|prev]: Moves the playing demo to the start of a match in it. With "
      "no number it lists them.",
      [&p, calls](Con& c, const CArgs& a) { to_match(c, p, calls, a.size() > 1 ? a[1] : ""); });
  console.set_command_related("demo_match", "demo_seek demo_next");
  console.cvars().bind({.name = "demo_skip_forward",
                        .fallback = "15",
                        .flags = console::kArchive,
                        .help = "How far forward Right (or L) moves a demo, in seconds.",
                        .kind = console::CvarKind::number,
                        .min = 0,
                        .max = 3600,
                        .values = "0..3600: that many seconds (15 the default)"},
                       &p.skip_forward_s);
  console.cvars().bind({.name = "demo_skip_back",
                        .fallback = "5",
                        .flags = console::kArchive,
                        .help = "How far back Left (or J) moves a demo, in seconds.",
                        .kind = console::CvarKind::number,
                        .min = 0,
                        .max = 3600,
                        .values = "0..3600: that many seconds (5 the default)"},
                       &p.skip_back_s);
  console.cvars().bind(
      {.name = "demo_bar",
       .fallback = "1",
       .flags = console::kArchive,
       .help = "When a demo's play bar shows.",
       .kind = console::CvarKind::integer,
       .min = 0,
       .max = 2,
       .values =
           "0: hidden; 1: after the pointer moves or a key is pressed (the default); 2: always",
       .related = "demo_seek demo_pause"},
      &p.bar);
  console.cvars().bind({.name = "demo_jump_skip_messages",
                        .fallback = "1",
                        .flags = console::kArchive,
                        .help = "Whether the messages a demo jump passes over are left unshown.",
                        .kind = console::CvarKind::boolean,
                        .values = "1: left unshown (the default); 0: printed as the jump reads "
                                  "them"},
                       &p.skip_messages);
  console.cvars().bind({.name = "demo_snapshots",
                        .fallback = "10",
                        .flags = console::kArchive,
                        .help = "How often a playing demo is kept as it stands, in seconds, so a "
                                "jump back starts from there instead of from the beginning.",
                        .kind = console::CvarKind::number,
                        .min = 0,
                        .max = 3600,
                        .values = "0: none kept, a jump back reads from the beginning; 10: every "
                                  "ten seconds (the default)",
                        .related = "demo_seek"},
                       &p.snap_every_s);
}

}  // namespace ge::shooter
