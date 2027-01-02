// The FM chip (engine/audio/fm.hpp) and its banks (fm_bank.hpp): a voice at the pitch asked, the
// envelope's times as the chip's manual gives them, levels in 0.75 dB, a bent and an additive pair
// apart by their overtones, silence after the release, the same bits every time; a bank's records
// unpacked and a short one refused.
//
// ge:summary Tests the FM chip: pitch, envelope times, levels, FM and additive, and the bank reader
// ge:keywords test fm chip opl envelope attack decay pitch level bank genmidi
// ge:skill audio testing
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "audio/fm.hpp"
#include "audio/fm_bank.hpp"
#include "check.hpp"

using namespace ge::audio;

namespace {

constexpr FmVoice kSine{.modulator = {.attack = 0, .level = 63}, .carrier = {.sustained = true}};

std::vector<float> render(FmChip& chip, int frames) {
  std::vector<float> out(static_cast<size_t>(frames) * 2);
  chip.render(out.data(), frames);
  return out;
}

// Times a second the left side rises through nothing.
int rises(const std::vector<float>& v) {
  int n = 0;
  for (size_t k = 2; k < v.size(); k += 2) n += v[k - 2] < 0 && v[k] >= 0;
  return n;
}

float peak(const std::vector<float>& v) {
  float p = 0;
  for (float x : v) p = std::max(p, std::abs(x));
  return p;
}

// Milliseconds until the envelope of a struck voice 0 is at the top, and from there to silence.
std::pair<double, double> times(uint8_t rate) {
  FmChip chip;
  FmVoice v = kSine;
  v.carrier = {.attack = rate, .decay = rate, .sustain = 15, .release = rate};
  chip.patch(0, v);
  chip.pitch(0, 20);  // low: the key adds nothing to the rates
  chip.key(0, true);
  int up = 0, down = 0;
  for (; chip.envelope(0) > 0; up++) render(chip, 1);
  for (; chip.envelope(0) < 480; down++) render(chip, 1);  // 90 dB, as the manual counts it
  return {up * 1000.0 / kFmRate, down * 1000.0 / kFmRate};
}

}  // namespace

TEST(a_voice_sounds_at_the_pitch_asked_and_steps_down_in_three_quarters_of_a_decibel) {
  for (double hz : {55.0, 440.0, 3520.0}) {
    FmChip chip;
    chip.patch(3, kSine);
    chip.pitch(3, hz);
    chip.key(3, true);
    const std::vector<float> loud = render(chip, kFmRate);
    CHECK_MSG(std::abs(rises(loud) - hz) <= 2 + hz * 0.001, std::to_string(rises(loud)));
    CHECK(std::abs(peak(loud) - 4084.0f / 32768) < 1e-6f);
    chip.level(3, 8);  // 6 dB
    CHECK(std::abs(peak(render(chip, 4000)) / peak(loud) - 0.5f) < 0.02f);
    chip.sides(3, true, false);
    const std::vector<float> left = render(chip, 400);
    for (size_t k = 1; k < left.size(); k += 2) CHECK(left[k] == 0);
  }
}

TEST(the_envelope_takes_the_times_the_chips_manual_gives) {
  // 0 to 96 dB at 50 kHz in the manual: rate 4, 353.28 and 4910.08 ms; rate 8 a sixteenth of it.
  const auto [up4, down4] = times(4);
  const auto [up8, down8] = times(8);
  CHECK_MSG(std::abs(up4 / 355.3 - 1) < 0.05, std::to_string(up4));
  CHECK_MSG(std::abs(down4 / 4938.1 - 1) < 0.01, std::to_string(down4));
  CHECK_MSG(std::abs(up4 / up8 - 16) < 0.2 && std::abs(down4 / down8 - 16) < 0.2,
            std::to_string(up8) + " " + std::to_string(down8));
}

TEST(a_voice_let_go_falls_silent_and_one_bent_has_more_above_than_one_added) {
  FmVoice bent = kSine;
  bent.modulator = {.multiple = 3, .level = 8, .sustained = true};
  FmVoice added = bent;
  added.additive = true;
  float rough[2] = {};
  for (int k = 0; k < 2; k++) {
    FmChip chip;
    chip.patch(0, k == 0 ? bent : added);
    chip.pitch(0, 220);
    chip.key(0, true);
    const std::vector<float> v = render(chip, 8192);
    for (size_t i = 2; i < v.size(); i += 2) rough[k] += std::abs(v[i] - v[i - 2]);
    rough[k] /= peak(v);
    chip.key(0, false);
    render(chip, 4096);
    CHECK(!chip.sounding(0) && peak(render(chip, 64)) == 0);
  }
  CHECK_MSG(rough[0] > rough[1] * 1.5f, std::to_string(rough[0]) + " " + std::to_string(rough[1]));
}

TEST(a_bank_gives_each_program_and_drum_its_voices_and_a_short_one_is_refused) {
  std::vector<uint8_t> b(8 + 175 * 36 + 175 * 32);
  const std::string mark = "#OPL_II#";
  std::copy(mark.begin(), mark.end(), b.begin());
  uint8_t* r = b.data() + 8 + size_t{30} * 36;
  const uint8_t record[36] = {4,    0,    192,  48,                                // two voices
                              0xe3, 0xf1, 0x5a, 2,  0x80, 0x11, 0x0d,              // modulator
                              0x11, 0x92, 0x34, 1,  0x40, 0x07, 0,    0xf4, 0xff,  // carrier, -12
                              0x01, 0xf0, 0x0f, 0,  0,    0,    1,                 // additive
                              0x02, 0xf0, 0x0f, 0,  0,    0,    0,    0,    0};
  std::copy(record, record + 36, r);
  uint8_t* drum = b.data() + 8 + size_t{128 + 38 - 35} * 36;
  drum[0] = 1, drum[3] = 40;
  const std::string name = "Lead";
  std::copy(name.begin(), name.end(), b.begin() + ptrdiff_t{8 + 175 * 36 + 30 * 32});
  FmBank bank;
  std::string error;
  CHECK_MSG(read_fm_bank(b, "bank", &bank, &error), error);
  const FmInstrument& i = bank.program(30);
  CHECK(i.doubled && !i.fixed && i.name == "Lead");
  CHECK(i.detune == 32);
  CHECK(i.offset[0] == -12 && i.offset[1] == 0);
  const FmVoice first{.modulator = {.multiple = 3,
                                    .attack = 15,
                                    .decay = 1,
                                    .sustain = 5,
                                    .release = 10,
                                    .level = 0x11,
                                    .key_level = 2,
                                    .wave = 2,
                                    .sustained = true,
                                    .tremolo = true,
                                    .vibrato = true},
                      .carrier = {.multiple = 1,
                                  .attack = 9,
                                  .decay = 2,
                                  .sustain = 3,
                                  .release = 4,
                                  .level = 7,
                                  .key_level = 1,
                                  .wave = 1,
                                  .key_rate = true},
                      .feedback = 6,
                      .additive = true};
  CHECK(i.voices[0] == first);
  CHECK(i.voices[1].additive && i.voices[1].carrier.multiple == 2);
  CHECK(bank.drum(38) && bank.drum(38)->fixed && bank.drum(38)->note == 40);
  CHECK(!bank.drum(34) && !bank.drum(82));
  b.resize(6000);
  CHECK(!read_fm_bank(b, "short", &bank, &error));
  CHECK_MSG(error.starts_with("short: ") && error.find("next: ") != std::string::npos, error);
}
