// VOICE CHAT ON A THIRD-GENERATION GAME'S SERVER, between ends of ours. The classic wire has no
// message for it, so the voices ride behind a message's end (gen3/tail.hpp), where every other
// program stops reading.
//
// WHO IS SENT ANY: with `sv_voip 1` the server names the voice bit in its server info (`*ge_ext`,
// net/ge_ext.hpp: 128). Our client that wants voice (`cl_voip`) and sees it there names it in its
// own user info and talks from then on. A server that does not name it is told nothing, and a
// client that did not answer is sent nothing: to a stock client the one sign is that pair in the
// server info of a server whose owner switched voice on.
//
// THE WORDS a client sends are every classic game's (net/voice_route.hpp: voicetarg, unmuteall,
// muteall, vignore), and so are the message and the route. NEAR is within `sv_earshot` in a
// straight line: this generation's maps hold no hearing set.
//
// A RECORDING keeps the voices as they came, and what its maker said himself beside them
// (`kTailOwnVoice`), which the window that talks does not play.
//
// ge:summary Voice chat of the third-generation games: offered, agreed, relayed, sent and kept
// ge:keywords gen3-voice voice-chat sv_voip sv_voipecho sv_earshot ge_ext tail voicetarg relay
// ge:keywords gen3_voice_relay gen3_voice_step gen3_voice_read
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_voice_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"
#include "gen3/client_end.hpp"
#include "gen3/oob.hpp"
#include "gen3/server_end.hpp"
#include "gen3/tail.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/net/ge_ext.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/voice_out.hpp"
#include "shooters_edge/net/voice_route.hpp"

