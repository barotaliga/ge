// THE SQUAD'S VOICE: how the bots of one `sebot` process speak to each other (docs/sebot.md §
// Brains and talk), beside the teamsays every player on the server reads. A line is held to the
// pace of speech: one bot speaks at a time, a line takes as long as saying it would (a start and a
// time per word), and the others hear it when it is said. What the words cannot carry, the voice
// does: the point a line is about, where the typed words can only name a place.
//
// A line waiting too long to be said is dropped (news that old is no news), and a bot does not
// queue words it already has waiting. The clock is the caller's, in seconds; nothing here reads a
// game, so every game module's squad uses it alike.
//
// ge:summary The squad's voice: lines between one process's bots, one speaker at a time,
// ge:summary at the pace of speech
// ge:keywords voice squad-voice speech-pace speaker queue words-per-second stale-line exact-point
// ge:keywords voice_say voice_tick voice_seconds sebot brain
// ge:skill bots shooterbots
// ge:test tests/bot_voice_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "shooter/vec.hpp"

namespace sebot::brain {

constexpr double kVoiceStart_s = 0.25;  // a line's start: a breath, the first word found
constexpr double kVoiceWord_s = 0.3;    // a word said: about 200 words a minute, a callout's pace
constexpr double kVoiceStale_s = 3;     // a line not begun this long after it was queued is dropped

// A line said or to be said: who says it (the squad's seat and the player's name), the words, and
// the point they are about when the speaker gave one.
struct VoiceTalk {
  int seat = -1;
  std::string from;
  std::string text;
  ge::shooter::Vec3f at;
  bool has_at = false;
  double queued = 0;  // s, when it was queued
};

struct VoiceStats {
  int64_t said = 0, dropped = 0, repeats = 0;
  double busy_s = 0;  // s spoken in all
};

struct Voice {
  std::deque<VoiceTalk> waiting;  // in the order queued
  VoiceTalk speaking;             // the line being said, when `until` is ahead
  double until = -1;              // s, when the line being said ends (-1: nobody speaks)
  VoiceStats stats;
};

// How long saying `text` takes, s.
double voice_seconds(const std::string& text);

// Seat `talk.seat` asks to say `talk.text` at `now`: queued behind whoever waits, unless the same
// seat already has the same words waiting or being said.
void voice_say(Voice& v, VoiceTalk talk, double now);

// The voice at `now`: the lines whose saying ended by then are appended to `heard` (each heard by
// every bot but its speaker), and the next waiting line, if any, begins. Lines that waited past
// `kVoiceStale_s` are dropped.
void voice_tick(Voice& v, double now, std::vector<VoiceTalk>& heard);

}  // namespace sebot::brain
