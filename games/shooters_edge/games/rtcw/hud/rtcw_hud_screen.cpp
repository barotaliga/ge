// What Return to Castle Wolfenstein draws round its HUD's items: rtcw_hud.hpp.
//
// ge:summary Return to Castle Wolfenstein's crosshair, scopes, messages and full-screen flashes
// ge:keywords rtcw hud rtcw_hud_under rtcw_hud_over rtcw_hud_watch crosshair scope binoculars
// ge:keywords reticle centre-print objective pickup dynamite-timer fire lightning fade
// ge:skill ui shooter
// ge:test tests/rtcw_hud_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <span>

#include "core/libm/libm.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_board.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_parts.hpp"

namespace shooters_edge::hud {

namespace gc = ge::classic;

namespace {

using gc::RtcwHint;

constexpr RtcwRect kField{0, 0, 640, 480};
constexpr RtcwRect kPastField{-10, -10, 650, 490};
constexpr int32_t kFadeMs = 200;
constexpr int32_t kHintGoneMs = 500;  // an exit not looked at for this long is a new one
constexpr int32_t kZoomFlashMs = 300;
constexpr int32_t kTakenMs = 3000, kObjectiveMs = 5000;
constexpr int32_t kHurtMs = 500;
constexpr int32_t kFireMs = 1000, kShockMs = 150;
constexpr int kLineLetters = 40;  // a message's line is cut there

// A scope's board is a quarter picture mirrored over the middle square, black at both sides, with
// strokes laid over it. A stroke is told from the field's middle: how far off it lies (down for a
// flat one, right for an upright one), where it runs from and to, and how thick it is.
struct Stroke {
  bool upright = false;
  float off = 0, from = 0, to = 0, thick = 1;
};
constexpr bool kFlat = false, kUpright = true;
constexpr std::array kSniperStrokes = std::to_array<Stroke>({
    {kFlat, -1, -236, -59, 2},
    {kFlat, -1, 60, 237, 2},
    {kUpright, 0, 2, 60, 1},
    {kUpright, -1, 60, 238, 2},
});
constexpr std::array kFgStrokes = std::to_array<Stroke>({
    {kFlat, -1, -236, -86, 3},
    {kFlat, 0, -86, 87, 1},
    {kFlat, -1, 87, 237, 3},
    {kUpright, -1, -238, -87, 3},
    {kUpright, 0, -87, 88, 1},
    {kUpright, -1, 87, 238, 3},
});
constexpr std::array kBinocularStrokes = std::to_array<Stroke>({
    {kFlat, -1, -174, 174, 1},
    {kUpright, -132, -6, 7, 1},
    {kUpright, -86, -14, 15, 1},
    {kUpright, -46, -6, 7, 1},
    {kUpright, 0, -27, 28, 1},
    {kUpright, 40, -6, 7, 1},
    {kUpright, 86, -14, 15, 1},
    {kUpright, 132, -6, 7, 1},
});
// The mounted gun's own sight.
constexpr std::array kGunStrokes = std::to_array<Stroke>({
    {kFlat, 0, -15, 15, 2},
    {kFlat, 16, -6, 6, 2},
    {kUpright, -1, 2, 34, 2},
});
// The night scope's: a cross, three rungs above and below its middle, a post at each side.
constexpr float kNightRed = 0.7F, kNightGreen = 0.8F;
constexpr float kNightReach = 180, kNightStep = 40, kNightPost = 80;

void put_stroke(RtcwHudOps& out, const Stroke& s, const RtcwTint& tint) {
  const float x = kField.w / 2, y = kField.h / 2, length = s.to - s.from;
  put_fill(out,
           s.upright ? RtcwRect{x + s.off, y + s.from, s.thick, length}
                     : RtcwRect{x + s.from, y + s.off, length, s.thick},
           tint);
}
void put_strokes(RtcwHudOps& out, std::span<const Stroke> strokes, const RtcwTint& tint) {
  for (const Stroke& s : strokes) put_stroke(out, s, tint);
}
void put_night_strokes(RtcwHudOps& out) {
  for (const bool way : {kFlat, kUpright}) {
    put_stroke(out, {way, -1, -kNightReach, kNightReach, 1}, kRtcwBlack);
  }
  for (const float side : {-1.0F, 1.0F}) {
    for (int rung = 1; rung <= 3; ++rung) {
      const float half = rung == 2 ? kNightStep / 2 : kNightStep / 4;
      put_stroke(out, {kFlat, side * kNightStep * float(rung), -half, half, 1}, kRtcwBlack);
    }
    put_stroke(out, {kUpright, side * kNightPost, -kNightStep / 2, kNightStep / 2, 1}, kRtcwBlack);
  }
}

void put_lines(RtcwHudOps& out, std::span<const RtcwRect> lines, const RtcwTint& tint) {
  for (const RtcwRect& r : lines) put_fill(out, r, tint);
}

// `name` drawn as the upper left quarter of `whole`, and mirrored into the other three.
void put_quarters(RtcwHudOps& out, const RtcwRect& whole, std::string_view name) {
  const float w = whole.w / 2, h = whole.h / 2;
  for (const bool low : {false, true}) {
    for (const bool right : {false, true}) {
      const RtcwRect at{whole.x + (right ? w : 0), whole.y + (low ? h : 0), w, h};
      put_picture(out, at, name);
      out.back().flip_x = right;
      out.back().flip_y = low;
    }
  }
}

// The crosshair by how much more harm the player can take.
RtcwTint health_tint(const gc::RtcwPlayerState& ps, float alpha) {
  const int32_t health = ps.stats[gc::kRtcwStatHealth];
  if (health <= 0) return {0, 0, 0, alpha};
  // Armour counts for as much as it would save of the blows this health can take.
  constexpr double kSaved = 0.66;
  const auto useful = int32_t(health * kSaved / (1.0 - kSaved));
  const int32_t all = health + std::min(ps.stats[gc::kRtcwStatArmor], useful);
  RtcwTint t{1, 1, 1, alpha};
  if (all < 100) t.b = all < 66 ? 0 : float(all - 66) / 33;
  if (all <= 60) t.g = all < 30 ? 0 : float(all - 30) / 30;
  return t;
}

bool at_exit(int32_t hint) {
  return hint >= int32_t(RtcwHint::kExit) && hint <= int32_t(RtcwHint::kNoExitFar);
}

void draw_binoculars(RtcwHudOps& out) {
  put_quarters(out, kField, "gfx/misc/binocsimple_quarter");
  put_strokes(out, kBinocularStrokes, kRtcwBlack);
}

// The board of the scope `weapon` is; false when it has none.
bool draw_scope(const RtcwHudInput& in, int32_t weapon, RtcwHudOps& out) {
  const bool night = weapon == gc::kRtcwWeaponSnooperscope;
  const bool sniper = weapon == gc::kRtcwWeaponSniperrifle;
  if (!night && !sniper && weapon != gc::kRtcwWeaponFg42scope) return false;
  const float side = (kField.w - kField.h) / 2;
  const RtcwRect square{side, 0, kField.h, kField.h};
  put_fill(out, {0, 0, side, kField.h}, kRtcwBlack);
  put_fill(out, {side + square.w, 0, side, kField.h}, kRtcwBlack);
  if (night) {
    const float lit = std::clamp(in.on.night_sight, 0.0F, 1.0F);
    put_picture(out, square, "gfx/misc/snoopersimple",
                {kNightRed * lit, kNightGreen * lit, kNightRed * lit, 0});
    put_night_strokes(out);
    return true;
  }
  put_quarters(out, square, "gfx/misc/reticlesimple_quarter");
  put_strokes(out, sniper ? std::span<const Stroke>(kSniperStrokes) : kFgStrokes, kRtcwBlack);
  return true;
}

void draw_crosshair(const RtcwHudInput& in, RtcwHudOps& out) {
  const gc::RtcwPlayerState& ps = *in.player;
  const int32_t weapon = in.memory->chosen;
  if (in.outside) return;
  if ((ps.entity_flags & gc::kRtcwFlagMountedGun) != 0) {
    put_strokes(out, kGunStrokes, {0, 0, 0, 0.6F});
    return;
  }
  if (draw_scope(in, weapon, out)) return;
  if (in.memory->binoculars) {
    draw_binoculars(out);
    return;
  }
  if (weapon == gc::kRtcwWeaponNone || weapon == gc::kRtcwWeaponGarand) return;
  if (at_exit(ps.cursor_hint)) return;
  const RtcwTint tint = in.on.crosshair_health ? health_tint(ps, in.on.crosshair_alpha)
                                               : RtcwTint{1, 1, 1, in.on.crosshair_alpha};
  const bool ally = ps.cursor_hint == int32_t(RtcwHint::kFriend);
  const bool leaning = ps.lean != 0;
  if (weapon == gc::kRtcwWeaponKnife && !ally) {  // a dot, whatever mark is picked
    if (!leaning) put_fill(out, {319, 239, 2, 2}, tint);
    return;
  }
  // A rifle whose scope the player has is aimed through it.
  const bool has_scope =
      (uint32_t(ps.weapons[0]) >> uint32_t(gc::kRtcwWeaponSniperrifle) & 1U) != 0;
  if (weapon == gc::kRtcwWeaponMauser && has_scope) return;
  if (in.on.crosshair == 0 || leaning || in.paused) return;
  if (!ally && rtcw_put_other_mark(in, tint, out)) return;  // the sign for a friend is no mark
  // It opens to three times its size as the aim strays.
  const float size = in.on.crosshair_size * (1 + float(ps.aim_spread) / 255 * 2);
  const RtcwRect at{in.on.crosshair_x + (kField.w - size) / 2,
                    in.on.crosshair_y + (kField.h - size) / 2, size, size};
  std::string name = "gfx/2d/friendlycross";
  if (!ally) name = std::string("gfx/2d/crosshair") + char('a' + std::abs(in.on.crosshair) % 10);
  put_picture(out, at, name, in.on.crosshair_health ? tint : kRtcwWhite);
  out.back().square = true;
}

void draw_zoom_flash(const RtcwHudInput& in, RtcwHudOps& out) {
  const RtcwHudMemory& m = *in.memory;
  if (m.zoom_since == 0 || (in.player->entity_flags & gc::kRtcwFlagMountedGun) != 0) return;
  const int32_t length = m.zoom_ms > 0 ? m.zoom_ms : kZoomFlashMs;
  const int32_t gone = in.time - m.zoom_since;
  if (gone < 0 || gone >= length) return;
  const float solid = 1 - float(gone) / float(length);
  const bool night = m.chosen == gc::kRtcwWeaponSnooperscope;
  put_fill(out, kPastField, night ? RtcwTint{0.7F, 0.6F, 0.7F, solid} : RtcwTint{0, 0, 0, solid});
}

// The dynamite in hand: five seconds a second of the fuse held, going red and back each time.
void draw_fuse(const RtcwHudInput& in, RtcwHudOps& out) {
  const int32_t left = in.player->grenade_time_left;
  if (in.player->weapon != gc::kRtcwWeaponDynamite || left <= 0) return;
  const float pale = 1 - float(left % 1000) * 0.001F;
  const float solid = left < 300 ? float(left) / 300 : 1;
  const std::string line = "Timer: " + std::to_string((left * 5 / 5000 + 1) * 5);
  const float w = float(line.size()) * kRtcwBigLetter;
  put_letters(out, {320 - w / 2, 170, kRtcwBigLetter, kRtcwBigLetter}, line,
              {1, pale, pale, solid * in.on.alpha});
}

void draw_taken(const RtcwHudInput& in, RtcwHudOps& out) {
  const RtcwHudMemory& m = *in.memory;
  if (m.taken.empty() || rtcw_hud_fresh(in.time, m.taken_since, kTakenMs) <= 0) return;
  // It goes at once when its time is up: the letters do not fade.
  put_letters(out, {64, 398, 10, 10}, m.taken, kRtcwWhite);
}

// `text` as its lines: at a line's end, or at the two characters a script writes for one; a line
// past forty letters is cut.
std::vector<std::string> lines_of(std::string_view text, bool written_ends) {
  std::vector<std::string> lines(1);
  for (size_t i = 0; i < text.size(); ++i) {
    const bool written = written_ends && text[i] == '\\';
    if (written || text[i] == '\n') {
      lines.emplace_back();
      if (written) ++i;
    } else if (lines.back().size() < size_t(kLineLetters)) {
      lines.back() += text[i];
    }
  }
  return lines;
}

void draw_centre(const RtcwHudInput& in, RtcwHudOps& out) {
  const RtcwHudMemory& m = *in.memory;
  const float fresh = rtcw_hud_fresh(in.time, m.centre_since, int32_t(1000 * in.on.centre_seconds));
  if (fresh <= 0) return;
  const std::vector<std::string> lines = lines_of(m.centre, true);
  float y = m.centre_y - float(lines.size()) * kRtcwBigLetter / 2;
  for (const std::string& line : lines) {
    const float w = m.centre_cell * float(shown_letters(line));
    put_letters(out, {(kField.w - w) / 2, y, m.centre_cell, m.centre_cell * 1.5F}, line,
                {1, 1, 1, fresh});
    y += m.centre_cell * 2;
  }
}

void draw_objective(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr float kLeft = 10, kTop = 65;
  const RtcwHudMemory& m = *in.memory;
  const float fresh = rtcw_hud_fresh(in.time, m.objective_since, kObjectiveMs);
  if (fresh <= 0) return;
  const std::vector<std::string> lines = lines_of(m.objective, false);
  const float top = kTop - float(lines.size()) * kRtcwBigLetter / 2;
  const float step = m.objective_cell * 1.5F;
  int most = 0;
  for (const std::string& line : lines) most = std::max(most, shown_letters(line));
  const RtcwRect box{kLeft - 2, top - 2, float(most) * m.objective_cell + 4,
                     step * float(lines.size() - 1) + 6};
  put_fill(out, box, {0.2F, 0.2F, 0.2F, fresh});
  const RtcwTint edge{0, 0, 0, fresh * in.on.alpha};
  put_lines(
      out,
      std::array{RtcwRect{box.x, box.y, box.w, 1}, RtcwRect{box.x, box.y + box.h - 1, box.w, 1},
                 RtcwRect{box.x, box.y, 1, box.h}, RtcwRect{box.x + box.w - 1, box.y, 1, box.h}},
      edge);
  float y = top;
  for (const std::string& line : lines) {
    put_letters(out, {kLeft, y, m.objective_cell, step}, line, {1, 1, 1, fresh});
    y += step;
  }
}

void draw_fire(const RtcwHudInput& in, RtcwHudOps& out) {
  const int32_t since = in.player->fire_start;
  if (since == 0 || in.outside || in.camera) return;
  float solid = std::min(1 - float(in.time - since) / float(kFireMs), 1.0F);
  if (solid <= 0) return;
  // It comes up over a second from the last moment without it.
  const float up = float(in.time - in.memory->unburnt_since) / float(kFireMs);
  if (up >= 0 && up < 1) solid = up;
  const auto flicker = float(0.5 + 0.5 * ge::core::libm::sin(double(in.time / 10 % 1000) / 1000.0));
  solid = std::min(solid, flicker);
  const int32_t picture = in.time / 50 % 16 + 1;
  put_picture(out, kPastField, "viewFlashFire" + std::to_string(picture),
              {solid, solid, solid, solid});
}

// Everything that covers the view and the HUD both.
void draw_cover(const RtcwHudInput& in, RtcwHudOps& out) {
  const RtcwHudMemory& m = *in.memory;
  const int32_t shocked = in.time - m.shocked_since;
  if (m.shocked_since != 0 && shocked >= 0 && shocked < kShockMs && !in.outside) {
    const bool other = in.time / 50 % (2 + in.time % 2) == 0;
    put_picture(out, kPastField, other ? "viewTeslaAltDamageEffect" : "viewTeslaDamageEffect");
  }
  draw_fire(in, out);
  if (m.hurt_until > in.time) {
    const float red = std::abs(m.hurt_pitch * (float(m.hurt_until - in.time) / float(kHurtMs)));
    put_fill(out, kPastField, {0.2F, 0, 0, 0.7F * std::min(red, 5.0F) / 5});
  }
  const float blind = rtcw_hud_dark(m, in.time);
  if (blind > 0) put_fill(out, kField, {0, 0, 0, blind});
  const float dark = rtcw_hud_fade(m, in.time);
  if (dark > 0) put_fill(out, kField, {0, 0, 0, dark});
}

}  // namespace

bool rtcw_put_lent_mark(const RtcwHudInput& in, const RtcwTint& tint, RtcwHudOps& out) {
  if (in.mark == nullptr) return false;
  const float share = in.on.crosshair_size / RtcwHudSwitches{}.crosshair_size;
  const float w = in.mark->w * share, h = in.mark->h * share;
  put_picture(
      out, {in.on.crosshair_x + (kField.w - w) / 2, in.on.crosshair_y + (kField.h - h) / 2, w, h},
      in.mark->name, tint);
  out.back().square = true;
  return true;
}

bool rtcw_put_other_mark(const RtcwHudInput& in, const RtcwTint& tint, RtcwHudOps& out) {
  if (!in.on.crosshair_styled) return rtcw_put_lent_mark(in, tint, out);
  const float size = in.on.crosshair_size;
  put_picture(out,
              {in.on.crosshair_x + (kField.w - size) / 2, in.on.crosshair_y + (kField.h - size) / 2,
               size, size},
              kRtcwStyledMark, tint);
  out.back().square = true;
  return true;
}

RtcwTint rtcw_crosshair_health(const gc::RtcwPlayerState& ps, float alpha) {
  return health_tint(ps, alpha);
}
bool rtcw_put_scope(const RtcwHudInput& in, int32_t weapon, RtcwHudOps& out) {
  return draw_scope(in, weapon, out);
}
void rtcw_put_binoculars(RtcwHudOps& out) { draw_binoculars(out); }
void rtcw_put_gun_sight(RtcwHudOps& out) { put_strokes(out, kGunStrokes, {0, 0, 0, 0.6F}); }
void rtcw_put_zoom_flash(const RtcwHudInput& in, RtcwHudOps& out) { draw_zoom_flash(in, out); }
void rtcw_put_cover(const RtcwHudInput& in, RtcwHudOps& out) { draw_cover(in, out); }

float rtcw_hud_fresh(int32_t time, int32_t since, int32_t shown) {
  const int32_t left = since + shown - time;
  if (since == 0 || left <= 0) return 0;
  return std::min(float(left) / float(kFadeMs), 1.0F);
}

float rtcw_hud_fade(const RtcwHudMemory& m, int32_t time) {
  const int32_t gone = time - m.fade_since;
  if (m.fade_ms <= 0 || gone >= m.fade_ms) return m.fade_to;
  const float moved = float(std::max(gone, 0)) / float(m.fade_ms);
  return m.fade_to > m.fade_from ? std::min(m.fade_from + moved, m.fade_to)
                                 : std::max(m.fade_from - moved, m.fade_to);
}

float rtcw_hud_dark(const RtcwHudMemory& m, int32_t time) {
  constexpr int32_t kAfterMs = 50, kInMs = 50, kFullMs = 400, kOutMs = 2000;
  const int32_t since = time - m.dark_since;
  if (m.dark_since == 0 || since < 0) return 0;
  const int32_t in = since - kAfterMs;
  if (in < kInMs) return std::max(m.dark_from, float(std::max(in, 0)) / float(kInMs));
  const int32_t out = in - kInMs - kFullMs;
  return std::clamp(1 - float(out) / float(kOutMs), 0.0F, 1.0F);
}

void rtcw_hud_watch(const gc::RtcwPlayerState& ps, int32_t time, RtcwHudMemory& m) {
  if (ps.cursor_hint != int32_t(RtcwHint::kNone)) {
    const bool still = at_exit(int32_t(m.hint)) && time - m.hint_since < kHintGoneMs;
    if (!still) m.exit_since = time;
    m.hint = RtcwHint(ps.cursor_hint);
    m.hint_since = time;
    m.hint_value = ps.cursor_hint_value;
  }
  // A scope's flash waits for the player to leave the gun he stands at.
  if ((ps.entity_flags & gc::kRtcwFlagMountedGun) != 0) m.zoom_since = time;
  if (ps.fire_start == 0 || time - ps.fire_start >= kFireMs) m.unburnt_since = time;
}

void rtcw_hud_under(const RtcwHudInput& in, RtcwHudOps& out) {
  if (in.player == nullptr || in.memory == nullptr || in.camera || !in.on.draw_2d) return;
  draw_zoom_flash(in, out);
  if (in.player->stats[gc::kRtcwStatHealth] > 0) draw_crosshair(in, out);
}

void rtcw_hud_over(const RtcwHudInput& in, RtcwHudOps& out) {
  if (in.player == nullptr || in.memory == nullptr) return;
  if (!in.camera) {
    if (!in.on.draw_2d) return;
    if (in.player->stats[gc::kRtcwStatHealth] > 0) {
      draw_fuse(in, out);
      rtcw_hud_bars(in, out);
      if (!rtcw_hud_choosing_held(in)) draw_taken(in, out);
    }
    rtcw_hud_corner(in, 0, out);
    draw_centre(in, out);
    draw_objective(in, out);
  }
  draw_cover(in, out);
}

}  // namespace shooters_edge::hud
