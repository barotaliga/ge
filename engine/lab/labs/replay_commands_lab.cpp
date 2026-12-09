// LAB `replay-commands`: WHAT EVERY PLAYER PRESSED, KEPT IN A RECORDING, AND WHAT IT COSTS
// (engine/replay/commands.hpp; docs/tv.md § Players' input). Seeded hands play a match: each
// player runs commands at a client's rate, the view swept by a pointer whose speed wanders, the
// move keys held for stretches, jump tapped, fire held in bursts, a weapon picked now and then and
// in hand from then on, a shot each time the weapon is ready while fire is held.
// The commands go into a replay file's commands track a server frame at a time, a block a second,
// and are read back from the file: every command must come back bit for bit, from the start and
// from any block alone. The lab measures the track's size against the same commands kept as
// plain records, for several line-ups.
//
// The pictures: one player's hands over ten seconds as read back from the file (a row a button,
// the shots by weapon, the view's yaw and pitch, the pointer's speed), and the bytes a minute of
// match each form takes by the number of players.
//
// ge:summary Lab: players' input on a replay file's commands track, read back and sized
// ge:keywords lab replay-commands commands track player-input keys buttons view size bytes hands
// ge:skill replay labs
// ge:test tests/replay_commands_test.cpp
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "replay/commands.hpp"
#include "replay/stream.hpp"

namespace {

namespace gl = ge::lab;
namespace rp = ge::replay;
namespace gc = ge::core;

constexpr const char* kButtons = "forward back left right jump fire";
constexpr int kButtonCount = 6;
constexpr const char* kWeapons = "axe shotgun double nails heavy grenades rockets beam";
constexpr uint32_t kForward = 1, kBack = 2, kLeft = 4, kRight = 8, kJump = 16, kFire = 32;
constexpr int kPlainBytes = 44;  // a command as a plain record: four numbers, six floats, a mouse

std::string fmt(double v, int digits) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}

// One player's hands, stepped a command at a time.
struct Hands {
  gc::Rng rng{1};
  rp::PlayerCommand c;
  int turn = 0, tilt = 0;  // the pointer's counts a command, wandering
  int hold = 0;            // commands until the move keys change
  int burst = 0;           // commands of fire left
  int msec_left = 0;       // of the 1000 a second's commands share
  int ready_ms = 0;        // until the weapon in hand can fire again
};

// How long each weapon takes to fire again, in ms (weapon 1 up to 8).
constexpr int kRefireMs[9] = {0, 500, 500, 700, 100, 200, 600, 800, 100};

