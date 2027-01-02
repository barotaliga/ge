// LAB `music-fm`: songs on the FM card (engine/audio/fm_song.hpp), rendered offline and metered.
// Without arguments it plays four instruments of its own, each at the same note, and a made-up
// song in the short form through the music player, round and round. With `archive=` it plays a
// song of a game's archive with that archive's own instruments. What a listener would hear first
// is a failure: a note off its pitch, a silent song, sound past full scale, a gap or a fall in
// loudness where the song goes round.
//
// ge:summary Lab: FM instruments and songs (MUS, MIDI) metered, the join of the loop, the cost
// ge:keywords lab audio fm song music midi mus genmidi bank loop join gap opl archive instruments
// ge:skill audio labs
// ge:test tests/audio_fm_song_test.cpp
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "audio/fm_song.hpp"
#include "audio/meter.hpp"
#include "audio/music.hpp"
#include "core/libm/libm.hpp"
#include "core/shared_file.hpp"
#include "lab/lab.hpp"
#include "lab/sound.hpp"
#include "vfs/lumps.hpp"

namespace {

using namespace ge::audio;
namespace gl = ge::lab;
namespace core = ge::core;

enum : uint8_t { kBell, kOrgan, kBass, kStrings };

std::string fmt(double v, int digits) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}

// Four instruments of our own and three drums.
std::shared_ptr<const FmBank> own_bank() {
  auto b = std::make_shared<FmBank>();
  for (FmInstrument& i : b->instruments) i.offset.fill(-12);
  FmInstrument& bell = b->instruments[kBell];
  bell.voices[0] = {
      .modulator = {.multiple = 3, .decay = 4, .sustain = 15, .release = 4, .level = 18},
      .carrier = {.decay = 3, .sustain = 15, .release = 4}};
  FmInstrument& organ = b->instruments[kOrgan];
  organ.voices[0] = {
      .modulator = {.multiple = 2, .attack = 12, .release = 8, .level = 8, .sustained = true},
      .carrier = {.attack = 12, .release = 8, .level = 2, .sustained = true},
      .additive = true};
  FmInstrument& bass = b->instruments[kBass];
  bass.voices[0] = {
      .modulator = {.decay = 5, .sustain = 5, .release = 7, .level = 14, .sustained = true},
      .carrier = {.decay = 2, .sustain = 4, .release = 7, .sustained = true},
      .feedback = 5};
  FmInstrument& strings = b->instruments[kStrings];
  strings.voices.fill(
      {.modulator = {.attack = 7, .release = 6, .level = 26, .sustained = true},
       .carrier = {.attack = 6, .release = 5, .level = 4, .sustained = true, .vibrato = true},
       .feedback = 4});
  strings.doubled = true;
  strings.detune = 3;
  const auto drum = [&](int key, int note, FmVoice v) {
    FmInstrument& d = b->instruments[static_cast<size_t>(kFmPrograms + key - kFmFirstDrum)];
    d.fixed = true;
    d.note = static_cast<uint8_t>(note);
    d.voices[0] = v;
  };
  drum(36, 21,
       {.modulator = {.decay = 9, .sustain = 15, .level = 6},
        .carrier = {.decay = 7, .sustain = 15, .release = 7}});
  drum(38, 43,
       {.modulator = {.multiple = 14, .decay = 6, .sustain = 15, .level = 0},
        .carrier = {.decay = 7, .sustain = 15, .release = 7, .level = 4},
        .feedback = 7});
  drum(42, 84,
       {.modulator = {.multiple = 15, .decay = 5, .sustain = 15, .level = 0},
        .carrier = {.multiple = 7, .decay = 9, .sustain = 15, .release = 9, .level = 10},
        .feedback = 7});
  return b;
}

