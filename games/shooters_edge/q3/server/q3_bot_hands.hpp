// QUAKE III ARENA'S BOTS' HANDS: what a Quake III bot does each frame, gathered as the original
// bot library gathers it before the game turns it into a player's command: a move direction and
// speed, view angles, the weapon, and action bits (attack, use, jump, crouch, walk, talk, the
// team gestures). Words and item uses go to the game as a player's console command.
//
// - A jump held over two frames counts once: a jump asked for in the frame after one is dropped,
//   so a bot never holds the jump key (the same for the delayed jump).
// - The move speed is held to at most 400 either way.
// - `q3_bot_hands_reset` starts a new frame: the move and the actions are cleared, the view and
//   the weapon kept, and a jump noted for the next frame. The note is the crouch bit, as shipped:
//   the frame after a jump crouches unless the bot asks otherwise, and a crouch asked before a
//   jump in one frame drops the jump.
//
// ge:summary Quake III Arena's bots' hands: the move, view, weapon and action bits of one frame
// ge:keywords q3 bot-input elementary-actions bot-hands action-bits jump-once bot-command
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "shooter/vec.hpp"

namespace shooters_edge::server {

namespace q3act {
inline constexpr int32_t kAttack = 0x1, kUse = 0x2, kRespawn = 0x8, kJump = 0x10, kUp = 0x20,
                         kCrouch = 0x80, kDown = 0x100, kForward = 0x200, kBack = 0x800,
                         kLeft = 0x1000, kRight = 0x2000, kDelayedJump = 0x8000, kTalk = 0x10000,
                         kGesture = 0x20000, kWalk = 0x80000, kAffirmative = 0x100000,
                         kNegative = 0x200000, kGetFlag = 0x800000, kGuardBase = 0x1000000,
                         kPatrol = 0x2000000, kFollowMe = 0x8000000;
// Kept across a reset: the frame before jumped (the crouch bit, see above).
inline constexpr int32_t kJumpedBefore = kCrouch;
}  // namespace q3act

// One bot's hands this frame.
struct Q3BotHands {
  float think_time = 0;  // seconds since the last frame read
  ge::shooter::Vec3f dir;
  float speed = 0;
  ge::shooter::Vec3f view;
  int32_t actions = 0;
  int32_t weapon = 0;
};

inline constexpr float kQ3BotMostSpeed = 400;

inline void q3_bot_move(Q3BotHands& h, ge::shooter::Vec3f dir, float speed) {
  h.dir = dir;
  h.speed = speed > kQ3BotMostSpeed    ? kQ3BotMostSpeed
            : speed < -kQ3BotMostSpeed ? -kQ3BotMostSpeed
                                       : speed;
}
// Sets `bit` (a jump only when the frame before did not jump; then it is cleared instead).
void q3_bot_act(Q3BotHands& h, int32_t bit);
// A new frame (see above).
void q3_bot_hands_reset(Q3BotHands& h);

// The console command a bot's word or item use becomes.
std::string q3_bot_say(const std::string& words);
std::string q3_bot_say_team(const std::string& words);
std::string q3_bot_tell(int32_t to, const std::string& words);

}  // namespace shooters_edge::server