rp::PlayerCommand step(Hands& h, int rate) {
  rp::PlayerCommand& c = h.c;
  // 1000 ms shared out over `rate` commands, so their lengths differ by one as a client's do.
  h.msec_left += 1000;
  c.msec = static_cast<uint32_t>(h.msec_left / rate);
  h.msec_left -= static_cast<int>(c.msec) * rate;
  h.turn = std::clamp(h.turn + gc::int_in(h.rng, -6, 6), -60, 60);
  h.tilt = std::clamp(h.tilt + gc::int_in(h.rng, -2, 2), -12, 12);
  // A pointer at rest a third of the time: the view holds, the command is two bytes.
  const bool still = gc::int_in(h.rng, 0, 2) == 0;
  c.mouse[0] = still ? 0 : h.turn;
  c.mouse[1] = still ? 0 : h.tilt;
  c.view[1] -= static_cast<float>(c.mouse[0]) * 0.022F;
  c.view[0] = std::clamp(c.view[0] + static_cast<float>(c.mouse[1]) * 0.022F, -89.0F, 89.0F);
  if (c.view[1] < 0.0F) c.view[1] += 360.0F;
  if (c.view[1] >= 360.0F) c.view[1] -= 360.0F;
  if (--h.hold <= 0) {
    h.hold = gc::int_in(h.rng, rate / 4, rate * 2);
    uint32_t keys = gc::int_in(h.rng, 0, 9) < 8 ? kForward : gc::int_in(h.rng, 0, 1) ? kBack : 0U;
    const int side = gc::int_in(h.rng, 0, 3);
    keys |= side == 0 ? kLeft : side == 1 ? kRight : 0U;
    c.buttons = (c.buttons & (kJump | kFire)) | keys;
  }
  c.buttons &= ~kJump;
  if (gc::int_in(h.rng, 0, rate) == 0) c.buttons |= kJump;
  if (h.burst > 0) {
    h.burst--;
  } else if (gc::int_in(h.rng, 0, rate * 3) == 0) {
    h.burst = gc::int_in(h.rng, rate / 8, rate);
  }
  c.buttons = h.burst > 0 ? c.buttons | kFire : c.buttons & ~kFire;
  c.move[0] = c.buttons & kForward ? 320.0F : c.buttons & kBack ? -320.0F : 0.0F;
  c.move[1] = c.buttons & kRight ? 320.0F : c.buttons & kLeft ? -320.0F : 0.0F;
  c.select = gc::int_in(h.rng, 0, rate * 8) == 0 ? gc::int_in(h.rng, 1, 8) : 0;
  // The weapon picked is in hand from this command on; it shoots whenever fire is held and it is
  // ready (no draw from the stream, so the hands above play as they did before weapons were kept).
  if (c.select != 0) c.weapon = static_cast<uint32_t>(c.select);
  if (c.weapon == 0) c.weapon = 1;
  h.ready_ms = std::max(0, h.ready_ms - static_cast<int>(c.msec));
  c.fired = 0;
  if ((c.buttons & kFire) != 0 && h.ready_ms == 0) {
    c.fired = c.weapon;
    h.ready_ms = kRefireMs[c.weapon];
  }
  return c;
}

struct Match {
  std::vector<rp::TimedCommand> commands;  // as played
  std::vector<uint8_t> file;               // a replay file holding the commands track alone
  size_t chunk_bytes = 0;                  // the chunks before the block's packing
  size_t bare_bytes = 0;                   // the same chunks with no weapons kept
};

// `players` play `seconds` at `rate` commands a second each, the server at `frames` a second.
Match play(int players, int seconds, int rate, int frames, uint32_t seed) {
  Match m;
  std::vector<Hands> hands(static_cast<size_t>(players));
  for (int p = 0; p < players; p++) {
    hands[static_cast<size_t>(p)].rng = gc::make_rng(seed * 977U + static_cast<uint32_t>(p));
    hands[static_cast<size_t>(p)].c.player = static_cast<uint32_t>(p);
  }
  rp::StreamHeader h;
  h.game = "hands";
  h.meta = {{"map", "none"}};
  rp::CommandLayout layout;
  layout.buttons = kButtons;
  layout.weapons = kWeapons;
  rp::commands_meta(layout, h.meta);
  h.tracks = {{1, rp::TrackKind::commands, rp::TrackCodec::zstd, "commands"}};
  rp::StreamWriter w;
  rp::stream_begin(w, h, m.file);
  rp::CommandState state, bare_state;
  std::vector<rp::PlayerCommand> frame, bare;
  std::vector<uint8_t> chunk;
  std::vector<int> owed(static_cast<size_t>(players), 0);
  for (int f = 0; f < seconds * frames; f++) {
    const int64_t ms = static_cast<int64_t>(f) * 1000 / frames;
    frame.clear();
    // Each player's commands that arrived this frame: `rate` a second spread over the frames.
    for (int p = 0; p < players; p++) {
      int& o = owed[static_cast<size_t>(p)];
      for (o += rate; o >= frames; o -= frames)
        frame.push_back(step(hands[static_cast<size_t>(p)], rate));
    }
    for (const rp::PlayerCommand& c : frame) m.commands.push_back({ms, c});
    chunk.clear();
    rp::commands_chunk(state, frame, chunk);
    m.chunk_bytes += chunk.size();
    // The weapons section's share: the same frame written with no weapon and no shot.
    bare = frame;
    for (rp::PlayerCommand& c : bare) c.weapon = c.fired = 0;
    std::vector<uint8_t> bare_chunk;
    rp::commands_chunk(bare_state, bare, bare_chunk);
    m.bare_bytes += bare_chunk.size();
    rp::stream_add(w, 1, ms, chunk);
    if (f % frames == frames - 1) {
      rp::stream_end_block(w, f / frames % 10 == 0);
      rp::commands_reset(state);
      rp::commands_reset(bare_state);
    }
  }
  rp::stream_finish(w, {});
  return m;
}

