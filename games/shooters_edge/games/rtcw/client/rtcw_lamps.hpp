// A lamp that flickers: the levels a level tells of it in one text, and how far it throws its light
// at a moment.
//
//   const client::RtcwLampLevels lamp = client::rtcw_lamp_levels("151 mmamm 0 0 0");  // at the
//   read const float reach = client::rtcw_lamp_reach(lamp, now_ms);  // units; 0 is dark
//
// - **The text** is the entity's number, a letter a level, the level it begins at, the sound that
//   begins each round of them (0 none) and what every level is moved by. The last letter is never
//   shown: a string of one leaves the lamp as steady as its own word says.
// - **A level** holds a tenth of a second and flows into the next. From 'a' to 'e' it is dark, 'm'
//   reaches 300 units and 'z' 840.
//
// ge:summary Return to Castle Wolfenstein's flickering lamps: their levels' text and their reach
// ge:keywords rtcw return-to-castle-wolfenstein lamp dlight light-style flicker torch levels client
// ge:skill render
// ge:test tests/rtcw_scene_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace shooters_edge::client {

struct RtcwLampLevels {
  int32_t entity = -1;  // -1: the text tells of no flicker
  std::string levels;
  int32_t offset = 0;
};

RtcwLampLevels rtcw_lamp_levels(std::string_view text);

float rtcw_lamp_reach(const RtcwLampLevels& lamp, int32_t now_ms);

}  // namespace shooters_edge::client