namespace shooters_edge::net {

inline constexpr const char* kGen3ExtKey = "*ge_ext";
// The voices waiting for one client's next message: a talker past it loses frames, not the match.
inline constexpr size_t kGen3VoiceWaits = 3072;

// Whether an info string (the server's or a client's) names the voice bit.
bool gen3_says_voice(std::string_view info);

// THE SERVER'S HALF.

struct Gen3VoiceSettings {
  bool on = false;     // sv_voip
  bool echo = false;   // sv_voipecho
  int earshot = 1000;  // sv_earshot, map units
};
// The three settings registered on `cvars` and bound to `s`, which outlives them.
void bind_gen3_voice(ge::console::Cvars& cvars, Gen3VoiceSettings& s);

struct Gen3VoiceDesk {
  Gen3VoiceSettings set;
  std::vector<TalkState> talk;     // a slot's target and mutes
  int64_t heard = 0, relayed = 0;  // voice messages taken, and sent on
  bool told = false;               // what the clients were last told of `sv_voip`
  TalkState& of(int slot);         // made on the first ask
  void left(int slot);             // a new player has the slot: nothing of the last one's stays
};

// One voice message off a tail part; false when it is damaged or too long.
bool gen3_voice_up(std::span<const uint8_t> part, int& gen, int& seq, std::vector<uint8_t>& frames);

// Our client's talk words, which come with its info and each other, kept out of the pace typed
// words are held to: one left out would leave him deaf, or talking to the wrong players.
void gen3_voice_paced(ge::gen3::WordPace& pace);

// A client's talk word taken (true: the rules never hear it), if he reads voice and it is one.
bool gen3_voice_words(Gen3VoiceDesk& desk, std::string_view info, int slot,
                      const std::vector<std::string_view>& words, int slots);
// Whether two players stand within `sv_earshot` of each other.
bool gen3_voice_near(const Gen3VoiceSettings& s, const float (&a)[3], const float (&b)[3]);

// What the game says of a talker and a listener, for the route.
struct Gen3VoicePair {
  TalkPair talk;
  bool near_by = false;  // within `sv_earshot`
};

// What `slot` said behind a message's end (`parts`) put behind the next message of each client that
// reads voice, has not muted him and is reached by his target.
template <class EG, class Pair>
void gen3_voice_relay(Gen3VoiceDesk& desk, ge::gen3::ServerEnd<EG>& end, int slot,
                      std::span<const uint8_t> parts, Pair&& pair) {
  if (!desk.set.on || !gen3_says_voice(end.slots[size_t(slot)].info)) return;
  ge::gen3::tail_parts(parts, [&](uint8_t kind, std::span<const uint8_t> part) {
    int gen = 0, seq = 0;
    std::vector<uint8_t> frames, down;
    if (kind != ge::gen3::kTailVoice || !gen3_voice_up(part, gen, seq, frames)) return;
    desk.heard++;
    write_voice_down(down, slot, gen, seq, frames);
    const TalkState said = desk.of(slot);
    for (int j = 0; j < int(end.slots.size()); j++) {
      auto& to = end.slots[size_t(j)];
      if (to.state != ge::gen3::SlotState::active || !gen3_says_voice(to.info) ||
          talk_mutes(desk.of(j), slot) ||
          to.tail.size() + down.size() + ge::gen3::kTailPartHead > kGen3VoiceWaits)
        continue;
      if (j == slot ? !desk.set.echo : [&] {
            const Gen3VoicePair p = pair(slot, j);
            return !talk_route(true, p.near_by, j, said.to, said.one, p.talk);
          }())
        continue;
      ge::gen3::tail_put(to.tail, ge::gen3::kTailVoice, down);
      desk.relayed++;
    }
  });
}

// THE CLIENT'S HALF.

struct Gen3Talker {
  bool wanted = false;  // cl_voip when the join began
  VoiceOut out;
  std::string to;  // the target the server was last told ("": its own, the team)
};

// The voices behind a message's end (`parts`) added to `out`, a recording's maker's among them.
void gen3_voice_read(std::span<const uint8_t> parts, std::vector<client::DemoVoice>& out);

// One step of a joined window's voice: agreed once the server offers it, the target told when it
// moved, and what the microphone took since the last step put behind the next message while
// `talking`. `slot` is the player's own.
template <class EG>
void gen3_voice_step(Gen3Talker& t, ge::gen3::ClientEnd<EG>& end, JoinedEnd& shared, bool talking,
                     const std::string& target, int slot) {
  const bool active = end.stage == ge::gen3::ClientStage::active;
  const bool offered = t.wanted && active &&
                       gen3_says_voice(end.stream.game.strings[size_t(ge::gen3::kCsServerInfo)]);
  if (active && offered != shared.voice_on) {
    shared.voice_on = offered;
    std::string info = end.config.info;
    ge::gen3::packet_info_set(info, kGen3ExtKey, offered ? std::to_string(kGeVoice) : "");
    ge::gen3::client_set_info(end, info);
    t.to.clear();
    if (offered) {
      ge::gen3::client_command(end, "unmuteall");
      if (!t.out.encoder) voice_out_open(t.out);
    }
  }
  if (!shared.voice_on) {
    shared.mic_in.clear();
    return;
  }
  if (!target.empty() && target != t.to) {
    t.to = target;
    ge::gen3::client_command(end, "voicetarg " + target);
  }
  std::vector<float> said;
  size_t at = 0;
  voice_out_said(shared.mic_in, {}, at, true, talking, 0, said);
  std::vector<uint8_t> frames;
  int seq = 0;
  if (voice_out_cut(t.out, said, talking, frames, seq) == 0 || frames.size() > kMostVoiceBytes)
    return;
  const size_t part = frames.size() + 5 + ge::gen3::kTailPartHead;
  if (end.tail.size() + part > kGen3VoiceWaits) return;  // no message goes out: a stall
  std::vector<uint8_t> own;
  write_voice_down(own, slot, kVoiceOpus << 4, seq, frames);
  ge::gen3::tail_put(end.tail, ge::gen3::kTailVoice, std::span(own).subspan(1));
  if (end.recording.stage != ge::gen3::ClientRecording::Stage::off)
    ge::gen3::tail_put(end.kept_tail, ge::gen3::kTailOwnVoice, own);
}

}  // namespace shooters_edge::net
