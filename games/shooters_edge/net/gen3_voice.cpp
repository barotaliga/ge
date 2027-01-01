// The third-generation games' voice chat (gen3_voice.hpp): the offer read, the settings, a voice
// message off the wire and out of a recording.
//
// ge:summary The third-generation games' voice chat: the offer, its settings, its message read
// ge:keywords gen3-voice sv_voip sv_voipecho sv_earshot ge_ext voice-message tail
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_voice_test.cpp
#include "shooters_edge/net/gen3_voice.hpp"

#include <cstdlib>
#include <utility>

#include "net/wire.hpp"

namespace shooters_edge::net {

namespace con = ge::console;

bool gen3_says_voice(std::string_view info) {
  return (std::atoi(std::string(ge::gen3::packet_info_value(info, kGen3ExtKey)).c_str()) &
          int(kGeVoice)) != 0;
}

void bind_gen3_voice(con::Cvars& cvars, Gen3VoiceSettings& s) {
  cvars.bind({.name = "sv_voip",
              .fallback = "0",
              .flags = con::kServer,
              .help = "Whether players' voices are relayed to those they talk to.",
              .kind = con::CvarKind::boolean,
              .values = "0: off (the default); 1: on",
              .related = "sv_voipecho sv_earshot"},
             &s.on);
  cvars.bind({.name = "sv_voipecho",
              .fallback = "0",
              .flags = con::kServer,
              .help = "Whether a speaker hears his own voice back, to test it.",
              .kind = con::CvarKind::boolean,
              .values = "0: off (the default); 1: on",
              .related = "sv_voip"},
             &s.echo);
  cvars.bind({.name = "sv_earshot",
              .fallback = "1000",
              .flags = con::kServer,
              .help = "How near a player must stand to hear a nearby voice.",
              .values = "0: no nearby voice; 1 to 65536: map units (1000, the default)",
              .related = "sv_voip"},
             &s.earshot);
}

TalkState& Gen3VoiceDesk::of(int slot) {
  if (talk.size() <= size_t(slot)) talk.resize(size_t(slot) + 1);
  return talk[size_t(slot)];
}

void Gen3VoiceDesk::left(int slot) {
  if (slot >= 0) of(slot) = {};
}

bool gen3_voice_up(std::span<const uint8_t> part, int& gen, int& seq,
                   std::vector<uint8_t>& frames) {
  ge::net::Reader r{part.data(), part.size()};
  return read_voice_up(r, gen, seq, frames) && !frames.empty();
}

void gen3_voice_paced(ge::gen3::WordPace& pace) {
  for (const char* word : {"voicetarg", "unmuteall", "muteall", "vignore"})
    pace.free.emplace_back(word);
  pace.free_starts_wait = false;
}

bool gen3_voice_words(Gen3VoiceDesk& desk, std::string_view info, int slot,
                      const std::vector<std::string_view>& words, int slots) {
  if (words.empty() || !gen3_says_voice(info)) return false;
  std::string line;
  for (const std::string_view w : words) line.append(line.empty() ? "" : " ").append(w);
  ge::quakec::Words w;
  ge::quakec::tokenize_words(line.c_str(), w);
  return talk_word(desk.of(slot), w, slots);
}

bool gen3_voice_near(const Gen3VoiceSettings& s, const float (&a)[3], const float (&b)[3]) {
  if (s.earshot <= 0) return false;
  const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
  const float reach = float(s.earshot);
  return x * x + y * y + z * z <= reach * reach;
}

void gen3_voice_read(std::span<const uint8_t> parts, std::vector<client::DemoVoice>& out) {
  ge::gen3::tail_parts(parts, [&out](uint8_t kind, std::span<const uint8_t> part) {
    const bool own = kind == ge::gen3::kTailOwnVoice;
    if ((kind != ge::gen3::kTailVoice && !own) || part.empty()) return;
    client::DemoVoice v;
    v.sender = part[0];
    v.own = own;
    if (gen3_voice_up(part.subspan(1), v.gen, v.seq, v.data)) out.push_back(std::move(v));
  });
}

}  // namespace shooters_edge::net
