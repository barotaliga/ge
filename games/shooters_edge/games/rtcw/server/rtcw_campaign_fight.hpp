// A SINGLE PLAYER CHARACTER'S FIGHT, as the campaign step runs it over the game's state: how it
// takes up a fight, stands and shoots, and goes after an enemy it cannot hit.
//
// - **Taking it up** (`rtcw_campaign_battle_start`): a keen croucher that could hit crouched may
//   fight crouched. Facing its enemy it may choose a monster's attack; one it cannot hit with
//   sends it after the enemy, and one the game has no move for yet is put away and another
//   weapon chosen. A character left with nothing but a monster's attack does not start.
// - **Standing** (`rtcw_campaign_battle`): it goes into combat, moves off when asked aside or when
//   its enemy's last place is within 100, reloads an empty clip, and else shoots. Holding a weapon
//   for near work past its reach, or unable to hit while its weapon is ready and its script lets
//   it move, it goes after the enemy.
// - **Going after** (`rtcw_campaign_battle_chase`): it stands and fights again as soon as it can
//   hit; one that presses on shoots on its way. It turns to another enemy it can hit. It runs
//   straight when it can (rtcw_campaign_way.hpp), else over its bot map to where it last saw the
//   enemy, starting at half its pace, crouched if it crouches at all. About to come into the
//   enemy's sight it rises and aims. Where the enemy was and is no longer it hunts it, or, hunted
//   within 5 seconds already, or with no way there, it waits in ambush.
// - **Giving way** (rtcw_campaign_cover.hpp): afraid, hurt, out of rounds or with its weapon busy,
//   it takes cover, whether it stands or chases. Unable to hit, a sly one hides at times rather
//   than chase, and a timid one always when it can.
// - **Shooting** (`rtcw_campaign_attack`): a rifle, a sniper's weapon or a rocket is not fired on
//   the move; held in its place by its script and unable to hit, it ducks unless standing helps.
// - **Between fights** (`rtcw_campaign_idle_reload`): a clip under three quarters is refilled.
// - **A shot** (`rtcw_campaign_fired`, called by the game): noted against its weapon's wait, and
//   heard by the level's characters as far as that weapon carries.
//
// - **Rolls** out of its enemy's aim: rtcw_campaign_roll.hpp.
//
// - **The monsters' own attacks**: rtcw_campaign_blows.hpp.
//
// ge:summary Return to Castle Wolfenstein's character fight over the game: start, stand, chase
// ge:keywords rtcw cast battle battle-start battle-chase attack reload weapon-choice trigger
// ge:keywords stop-and-attack pursue campaign-frame shot-noise
// ge:skill shooter
// ge:test tests/rtcw_campaign_fight_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// Takes up the fight with its enemy: false when it has none or nothing to fight with.
bool rtcw_campaign_battle_start(const RtcwThinker& t);
// Fights the enemy it holds, else goes idle.
void rtcw_campaign_fight_or_idle(const RtcwThinker& t);
// Its frame standing and shooting, and going after its enemy.
void rtcw_campaign_battle(const RtcwThinker& t);
void rtcw_campaign_battle_chase(const RtcwThinker& t);

// Shoots at its enemy if it can now, whatever it does.
void rtcw_campaign_attack(const RtcwThinker& t);
void rtcw_campaign_idle_reload(const RtcwThinker& t);
// Looks where a shot at its enemy should go: false when it may not aim.
bool rtcw_campaign_aim(const RtcwThinker& t);
// Whether its weapon would hit the client in `enemy` from where it stands (asked once a frame).
bool rtcw_campaign_can_hit(const RtcwThinker& t, int32_t enemy);
// Whether the mounted gun it holds would hit the client in `enemy`; `through`: or would but for
// what stands between, nobody of its own side.
bool rtcw_campaign_gun_hits(const RtcwThinker& t, const RtcwGunPost& gun, int32_t enemy,
                            bool through);
// The first other enemy its look found that its weapon would hit, -1.
int32_t rtcw_campaign_better_enemy(const RtcwThinker& t, const RtcwLook& look);
// On its way somewhere it takes the first enemy its look found that it can hit, or that can hit it,
// else the first of all: true when there is one to shoot at.
bool rtcw_campaign_takes_shot(const RtcwThinker& t, const RtcwLook& look);
// Whether the weapon in its hands has rounds and may be used now.
bool rtcw_campaign_armed(const RtcwThinker& t);
// The weapon it fights its enemy with, a special attack among them when `special`.
void rtcw_campaign_choose(const RtcwThinker& t, bool special);
// Whether it stands to fight its enemy rather than press on, and whether it dares to chase it.
bool rtcw_campaign_stands(const RtcwThinker& t);
bool rtcw_campaign_chases(const RtcwThinker& t);
// It goes after its enemy, or does `func`, from the next frame on.
void rtcw_campaign_go_after(const RtcwThinker& t);
void rtcw_campaign_turn_to(const RtcwThinker& t, RtcwCastFunc func);

// The client in `slot` as one that thinks, for what it sees and can hit.
RtcwThinker rtcw_campaign_other(const RtcwThinker& t, int32_t slot);
// Whether it sees the client in `of`, long enough to act on it; `direct`: with its own eyes.
bool rtcw_campaign_aware(const RtcwThinker& t, int32_t of, bool direct);
// A client (or, as a viewer, any entity) as if it stood at `at`; `top` other than 0 is the top of
// its box.
struct RtcwWho {
  int32_t slot = 0;
  ge::shooter::Vec3f at;
  float top = 0;
};
// Whether `viewer` would see `seen`, whichever way it looks.
bool rtcw_campaign_sees_from(const RtcwThinker& t, RtcwWho viewer, RtcwWho seen);
// Whether its weapon would hit the client in `enemy` from `at`, its eye `view_height` above.
bool rtcw_campaign_hits_from(const RtcwThinker& t, int32_t enemy, ge::shooter::Vec3f at,
                             float view_height);
// Whether it may as well stand where it is: it can hit its enemy, or its enemy neither knows of it
// nor could hit it.
bool rtcw_campaign_holds_ground(const RtcwThinker& t);

// The start of its think: a dead enemy let go, whether it is hurt or crouches, a weapon it can
// fire.
void rtcw_campaign_fight_begins(const RtcwThinker& t);
// Marks the client in `slot` hurt when its health fell since the last call.
void rtcw_campaign_mark_pain(const RtcwGame& game, RtcwCampaign& c, int32_t slot);

// Its fight put in its hands for the frame's command.
void rtcw_campaign_fight_hands(const RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                               int32_t slot, ge::gen3::BotHands& hands, RtcwHandsOf& of);

}  // namespace shooters_edge::server
