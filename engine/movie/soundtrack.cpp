// The film's sounds by its clock (soundtrack.hpp).
//
// ge:summary Cues begun on their sample, steered to the listener, music faded and lowered
// ge:keywords movie soundtrack read_sound loudness_of ducked play silence stems
// ge:skill movie audio
// ge:test tests/movie_soundtrack_test.cpp
#include "movie/soundtrack.hpp"

#include <algorithm>
#include <cmath>

#include "audio/channels.hpp"
#include "audio/sound_file.hpp"
#include "camera/pose.hpp"
#include "core/math.hpp"

namespace ge::movie {
namespace {

constexpr double kLoudness = 30;     // levels a second
constexpr double kUnderWords = 0.4;  // the music's level while someone speaks
constexpr float kGlide = 0.03f;

audio::Synth* stem_of(const Stems& s, SoundCue::Kind kind) {
  return kind == SoundCue::Kind::voice   ? s.voices
         : kind == SoundCue::Kind::music ? s.music
                                         : s.effects;
}

// A sound that stands somewhere is heard from there: one channel, both sides of it mixed.
bool stands(const SoundCue& c) { return c.actor >= 0 || c.placed; }
std::string key_of(const SoundCue& c) { return (stands(c) ? "at:" : "") + c.file; }

void mix_to_one(SoundFile& f) {
  if (f.channels.size() < 2) return;
  for (size_t i = 0; i < f.channels[0].samples.size(); i++)
    f.channels[0].samples[i] = 0.5f * (f.channels[0].samples[i] + f.channels[1].samples[i]);
  f.channels.resize(1);
}

}  // namespace

bool read_sound(const std::vector<uint8_t>& bytes, const std::string& name, SoundFile& out,
                std::string& error) {
  return audio::read_sound_channels(bytes, name, &out.channels, &error);
}

double sound_seconds(const std::vector<uint8_t>& bytes, const std::string& name) {
  const auto sound = audio::open_sound(bytes, name, nullptr);
  return sound ? sound->info().seconds() : -1.0;
}

Loudness loudness_of(const SoundFile& sound) {
  Loudness out;
  out.per_second = kLoudness;
  if (sound.channels.empty() || sound.channels[0].rate <= 0) return out;
  const audio::Pcm& p = sound.channels[0];
  const auto step = static_cast<size_t>(std::max(1.0, p.rate / kLoudness));
  float most = 0;
  for (size_t i = 0; i < p.samples.size(); i += step) {
    double sum = 0;
    const size_t end = std::min(i + step, p.samples.size());
    for (size_t k = i; k < end; k++) sum += double(p.samples[k]) * double(p.samples[k]);
    out.levels.push_back(static_cast<float>(std::sqrt(sum / double(end - i))));
    most = std::max(most, out.levels.back());
  }
  if (most > 0)
    for (float& v : out.levels) v /= most;
  return out;
}

double ducked(const Plan& plan, double t) {
  constexpr double kBefore = 0.35, kAfter = 0.6;
  double down = 0;
  for (const SoundCue& c : plan.sounds) {
    if (c.kind != SoundCue::Kind::voice) continue;
    if (c.from_s - kBefore > t) break;
    const double in = (t - c.from_s + kBefore) / kBefore, out = (c.to_s + kAfter - t) / kAfter;
    down = std::max(down, core::clamp(std::min(in, out), 0, 1));
  }
  return core::lerp(1, kUnderWords, down);
}

Soundtrack::Soundtrack(const Plan& plan, const ReadFile& read) : plan_(plan) {
  for (const SoundCue& c : plan.sounds) {
    if (files_.contains(key_of(c))) continue;
    std::vector<uint8_t> bytes;
    std::string error = "it is not among the film's or the game's files";
    SoundFile& f = files_[key_of(c)];
    if (!read || !read(c.file, bytes) || !read_sound(bytes, c.file, f, error))
      missing_.push_back("line " + std::to_string(c.line) + ": " + c.file + ": " + error);
    if (stands(c)) mix_to_one(f);
  }
}

void Soundtrack::heard(const SoundCue& cue, float side, const Moment& now, float& gain,
                       float& pan) const {
  gain = static_cast<float>(cue.volume);
  pan = side;
  if (cue.kind == SoundCue::Kind::music) {
    const double in = cue.fade_in_s > 0 ? (now.t - cue.from_s) / cue.fade_in_s : 1;
    const double out = cue.fade_out_s > 0 ? (cue.to_s - now.t) / cue.fade_out_s : 1;
    const double k = core::clamp(std::min(in, out), 0, 1);
    gain *= static_cast<float>(k * ducked(plan_, now.t));
    return;
  }
  if (!stands(cue)) return;
  const Vec3 at = cue.actor >= 0 ? actor_place(plan_, cue.actor, now.t) : cue.at;
  audio::Listener ear;
  ear.at = now.pose.eye;
  const Vec3 ahead = camera::look_forward(now.pose.yaw, 0);
  ear.right = {ahead.z, 0, -ahead.x};
  const audio::Heard h = audio::hear(ear, at, gain, 0.001f);
  if (cue.kind == SoundCue::Kind::voice) {
    // A film's words are always understood: farther is quieter, never lost, and only leans aside.
    gain *= 0.45f + 0.55f * (gain > 0 ? std::min(1.0f, h.gain / gain) : 0);
    pan = h.pan * 0.5f;
  } else {
    gain = h.gain;
    pan = h.pan;
  }
}

void Soundtrack::start(size_t cue, const Moment& now, double from, const Stems& stems) {
  const SoundCue& c = plan_.sounds[cue];
  const SoundFile& f = files_[key_of(c)];
  audio::Synth* synth = stem_of(stems, c.kind);
  if (f.channels.empty() || !synth) return;
  const bool stereo = f.channels.size() > 1;
  for (size_t i = 0; i < f.channels.size(); i++) {
    const audio::Pcm& p = f.channels[i];
    Voice v;
    v.cue = cue;
    v.side = !stereo ? 0.0f : i == 0 ? -1.0f : 1.0f;
    audio::SamplePlay play;
    const bool music = c.kind == SoundCue::Kind::music;
    play.loop = music ? audio::Loop::whole : audio::Loop::once;
    play.keep = c.kind != SoundCue::Kind::sound;
    const double into = from - c.from_s;
    if (into < 0) play.delay_ms = static_cast<float>(-into * 1000);
    if (into > 0) {
      play.from = static_cast<int64_t>(into * p.rate);
      if (music && p.frames() > 0) play.from %= p.frames();
      if (play.from >= p.frames()) continue;
    }
    heard(c, v.side, now, play.gain, play.pan);
    v.id = synth->sample(p, play);
    if (v.id.valid()) voices_.push_back(v);
  }
}

void Soundtrack::silence(const Stems& stems) {
  for (const Voice& v : voices_)
    if (audio::Synth* s = stem_of(stems, plan_.sounds[v.cue].kind)) s->sample_stop(v.id);
  voices_.clear();
  last_ = -1;
}

bool Soundtrack::reads(const Stems& stems) const {
  for (const auto& [name, file] : files_)
    for (const audio::Pcm& p : file.channels)
      for (const audio::Synth* s : {stems.voices, stems.effects, stems.music})
        if (s && s->reads(p)) return true;
  return false;
}

void Soundtrack::play(const Moment& now, double from, double to, const Stems& stems) {
  const bool jumped = std::fabs(from - last_) > 1e-6;
  if (jumped) silence(stems);
  std::erase_if(voices_, [&](const Voice& v) {
    const SoundCue& c = plan_.sounds[v.cue];
    audio::Synth* s = stem_of(stems, c.kind);
    if (from >= c.to_s) s->sample_stop(v.id, 0.02f);
    if (from >= c.to_s || !s->sample_live(v.id)) return true;
    float gain = 0, pan = 0;
    heard(c, v.side, now, gain, pan);
    s->sample_set(v.id, gain, pan, kGlide);
    return false;
  });
  for (size_t i = 0; i < plan_.sounds.size(); i++) {
    const SoundCue& c = plan_.sounds[i];
    if (c.from_s >= to) break;
    if (c.from_s >= from || (jumped && c.to_s > from)) start(i, now, from, stems);
  }
  last_ = to;
}

}  // namespace ge::movie