// The made-up song: four bars in the short form, its last notes held to the end.
std::vector<uint8_t> own_song() {
  constexpr int kStep = 18;  // a sixteenth in 140ths of a second: 117 beats a minute
  constexpr int kChords[4][4] = {
      {45, 60, 64, 69}, {41, 60, 65, 69}, {43, 59, 62, 67}, {40, 56, 59, 64}};
  std::vector<uint8_t> b = {'M', 'U', 'S', 0x1a, 0, 0, 16, 0, 3, 0, 0, 0, 0, 0, 0, 0};
  const auto put = [&](int v) { b.push_back(static_cast<uint8_t>(v)); };
  const auto strike = [&](int channel, int key, int loud) {
    put(0x10 | channel), put(key | 0x80), put(loud);
  };
  const auto let_go = [&](int channel, int key) { put(channel), put(key); };
  for (const auto& [channel, program, volume] :
       {std::array{0, int{kBass}, 110}, {1, int{kStrings}, 80}, {2, int{kBell}, 100}}) {
    put(0x40 | channel), put(0), put(program);
    put(0x40 | channel), put(3), put(volume);
  }
  for (int bar = 0; bar < 4; bar++) {
    const auto& chord = kChords[bar];
    for (int step = 0; step < 16; step++) {
      if (step == 0)
        for (int k = 1; k < 4; k++) strike(1, chord[k], 90);
      if (step % 4 == 0) strike(0, chord[0], step == 0 ? 120 : 100);
      if (step % 4 == 3) let_go(0, chord[0]);
      if (step % 2 == 0) strike(2, chord[1 + step / 2 % 3] + 12, 90 + step % 4 * 5);
      if (step % 8 == 0) strike(15, 36, 120);
      if (step % 8 == 4) strike(15, 38, 105);
      strike(15, 42, step % 4 == 0 ? 90 : 60);
      put(0xd0), put(kStep);  // a measure's end, which says nothing, and the wait
      if (step == 15 && bar < 3)
        for (int k = 1; k < 4; k++) let_go(1, chord[k]);
    }
  }
  put(0x60);
  return b;
}

