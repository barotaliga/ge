// THE HIT MARK, drawn and heard the same in every game: four short strokes round the crosshair and
// a short tick when the server tells that the player's shot hurt someone (shooter/hit_marks.hpp:
// the settings and when). Ours, made in code: no game's pack holds one.
//
// - The count comes from the game: a match the window hosts counts its rules' reports
//   (`Listen::hits`), a server joined or a recording what its stream told (`DemoState::hits`).
// - A game that beeps on a hit itself (`ClientModule::beeps_on_hit`), or classic remix's
//   `cr_hitsound`, already sounds: the tick then stays away and the mark shows alone.
// - It stands where the crosshair stands: moved by crosshair_x and crosshair_y, and up with the
//   view while a classic status bar lies under it. Hidden with the rest by scr_draw2d 0.
//
// ge:summary The hit mark every game shares: four strokes round the crosshair and a short tick
// ge:keywords hit-marker hit-mark hit_mark draw_hit_mark cl_hit_markers hit-sound tick
// ge:skill shooter ui audio
// ge:test tests/shooters_edge_hit_mark_test.cpp
#pragma once

#include <cstdint>

#include "audio/synth.hpp"
#include "shooter/hit_marks.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

struct ClientModule;
struct RemixFiles;

class HitMark {
 public:
  // The blows told so far at `place` (HitWatch), at real time `now_s`: a new one starts the mark
  // and, with the sound asked for and the hit not `heard` already, plays the tick.
  void frame(const ge::shooter::HitMarkSettings& s, int64_t place, int64_t hits, bool heard,
             double now_s, ge::audio::Synth& synth);
  // The mark over a `w` by `h` screen round `hud`'s crosshair; `shown` false (scr_draw2d 0): none.
  void draw(ge::ui::DrawList& dl, const ge::shooter::HitMarkSettings& s, const hud::Hud& hud,
            bool shown, double now_s, int w, int h) const;
  int64_t ticks() const { return ticks_; }  // how many ticks it has played

 private:
  ge::shooter::HitWatch watch_;
  double at_ = -1e9;  // real time of the last blow, s
  int64_t ticks_ = 0;
};

// Whether a hit in this game already sounds: the game's own beep (`module`, null for Quake), or
// classic remix's `cr_hitsound`.
bool hit_heard(const RemixFiles& remix, const ClientModule* module);

// The four strokes round (`x`, `y`) at `alpha`, sized for a screen `h` px high.
void draw_hit_mark(ge::ui::DrawList& dl, float x, float y, int h, float alpha);

}  // namespace shooters_edge::client