void run(gl::Lab& lab) {
  const int seconds = static_cast<int>(lab.arg_num("seconds"));
  const int rate = static_cast<int>(lab.arg_num("rate"));
  const int frames = static_cast<int>(lab.arg_num("frames"));
  const auto seed = static_cast<uint32_t>(lab.arg_num("seed"));
  std::vector<int> lineups;
  {
    const std::string& s = lab.arg("players");
    for (size_t at = 0; at < s.size();) {
      const size_t comma = std::min(s.find(',', at), s.size());
      lineups.push_back(std::atoi(s.substr(at, comma - at).c_str()));
      at = comma + 1;
    }
  }

  gl::LabTable table{
      "a minute of match by line-up: every player's commands as plain records, as the track's "
      "chunks, and in the file",
      {"players", "commands", "read back the same", "from a block alone", "plain kB/min",
       "chunks kB/min", "in the file kB/min", "bytes a command", "of plain", "shots",
       "weapons' share of the chunks"},
      {}};
  gl::LineChart sizes;
  sizes.frame = {"A MINUTE OF EVERY PLAYER'S INPUT, BY LINE-UP",
                 lab.arg("rate") + " commands a second a player, " + lab.arg("frames") +
                     " server frames a second; seed " + lab.arg("seed"),
                 "players", "kB a minute of match"};
  sizes.spikes = false;
  gl::Trace plain{"plain records (44 bytes a command)", {}, {}};
  gl::Trace chunks{"the track's chunks", {}, {}};
  gl::Trace filed{"in the file (packed a block)", {}, {}};
  int wrong = 0;
  Match shown;
  for (const int players : lineups) {
    Match m = play(players, seconds, rate, frames, seed);
    rp::CommandLayout layout;
    std::vector<rp::TimedCommand> got;
    std::string error;
    bool same = rp::stream_commands(m.file, layout, got, error) && got.size() == m.commands.size();
    for (size_t i = 0; same && i < got.size(); i++)
      same = got[i].command == m.commands[i].command && got[i].time_ms == m.commands[i].time_ms;
    // A LATE READER: the last block alone, its state started fresh, gives the last second.
    bool alone = false;
    {
      rp::StreamReader r;
      rp::Block b, last;
      std::string e;
      if (rp::read_stream_header(m.file, r, e))
        while (rp::next_block(r, b, e)) last = b;
      rp::CommandState fresh;
      std::vector<rp::PlayerCommand> tail;
      alone = !last.chunks.empty();
      for (const rp::Chunk& c : last.chunks)
        alone = rp::read_commands(fresh, c.bytes, tail, e) && alone;
      alone = alone && tail.size() <= m.commands.size();
      for (size_t i = 0; alone && i < tail.size(); i++)
        alone = tail[i] == m.commands[m.commands.size() - tail.size() + i].command;
    }
    wrong += same && alone ? 0 : 1;
    const double minutes = seconds / 60.0;
    const double n = static_cast<double>(m.commands.size());
    const double kb_plain = n * kPlainBytes / 1024.0 / minutes;
    const double kb_chunks = static_cast<double>(m.chunk_bytes) / 1024.0 / minutes;
    const double kb_file = static_cast<double>(m.file.size()) / 1024.0 / minutes;
    int64_t shots = 0;
    for (const rp::TimedCommand& t : m.commands) shots += t.command.fired != 0 ? 1 : 0;
    const double weapons_share = 100.0 * static_cast<double>(m.chunk_bytes - m.bare_bytes) /
                                 static_cast<double>(m.chunk_bytes);
    table.rows.push_back(
        {std::to_string(players), std::to_string(m.commands.size()), same ? "yes" : "NO",
         alone ? "yes" : "NO", fmt(kb_plain, 0), fmt(kb_chunks, 0), fmt(kb_file, 0),
         fmt(static_cast<double>(m.file.size()) / n, 2), fmt(100.0 * kb_file / kb_plain, 0) + "%",
         std::to_string(shots), fmt(weapons_share, 1) + "%"});
    plain.x.push_back(players);
    plain.y.push_back(kb_plain);
    chunks.x.push_back(players);
    chunks.y.push_back(kb_chunks);
    filed.x.push_back(players);
    filed.y.push_back(kb_file);
    const std::string key = "players-" + std::to_string(players);
    lab.metric(key + ".commands", n, "count");
    lab.metric(key + ".file-bytes", static_cast<double>(m.file.size()), "bytes");
    lab.metric(key + ".bytes-per-command", static_cast<double>(m.file.size()) / n, "bytes");
    lab.metric(key + ".kb-per-minute", kb_file, "kB/min");
    lab.metric(key + ".shots", static_cast<double>(shots), "count");
    lab.metric(key + ".weapons-share", weapons_share, "%");
    if (shown.file.empty()) shown = std::move(m);
  }
  lab.table(table);
  sizes.traces = {plain, chunks, filed};
  lab.shot(
      {"size",
       sizes.frame.title,
       "The same commands three ways: as plain records, as the commands track's chunks "
       "(only what changed since the player's command before), and as they lie in the "
       "replay file, each second's block packed.",
       "the file's line far under the plain one and straight: the cost grows with the "
       "players, nothing else",
       {{"players", lab.arg("players")}, {"rate", lab.arg("rate")}, {"seed", lab.arg("seed")}}},
      gl::to_picture(gl::line_chart(sizes).plot));

  // ONE PLAYER'S HANDS, READ BACK FROM THE FILE: ten seconds, a row a button, the view below.
  {
    rp::CommandLayout layout;
    std::vector<rp::TimedCommand> got;
    std::string error;
    rp::stream_commands(shown.file, layout, got, error);
    const int span_ms = std::min(seconds, 10) * 1000;
    const int left = 96, w = 1000, row = 18, top = 30, plot_h = 110, gap = 16;
    const int rows = kButtonCount + 1;  // the buttons, then the shots
    const int h = top + rows * row + 3 * (plot_h + gap) + 26;
    gl::Picture pic = gl::create_picture(left + w + 20, h, {18, 20, 26});
    gl::draw_text(pic, 12, 8, "PLAYER 0'S HANDS, AS THE FILE HOLDS THEM", {230, 232, 240});
    const gl::Rgba dim{150, 155, 170}, lit{240, 190, 60}, line{80, 170, 230}, tilt{110, 200, 120},
        speed{230, 90, 70}, panel{30, 33, 42};
    for (int b = 0; b < kButtonCount; b++) {
      gl::fill_rect(pic, left, top + b * row + 2, w, row - 4, panel);
      gl::draw_text(pic, 12, top + b * row + 5, rp::button_name(layout, b), dim);
    }
    gl::fill_rect(pic, left, top + kButtonCount * row + 2, w, row - 4, panel);
    gl::draw_text(pic, 12, top + kButtonCount * row + 5, "shots", dim);
    // A colour a weapon, so a switch shows as the ticks' colour changing.
    const gl::Rgba shot_colour[9] = {dim,
                                     {200, 200, 200},
                                     {240, 120, 60},
                                     {240, 60, 60},
                                     {90, 200, 240},
                                     {60, 120, 240},
                                     {120, 220, 90},
                                     {250, 90, 200},
                                     {250, 240, 110}};
    const char* names[] = {"yaw", "pitch", "pointer"};
    const int y0 = top + rows * row + gap;
    for (int k = 0; k < 3; k++) {
      gl::fill_rect(pic, left, y0 + k * (plot_h + gap), w, plot_h, panel);
      gl::draw_text(pic, 12, y0 + k * (plot_h + gap) + (plot_h * 0.5) - 4.0, names[k], dim);
    }
    double px = -1, pyaw = 0, ppitch = 0, pspeed = 0;
    int64_t ran_ms = 0;
    for (const rp::TimedCommand& t : got) {
      const rp::PlayerCommand& c = t.command;
      if (c.player != 0 || ran_ms >= span_ms) continue;
      // Laid out by the commands' own lengths: a frame's commands share its chunk's time.
      const double x = left + static_cast<double>(ran_ms) * w / span_ms;
      ran_ms += c.msec;
      const double cw = std::max(1.0, static_cast<double>(c.msec) * w / span_ms);
      for (int b = 0; b < kButtonCount; b++)
        if ((c.buttons >> b) & 1U) gl::fill_rect(pic, x, top + b * row + 2, cw, row - 4, lit);
      if (c.fired != 0 && c.fired <= 8) {
        gl::fill_rect(pic, x, top + kButtonCount * row + 2, std::max(2.0, cw), row - 4,
                      shot_colour[c.fired]);
      }
      const double yaw = y0 + plot_h - static_cast<double>(c.view[1]) / 360.0 * plot_h;
      const double pitch =
          y0 + (plot_h + gap) + plot_h / 2.0 + static_cast<double>(c.view[0]) / 89.0 * plot_h / 2.0;
      const int counts = std::abs(c.mouse[0]) + std::abs(c.mouse[1]);
      const double sp = y0 + 2 * (plot_h + gap) + plot_h - std::min(counts, 72) / 72.0 * plot_h;
      if (px >= 0) {
        // A turn through north wraps the plot: no line across it.
        if (std::abs(yaw - pyaw) < plot_h / 2.0) gl::draw_line(pic, px, pyaw, x, yaw, line, 1.0);
        gl::draw_line(pic, px, ppitch, x, pitch, tilt, 1.0);
        gl::draw_line(pic, px, pspeed, x, sp, speed, 1.0);
      }
      px = x;
      pyaw = yaw;
      ppitch = pitch;
      pspeed = sp;
    }
    for (int s = 0; s <= span_ms / 1000; s++)
      gl::draw_text(pic, left + s * w * 1000.0 / span_ms - 3, h - 16, std::to_string(s), dim);
    gl::draw_text(pic, 12, h - 16, "seconds", dim);
    lab.shot({"hands",
              "ONE PLAYER'S HANDS OVER TEN SECONDS, READ BACK FROM THE RECORDING",
              "Every command of player 0 as the replay file's commands track gives it back: a "
              "row a button, lit while it is held; a row of shots, a tick a shot in its weapon's "
              "colour; the view's yaw (0 to 360 degrees) and pitch; "
              "and the pointer's counts a command.",
              "move keys held for stretches, jump as single ticks, fire in bursts with shots "
              "under them spaced by the weapon's refire; the yaw flat "
              "wherever the pointer's line sits on the floor",
              {{"rate", lab.arg("rate")}, {"seed", lab.arg("seed")}}},
             pic);
  }
  lab.metric("lineups-wrong", wrong, "count");
  if (wrong != 0)
    lab.fail("a line-up's commands did not come back from the file as they were played",
             "next: read the table's 'read back the same' and 'from a block alone' columns, then "
             "run make test T=replay_commands; skill: replay.");
}

const gl::LabSpec kSpec{
    "replay-commands",
    gl::LabKind::sim,
    "engine",
    "engine/replay (the commands track: every player's buttons, view and moves in a replay file)",
    "replay",
    "Do the commands every player ran (with the weapon in hand and the shots) come back from a "
    "recording bit for bit, from the start and from any block alone, and what does a minute of "
    "them cost by the number of players?",
    {
        {"players", "2,4,8,16,32", "the line-ups measured, comma-separated"},
        {"seconds", "60", "the match's length"},
        {"rate", "77", "commands a second each player runs"},
        {"frames", "20", "server frames a second (a chunk a frame)"},
        {"seed", "7", "the hands' stream"},
    },
    "--seconds=6 --players=2,8",
    run,
};
GE_LAB(kSpec);

}  // namespace