void instruments(gl::Lab& lab) {
  const auto bank = own_bank();
  struct Row {
    const char *id, *title, *text;
    uint8_t program;
  };
  for (const Row& r :
       {Row{"bell", "A BELL", "FM at three times the pitch, dying away", kBell},
        Row{"organ", "AN ORGAN", "two operators added, an octave apart", kOrgan},
        Row{"bass", "A BASS", "a modulator bent by itself, falling to a hold", kBass},
        Row{"strings", "STRINGS", "a doubled voice a hair apart, rising slowly, with vibrato",
            kStrings}}) {
    Song song;
    song.events = {{0, SongEventKind::program, 0, r.program, 0},
                   {0, SongEventKind::control, 0, controller::kVolume, 127},
                   {0, SongEventKind::note_on, 0, 57, 127},
                   {1'000'000'000, SongEventKind::note_off, 0, 57, 0}};
    song.length_ns = song.loop_end_ns = 1'500'000'000;
    const auto file = open_fm_song(song, bank);
    std::vector<float> raw(size_t{2} * kFmRate * 3 / 2);
    file->read(raw.data(), static_cast<int>(raw.size() / 2));
    // How strong the note's own pitch is beside the ones a half step away.
    const auto at = [&](double hz) {
      double a = 0, b = 0;
      const int from = kFmRate / 5, n = kFmRate / 2;
      for (int k = 0; k < n; k++) {
        const double w = 1 - core::libm::cos(6.283185307179586 * k / n);
        const double x = w * raw[static_cast<size_t>(from + k) * 2];
        const double turn = 6.283185307179586 * hz * k / kFmRate;
        a += x * core::libm::cos(turn), b += x * core::libm::sin(turn);
      }
      return a * a + b * b;
    };
    const double own = at(220), beside = std::max(at(207.65), at(233.08));
    lab.metric(std::string(r.id) + ".own-pitch-db",
               10 * core::libm::log2(own / std::max(beside, 1e-9)) / 3.321928094887362,
               "dB over the half steps beside it");
    if (own < beside * 100)
      lab.fail(std::string(r.id) + ": 220 Hz does not stand out at the note A below the middle",
               "FmChip::pitch or the song's tune() is off. Skill: audio.");
    std::vector<float> out;  // as the player's stream would, read at the synth's rate
    for (int k = 0; k < kRate * 3 / 2 - 1; k++) {
      const double p = static_cast<double>(k) * kFmRate / kRate;
      const auto i = static_cast<size_t>(p) * 2;
      const auto t = static_cast<float>(p - std::floor(p));
      if (i + 3 >= raw.size()) break;
      for (size_t c = 0; c < 2; c++) out.push_back(raw[i + c] + t * (raw[i + c + 2] - raw[i + c]));
    }
    gl::sound_shot(lab,
                   {r.id,
                    r.title,
                    std::string(r.text) + ": the A below the middle, let go at 1 s",
                    "220 Hz the strongest beside its neighbours, silent after it is let go",
                    {{"note", "57"}}},
                   out);
  }
}

// `bytes` played by the music player for `seconds`, looped. Meters it whole and at its joins.
void song(gl::Lab& lab, const std::string& id, const std::string& title, const std::string& text,
          std::vector<uint8_t> bytes, const std::shared_ptr<const FmBank>& bank, double seconds) {
  const FmCard card{.voices = static_cast<int>(lab.arg_num("voices")),
                    .stereo = lab.arg("stereo") != "0",
                    .ceiling = static_cast<int>(lab.arg_num("ceiling"))};
  Song notes;
  std::string error;
  if (!read_song(bytes, id, &notes, &error)) {
    lab.fail(error, "name a song this reads. Skill: audio.");
    return;
  }
  const auto stream = open_fm_song(notes, bank, card);
  const SoundInfo info = stream->info();
  const double round = static_cast<double>(info.loop_end - info.loop_start) / kFmRate;
  const double first = static_cast<double>(info.loop_end) / kFmRate;
  {
    std::vector<float> part(size_t{2} * kFmRate);
    const auto t0 = std::chrono::steady_clock::now();
    stream->read(part.data(), kFmRate);
    const std::chrono::duration<double> took = std::chrono::steady_clock::now() - t0;
    lab.metric(id + ".realtime-share", took.count(), "of one core", gl::Det::measured);
  }
  lab.metric(id + ".events", static_cast<double>(notes.events.size()), "events");
  lab.metric(id + ".round", round, "s");

  const double length = seconds > 0 ? seconds : first + 1.5 * round;
  Synth synth;
  MusicPlayer player;
  player.instruments(bank, card);
  player.play(id, core::FileBytes(std::move(bytes)), true);
  while (!player.sounding() && player.take_error().empty()) player.frame(synth);
  std::vector<float> out(2 * static_cast<size_t>(length * kRate));
  constexpr size_t kFrame = 800;  // a frame of the game at 60 a second
  for (size_t at = 0; at < out.size(); at += kFrame * 2) {
    player.frame(synth);
    synth.render(out.data() + at, static_cast<int>(std::min(kFrame, (out.size() - at) / 2)));
  }
  const Meter m =
      gl::sound_shot(lab,
                     {id,
                      title,
                      text,
                      "level through the joins, no peak at full scale",
                      {{"voices", std::to_string(card.voices)}, {"round", fmt(round, 2) + " s"}}},
                     out);
  if (m.loudest_db < -40)
    lab.fail(id + " is silent", "check its bank has the programs it asks for. Skill: audio.");
  if (m.peak_db > -0.1f)
    lab.fail(id + " reaches full scale", "FmCard::gain is too high. Skill: audio.");
  int joins = 0;
  for (double at = first; at + 0.3 < length; at += round, joins++) {
    // The quietest 10 ms within 50 ms of the join, beside the median of the half second round it.
    const auto window = static_cast<size_t>(at / kWindowS);
    std::vector<float> near(m.envelope_db.begin() + static_cast<ptrdiff_t>(window - 25),
                            m.envelope_db.begin() + static_cast<ptrdiff_t>(window + 25));
    const float quiet = *std::min_element(near.begin() + 20, near.begin() + 30);
    std::nth_element(near.begin(), near.begin() + 25, near.end());
    lab.metric(id + ".join-" + std::to_string(joins + 1) + "-fall", near[25] - quiet,
               "dB under the half second round it");
  }
  lab.metric(id + ".joins", joins, "joins heard");
}

void gap_free(gl::Lab& lab) {
  // One held note is the hardest case: any gap is a hole in a flat line.
  Song held;
  held.events = {{0, SongEventKind::program, 0, kOrgan, 0},
                 {0, SongEventKind::note_on, 0, 60, 127}};
  held.length_ns = held.loop_end_ns = 700'000'000;
  const auto s = open_fm_song(held, own_bank());
  const auto n = static_cast<int>(s->info().loop_end);
  std::vector<float> all;
  for (int k = 0; k < 4; k++) {
    std::vector<float> part(static_cast<size_t>(n) * 2);
    s->read(part.data(), n);
    all.insert(all.end(), part.begin(), part.end());
    s->seek(s->info().loop_start);
  }
  double lowest = 1e9;
  constexpr size_t kWindow = 480;
  for (size_t at = 2000; at + kWindow * 2 <= all.size(); at += kWindow * 2) {
    double sum = 0;
    for (size_t k = 0; k < kWindow * 2; k++) sum += static_cast<double>(all[at + k]) * all[at + k];
    lowest = std::min(lowest, sum);
  }
  const float db = to_db(static_cast<float>(std::sqrt(lowest / (kWindow * 2))));
  lab.metric("held.quietest-db", db, "dBFS, a held note over three joins");
  if (db < -30)
    lab.fail("a held note falls silent where its song goes round",
             "FmSongStream::seek must let the notes ring into the next round. Skill: audio.");
}

void run(gl::Lab& lab) {
  const std::string& archive = lab.arg("archive");
  const double seconds = lab.arg_num("seconds");
  if (archive.empty()) {
    instruments(lab);
    gap_free(lab);
    song(lab, "short-form", "A MADE-UP SONG",
         "Four bars in the short form by the lab's own instruments, round and round.", own_song(),
         own_bank(), seconds);
    return;
  }
  core::FileBytes bytes;
  std::string error;
  ge::vfs::LumpDirectory lumps;
  if (!core::share_file(archive, bytes)) {
    lab.fail("the archive cannot be read", "next: give archive= the path of an IWAD or a PWAD.");
    return;
  }
  const std::span<const uint8_t> all{bytes.data(), bytes.size()};
  if (!ge::vfs::read_lumps(all, &lumps, &error)) {
    lab.fail(error, "next: give archive= the path of an IWAD or a PWAD.");
    return;
  }
  const auto find = [&](const std::string& name) {
    std::span<const uint8_t> found;
    for (const ge::vfs::Lump& l : lumps.lumps)
      if (l.name == name) found = ge::vfs::lump_bytes(all, l);
    return found;
  };
  auto bank = std::make_shared<FmBank>();
  if (!read_fm_bank(find(lab.arg("bank")), lab.arg("bank"), bank.get(), &error)) {
    lab.fail(error, "next: give bank= the name of its instruments.");
    return;
  }
  const std::string& name = lab.arg("song");
  const auto of = find(name);
  song(lab, name, "A SONG OF AN ARCHIVE", name + " by the archive's own instruments, looped.",
       {of.begin(), of.end()}, bank, seconds);
}

const gl::LabSpec kSpec{
    "music-fm",
    gl::LabKind::scenario,
    "engine",
    "engine/audio (fm.hpp, fm_bank.hpp, song.hpp, fm_song.hpp, music.hpp)",
    "audio",
    "Do songs in MIDI and the short form play on the FM card at their pitch, as loud as a track, "
    "and round without a gap?",
    {
        {"archive", "", "an IWAD or PWAD whose song to play (empty: the lab's own)"},
        {"song", "", "the song's name in the archive"},
        {"bank", "GENMIDI", "the instruments' name in the archive"},
        {"voices", "9", "the card's voices, 1 to 18"},
        {"stereo", "0", "1: the later card's left and right"},
        {"ceiling", "127", "the volume no channel goes above, 0 to 127"},
        {"seconds", "0", "how long to play (0: two and a half rounds)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
