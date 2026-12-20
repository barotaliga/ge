// THE QUAKE III ARENA LABS' STAND-IN BOTS: the recorded matches' hall has none of the game's bot
// files, so a lab run there (its smoke run) gives the seats a stand-in mind that runs on, turning
// slowly, and fires now and then (`lab_stand_in`). With the player's own pack the game's own minds
// play; the stand-in only fills a seat the game's minds cannot (`BotSeats::stand_in`). The shared
// bots never play here: they are their own program, sebot.
//
// ge:summary Quake III Arena labs' stand-in bots: a mind that runs, turns and fires on the hall
// ge:keywords lab q3 stand-in-bot hall no-bot-files lab_stand_in circling-bot
// ge:skill labs bots
// ge:test tests/shooters_edge_q3_serve_bots_test.cpp
#pragma once

#include <cstdint>
#include <memory>

#include "shooters_edge/bots/bot_seats.hpp"

namespace shooters_edge::labs {

// A mind that runs on, turning a little each command, its attack held one second in four.
struct LabStandIn : bots::BotBrain {
  float yaw = 0;
  int32_t clock_ms = 0;
  ge::shooter::MoveCmd think(const server::RulesRunner&, int slot, int msec,
                             const ge::shooter::Vec3f* turned) override {
    if (turned != nullptr) yaw = turned->y;
    yaw += 0.02f * static_cast<float>(msec + slot);
    clock_ms += msec;
    ge::shooter::MoveCmd c;
    c.msec = static_cast<uint8_t>(msec);
    c.angles = {0, yaw, 0};
    c.forward = 400;
    c.buttons = (clock_ms / 250) % 4 == 0 ? 1 : 0;
    return c;
  }
};

// `seats` given the stand-in for a seat the game's own minds cannot fill.
inline void lab_stand_in(bots::BotSeats& seats) {
  seats.stand_in = [](const server::RulesRunner&, int) { return std::make_unique<LabStandIn>(); };
}

}  // namespace shooters_edge::labs
