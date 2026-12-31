// Tests: a Return to Castle Wolfenstein character's fight in a level's frames
// (games/shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's character fight: start, shoot, chase
// ge:keywords rtcw cast battle battle-chase attack reload shot-noise campaign-frame
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "rtcw_campaign_crowd.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

namespace {

using namespace rtcw_crowd;

const std::vector<sv::RtcwSpawnPairs> kSentry = {
    {{"classname", "worldspawn"}},
    {{"classname", "ai_soldier"}, {"ainame", "hans"}, {"origin", "0 0 0"}, {"angle", "0"}},
    {{"classname", "info_player_start"}, {"origin", "400 0 0"}},
};

constexpr int32_t kAttackButton = 1;

// Whether it pressed its trigger in any of the next `ms`.
bool shoots(Crowd& w, int32_t ms) {
  bool pressed = false;
  for (const int32_t end = w.game.level_time + ms; w.game.level_time < end;) {
    w.run(50);
    pressed = pressed || (w.c.cast_commands[1].buttons & kAttackButton) != 0;
  }
  return pressed;
}

}  // namespace

TEST(stands_and_shoots_what_it_sees) {
  Crowd w(kSentry, "", {400, 0, 0});
  CHECK(w.c.casts[0].slot == 1);
  CHECK(shoots(w, 2000));
  CHECK(w.c.minds[1].state == gc::RtcwCastState::kCombat);
  CHECK_MSG(w.c.thinks[1].func == sv::RtcwCastFunc::kBattle,
            std::to_string(static_cast<int>(w.c.thinks[1].func)));
  CHECK(w.c.moods[1].enemy == 0 && w.c.moods[1].attack_count > 0);
  CHECK(w.c.cast_commands[1].weapon == w.c.arms[1].weapon && w.c.arms[1].weapon != 0);
  // it turns after the player
  w.place(0, {0, 400, 0});
  w.run(1500);
  CHECK_MSG(w.c.drives[1].view.y > 80 && w.c.drives[1].view.y < 100,
            std::to_string(w.c.drives[1].view.y));
  // an empty clip is refilled rather than fired
  const int32_t weapon = w.game.clients[1].weapon = w.c.arms[1].weapon;
  w.game.clients[1].ammo_clip[gc::rtcw_sp_clip_slot(weapon)] = 0;
  w.run(50);
  CHECK(w.c.fights[1].reloads && !w.c.fights[1].attacks);
  // the player dead, it lets go and its rest is a quieter one
  w.game.clients[0].stats[gc::kRtcwStatHealth] = 0;
  w.run(200);
  CHECK(w.c.moods[1].enemy == -1 && w.c.thinks[1].func == sv::RtcwCastFunc::kIdle);
  CHECK(!shoots(w, 300));
}

// Out of its weapon's reach it goes after the player.
TEST(goes_after_what_it_cannot_hit) {
  Crowd w(kSentry, "", {400, 0, 0});
  w.run(1000);
  CHECK(w.c.thinks[1].func == sv::RtcwCastFunc::kBattle);
  w.place(0, {3500, 0, 0});
  w.run(100);
  CHECK(w.c.thinks[1].func == sv::RtcwCastFunc::kBattleChase);
  w.place(0, {400, 0, 0});  // back in reach it stands and fights again
  w.run(200);
  CHECK(w.c.thinks[1].func == sv::RtcwCastFunc::kBattle);
}

TEST(a_shot_is_noted_and_heard) {
  Crowd w(kSentry, "", {-1200, 0, 0});  // behind it, unseen
  CHECK(w.c.minds[1].state < gc::RtcwCastState::kCombat);
  sv::rtcw_campaign_fired(w.game, w.c, 0, gc::kRtcwWeaponLuger);
  CHECK(w.c.moods[1].heard_at == 0);  // a pistol carries 700
  sv::rtcw_campaign_fired(w.game, w.c, 0, gc::kRtcwWeaponMauser);
  CHECK(w.c.moods[1].heard_at > w.game.level_time);
  CHECK(w.c.arms[0].fired_at[gc::kRtcwWeaponMauser] == w.game.level_time);
  CHECK(w.c.arms[0].last_fired_at == w.game.level_time);
}
