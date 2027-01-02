// The sound lump's header checked and its samples taken (sound.hpp).
//
// ge:summary The sampled sound reader: kind, rate and count checked against the bytes
// ge:keywords sound sample lump header rate count speaker refuse
// ge:skill gen1
// ge:test tests/gen1_sound_test.cpp
#include "gen1/sound.hpp"

namespace ge::gen1 {

namespace {

constexpr int kSampled = 3, kSpeaker = 0;
constexpr size_t kPadding = 16;

}  // namespace

std::span<const uint8_t> Sound::body() const {
  const std::span<const uint8_t> all(samples);
  return all.size() > 2 * kPadding ? all.subspan(kPadding, all.size() - 2 * kPadding) : all;
}

bool read_sound(Bytes bytes, std::string_view where, Sound* out, std::string* error) {
  LumpReader r(bytes, where, error);
  const int kind = r.u16("the sound's kind");
  if (r.ok() && kind == kSpeaker)
    return refuse(error, where, "a sound for the PC speaker, not a sampled one");
  if (r.ok() && kind != kSampled)
    return refuse(error, where, "the sound's kind is " + std::to_string(kind) + ", not 3");
  Sound s;
  s.rate = r.u16("the sound's rate");
  const uint32_t count = r.u32("the sound's sample count");
  if (r.ok() && s.rate == 0) return refuse(error, where, "the sound's rate is 0");
  const uint8_t* p = r.take(count, "the sound's samples");
  if (!r.ok()) return false;
  s.samples.assign(p, p + count);
  *out = std::move(s);
  return true;
}

}  // namespace ge::gen1
