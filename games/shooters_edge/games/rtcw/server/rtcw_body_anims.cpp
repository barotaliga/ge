// The bodies' animations on the server (rtcw_body_anims.hpp).
//
// ge:summary Return to Castle Wolfenstein's figures read and their animations played on clients
// ge:keywords rtcw body-anims wolfanim figure condition animation-event move-hook
// ge:skill shooter morph
// ge:test tests/rtcw_body_anims_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_body_anims.hpp"

#include <algorithm>
#include <bit>
#include <utility>

namespace shooters_edge::server {

namespace {

bool a_body(int32_t slot) { return slot >= 0 && slot < kRtcwAnimBodies; }

// What the body in `slot` wears when it reads, null.
const RtcwFigureAnims* worn_by(const RtcwBodyAnims& anims, int32_t slot) {
  const RtcwFigureAnims* f = a_body(slot) ? anims.worn[static_cast<size_t>(slot)].get() : nullptr;
  return f != nullptr && f->reads ? f : nullptr;
}

std::string lowered(std::string_view name) {
  std::string s(name);
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

std::shared_ptr<const RtcwFigureAnims> read_figure(RtcwBodyAnims& anims, std::string name) {
  auto f = std::make_shared<RtcwFigureAnims>();
  f->name = std::move(name);
  const std::string stem = "models/players/" + f->name + "/wolfanim";
  const auto text_of = [&](const std::string& path, std::string& text) {
    if (anims.files.read != nullptr && anims.files.read(anims.files.ctx, path, text)) return true;
    anims.faults.push_back(path + " is not in the game's files: bodies that wear " + f->name +
                           " play no animation");
    return false;
  };
  std::string table, script, why;
  if (!text_of(stem + ".cfg", table) || !text_of(stem + ".script", script)) return f;
  if (!gc::read_rtcw_anim_table(table, anims.release, &f->table, &why))
    anims.faults.push_back(stem + ".cfg: " + why);
  else if (!gc::read_rtcw_anim_script(script, anims.release, f->table, &f->script, &why))
    anims.faults.push_back(stem + ".script: " + why);
  else
    f->reads = true;
  return f;
}

// A client's state as the player of clips takes it, written back when it goes.
class Body {
 public:
  explicit Body(gc::RtcwPlayerState& ps) : ps_(ps) {
    body_.legs = static_cast<uint16_t>(ps.legs_anim);
    body_.torso = static_cast<uint16_t>(ps.torso_anim);
    body_.legs_ms = ps.legs_timer;
    body_.torso_ms = ps.torso_timer;
    body_.dead = (ps.entity_flags & gc::kRtcwFlagDead) != 0;
  }
  ~Body() {
    ps_.legs_anim = body_.legs;
    ps_.torso_anim = body_.torso;
    ps_.legs_timer = body_.legs_ms;
    ps_.torso_timer = body_.torso_ms;
  }
  Body(const Body&) = delete;
  Body& operator=(const Body&) = delete;
  gc::RtcwAnimBody* get() { return &body_; }

 private:
  gc::RtcwPlayerState& ps_;
  gc::RtcwAnimBody body_;
};

uint32_t draw(RtcwBodyAnims& anims) {
  constexpr int32_t kMost = 0x7fff;
  return static_cast<uint32_t>(ge::core::int_in(anims.rng, 0, kMost));
}

int32_t played(RtcwBodyAnims& anims, int32_t slot, const gc::RtcwAnimPlayed& p) {
  if (p.command != nullptr && !p.command->sound.empty() && !anims.hushed[static_cast<size_t>(slot)])
    anims.sounds.push_back({slot, p.command->sound});
  return p.ms;
}

int32_t moves_as(RtcwBodyAnims& anims, gc::RtcwPlayerState& ps, int32_t movetype) {
  const RtcwFigureAnims* f = worn_by(anims, ps.client);
  if (f == nullptr) return -1;
  Body body(ps);
  return gc::rtcw_play_move(f->script, f->table, ps.client, ps.ai_state, movetype, true,
                            &anims.now[static_cast<size_t>(ps.client)], body.get());
}

}  // namespace

std::string_view rtcw_skin_figure(std::string_view skin) { return skin.substr(0, skin.find('/')); }

bool rtcw_anims_wear(RtcwBodyAnims& anims, int32_t slot, std::string_view figure) {
  if (!a_body(slot)) return false;
  const auto at = static_cast<size_t>(slot);
  anims.now[at] = {};
  anims.worn[at] = nullptr;
  if (figure.empty()) return false;
  std::string name = lowered(figure);
  for (const auto& f : anims.figures)
    if (f->name == name) anims.worn[at] = f;
  if (anims.worn[at] == nullptr)
    anims.worn[at] = anims.figures.emplace_back(read_figure(anims, std::move(name)));
  return anims.worn[at]->reads;
}

bool rtcw_anims_reads(const RtcwBodyAnims& anims, int32_t slot) {
  return worn_by(anims, slot) != nullptr;
}

bool rtcw_anims_knows(const RtcwBodyAnims& anims, int32_t slot, int32_t event) {
  const RtcwFigureAnims* f = worn_by(anims, slot);
  return f != nullptr && !f->script.events[static_cast<size_t>(event)].empty();
}

void rtcw_anims_tell(RtcwBodyAnims& anims, int32_t slot, int32_t cond, int32_t value) {
  constexpr int32_t kWord = 32;
  if (!a_body(slot)) return;
  auto& held = anims.now[static_cast<size_t>(slot)].value[static_cast<size_t>(cond)];
  held = {};
  if (!gc::rtcw_cond_is_bits(cond))
    held[0] = static_cast<uint32_t>(value);
  else if (value >= 0 && value < 2 * kWord)
    held[static_cast<size_t>(value / kWord)] = 1U << (value % kWord);
}

void rtcw_anims_forget(RtcwBodyAnims& anims, int32_t slot, int32_t cond) {
  if (a_body(slot)) anims.now[static_cast<size_t>(slot)].value[static_cast<size_t>(cond)] = {};
}

int32_t rtcw_anims_movetype(const RtcwBodyAnims& anims, const gc::RtcwPlayerState& ps) {
  if (anims.release == gc::RtcwRelease::kMulti)
    return (ps.move_flags & gc::kRtcwFlagDucked) != 0 ? 1 : 0;
  const auto& bits = anims.now[static_cast<size_t>(ps.client)].value[gc::kRtcwCondMovetype];
  return bits[0] == 0 ? 0 : std::countr_zero(bits[0]);
}

int32_t rtcw_anims_event(RtcwBodyAnims& anims, gc::RtcwPlayerState& ps, int32_t event,
                         bool keep_going, bool force) {
  const RtcwFigureAnims* f = worn_by(anims, ps.client);
  if (f == nullptr) return -1;
  Body body(ps);
  return played(anims, ps.client,
                gc::rtcw_play_event(f->script, f->table, event, draw(anims), keep_going, force,
                                    anims.now[static_cast<size_t>(ps.client)], body.get()));
}

int32_t rtcw_anims_turn(RtcwBodyAnims& anims, gc::RtcwPlayerState& ps, int32_t from, int32_t to) {
  const RtcwFigureAnims* f = worn_by(anims, ps.client);
  if (f == nullptr) return -1;
  Body body(ps);
  return played(anims, ps.client,
                gc::rtcw_play_state_change(f->script, f->table, from, to, draw(anims),
                                           anims.now[static_cast<size_t>(ps.client)], body.get()));
}

bool rtcw_anims_clip(RtcwBodyAnims& anims, gc::RtcwPlayerState& ps, std::string_view clip,
                     int8_t part, int32_t& ms) {
  const RtcwFigureAnims* f = worn_by(anims, ps.client);
  const int at = f == nullptr ? -1 : gc::rtcw_clip_index(f->table, clip);
  if (at < 0) return false;
  Body body(ps);
  ms = gc::rtcw_play_clip(f->table, anims.release, at, part, 0, true, false, true, body.get());
  return true;
}

int32_t rtcw_anims_clip_past(const RtcwBodyAnims& anims, const gc::RtcwPlayerState& ps,
                             std::string_view clip) {
  const RtcwFigureAnims* f = worn_by(anims, ps.client);
  const int at = f == nullptr ? -1 : gc::rtcw_clip_index(f->table, clip);
  const int32_t on = ps.torso_anim & (gc::kRtcwAnimToggle - 1);
  return at < 0 || on < at ? -1 : on - at;
}

gc::RtcwBodyAnim rtcw_anims_for_move(RtcwBodyAnims& anims) {
  gc::RtcwBodyAnim hook;
  hook.ctx = &anims;
  hook.event = [](void* ctx, gc::RtcwPlayerState& ps, int32_t event, bool keep_going, bool force) {
    rtcw_anims_event(*static_cast<RtcwBodyAnims*>(ctx), ps, event, keep_going, force);
  };
  hook.condition = [](void* ctx, int32_t client, int32_t condition, int32_t value) {
    rtcw_anims_tell(*static_cast<RtcwBodyAnims*>(ctx), client, condition, value);
  };
  hook.move = [](void* ctx, gc::RtcwPlayerState& ps, int32_t movetype) {
    return moves_as(*static_cast<RtcwBodyAnims*>(ctx), ps, movetype);
  };
  return hook;
}

}  // namespace shooters_edge::server
