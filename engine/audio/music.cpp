// Music played from its files as they are read: see music.hpp.
//
// THE THREADS. A `Track` is the file being read: its decoder, where it is, the ring it fills. Its
// lock is held for one piece at a time (`kPiece` frames, well under a millisecond), by the
// reader's thread or by `frame`. Opening a file, which may take long, is the reader's alone and
// holds no lock: `ready` says when it is done.
//
// ge:summary The music player: the reader's thread, the pump that resamples and loops, the fades
// ge:keywords music soundtrack player decode worker pause resume fade pump resample catmull-rom
// ge:skill audio
// ge:test tests/audio_music_test.cpp
#include "audio/music.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <span>
#include <thread>
#include <utility>

#include "audio/sound_file.hpp"
#include "audio/voice.hpp"

namespace ge::audio {

namespace {

constexpr float kFadeS = 0.1f;      // a track changed or stopped fades on this glide
constexpr double kFadedS = 0.75;    // and is gone by then
constexpr int kRingFrames = 65536;  // queued at most, 1.4 s
constexpr int kPiece = 1024;        // frames decoded, and frames fed, at a time
constexpr auto kLook = std::chrono::milliseconds(100);  // how often the reader tops the ring up

}  // namespace

struct MusicPlayer::Track {
  // Set before the reader has it, or by the reader before `ready`.
  std::string name;
  core::FileBytes bytes;
  bool given = false;                  // the bytes came with the ask
  std::shared_ptr<const FmBank> bank;  // for a song
  FmCard card;
  std::unique_ptr<SoundStream> file;
  std::string error;
  std::atomic<bool> ready{false};
  std::atomic<bool> ended{false};  // everything there is has been fed; written under the lock

  std::mutex lock;  // for all below
  std::shared_ptr<StreamRing> ring;
  bool loop = false;
  // Reading: the piece decoded, left and right, and where in the file it ends.
  std::vector<float> raw, piece;
  int piece_at = 0, piece_frames = 0;
  int64_t at = 0;
  int past = 0;  // silent frames read past the end: the curve below leaves through them
  // The curve through four frames, as a sampled voice reads a recording (sample_voice.cpp).
  std::array<std::array<float, 2>, 4> taps{};
  bool primed = false;
  uint32_t part = 0;  // between the second and the third, in 2^-32
  uint64_t step = 0;

  void open() {
    if (!given && !core::share_file(name, bytes)) {
      error = name +
              ": the music file could not be opened; next: check that it is there, "
              "or take the game in again";
      return;
    }
    const std::span<const uint8_t> all{bytes.data(), bytes.size()};
    file = song_format(all) == SongFormat::none ? open_sound(all, name, &error) : open_song(all);
    if (!file) return;
    const SoundInfo& info = file->info();
    step = (static_cast<uint64_t>(info.rate) << 32) / static_cast<uint64_t>(kRate);
    raw.resize(static_cast<size_t>(kPiece) * static_cast<size_t>(info.channels));
    piece.resize(size_t{kPiece} * 2);
  }

  std::unique_ptr<SoundStream> open_song(std::span<const uint8_t> all) {
    Song song;
    if (!read_song(all, name, &song, &error)) return nullptr;
    if (bank) return open_fm_song(std::move(song), bank, card);
    error = name +
            ": a song needs instruments to play it and none were given; next: call "
            "MusicPlayer::instruments with the game's bank (read_fm_bank) before it is played";
    return nullptr;
  }

  // The file's next frame, going round where it loops.
  std::array<float, 2> next() {
    for (int tries = 0; piece_at == piece_frames; tries++) {
      const SoundInfo& info = file->info();
      const bool inner = loop && info.loop_start >= 0;
      const int64_t end = inner ? info.loop_end : info.frames;
      const auto want = static_cast<int>(std::clamp<int64_t>(end - at, 0, kPiece));
      const int n = want > 0 ? file->read(raw.data(), want) : 0;
      piece_at = 0;
      piece_frames = n;
      at += n;
      if (n > 0) {
        to_stereo(info, raw.data(), n, piece.data());
        break;
      }
      // At the end (or where a damaged file stops): round again, unless nothing came of that.
      const int64_t start = inner ? info.loop_start : 0;
      if (!loop || tries > 0 || !file->seek(start)) {
        past++;
        return {0, 0};
      }
      at = start;
    }
    const auto k = static_cast<size_t>(piece_at++) * 2;
    return {piece[k], piece[k + 1]};
  }

  // Feed the ring until it holds `frames`. Under the lock.
  void pump(int frames) {
    std::array<float, size_t{kPiece} * 2> out;
    while (ring && !ended) {
      const int n = std::min({frames - ring->queued(), ring->room(), kPiece});
      if (n <= 0) return;
      if (!primed) {
        taps[1] = next(), taps[2] = next(), taps[3] = next();
        primed = true;
      }
      int made = 0;
      for (; made < n && past < 3; made++) {  // three frames past the end: the last has gone by
        const float t = static_cast<float>(part) * (1.0f / 4294967296.0f);
        for (size_t c = 0; c < 2; c++) {
          const float a = taps[0][c], b = taps[1][c], d = taps[2][c], e = taps[3][c];
          out[static_cast<size_t>(made) * 2 + c] =
              b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
        }
        const uint64_t to = part + step;
        part = static_cast<uint32_t>(to);
        for (uint64_t k = to >> 32; k > 0; k--) {
          taps[0] = taps[1], taps[1] = taps[2], taps[2] = taps[3];
          taps[3] = next();
        }
      }
      ring->feed(out.data(), made);
      ended = made < n;
    }
  }
};

struct MusicPlayer::Reader {
  std::mutex lock;
  std::condition_variable wake;
  std::shared_ptr<Track> track;  // the one wanted
  bool quit = false;
  std::thread thread;

  void run() {
    std::unique_lock hold(lock);
    while (!quit) {
      const std::shared_ptr<Track> t = track;
      if (!t) {
        wake.wait(hold);
        continue;
      }
      hold.unlock();
      if (!t->ready.load(std::memory_order_acquire)) {
        t->open();
        t->ready.store(true, std::memory_order_release);
      }
      // A piece at a time, so `frame` never waits for more than one.
      for (bool more = true; more;) {
        const std::lock_guard piece(t->lock);
        const int queued = t->ring ? t->ring->queued() : kRingFrames;
        more = queued < kRingFrames - kPiece && !t->ended;
        if (more) t->pump(queued + kPiece);
      }
      hold.lock();
      if (!quit && track == t) wake.wait_for(hold, kLook);
    }
  }
  void want(std::shared_ptr<Track> t) {
    {
      const std::lock_guard hold(lock);
      track = std::move(t);
      if (!thread.joinable()) thread = std::thread([this] { run(); });
    }
    wake.notify_one();
  }
};

MusicPlayer::MusicPlayer() : reader_(std::make_unique<Reader>()) {}

MusicPlayer::~MusicPlayer() {
  {
    const std::lock_guard hold(reader_->lock);
    reader_->quit = true;
  }
  reader_->wake.notify_one();
  if (reader_->thread.joinable()) reader_->thread.join();
}

bool MusicPlayer::sounding() const { return now_ && now_->ready.load(std::memory_order_acquire); }

// The track playing is no longer wanted: its stream is the next `frame`'s to fade.
void MusicPlayer::let_go() {
  if (now_) {
    const std::lock_guard hold(now_->lock);
    now_->ring = nullptr;  // fed no more: what is queued outlasts the fade
  }
  now_ = nullptr;
  if (stream_.valid()) old_ = std::exchange(stream_, {});
}

void MusicPlayer::ask(const std::string& name, core::FileBytes bytes, bool given, bool loop) {
  const bool same = name == want_ && now_;
  loop_ = loop;
  if (same) {  // asked again while it plays (a level restarted): it carries on
    {
      const std::lock_guard hold(now_->lock);
      now_->loop = loop;
      if (loop) now_->ended = false, now_->past = 0;
    }
    resume();
    return;
  }
  let_go();
  want_ = name;
  paused_ = held_ = false;
  now_ = std::make_shared<Track>();
  now_->name = name;
  now_->bytes = std::move(bytes);
  now_->given = given;
  now_->loop = loop;
  now_->bank = bank_;
  now_->card = card_;
  reader_->want(now_);
}

void MusicPlayer::play(const std::string& path, bool loop) { ask(path, {}, false, loop); }

void MusicPlayer::play(const std::string& name, core::FileBytes bytes, bool loop) {
  ask(name, std::move(bytes), true, loop);
}

void MusicPlayer::instruments(std::shared_ptr<const FmBank> bank, const FmCard& card) {
  bank_ = std::move(bank);
  card_ = card;
}

void MusicPlayer::stop() {
  want_.clear();
  paused_ = false;
  let_go();
  const std::lock_guard hold(reader_->lock);
  reader_->track = nullptr;
}

void MusicPlayer::pause() {
  if (!want_.empty()) paused_ = true;
}

void MusicPlayer::resume() { paused_ = false; }

std::string MusicPlayer::take_error() { return std::exchange(error_, {}); }

void MusicPlayer::frame(Synth& synth) {
  if (old_.valid()) {  // another track asked, or stop
    synth.hold(old_, false, kFadeS);
    synth.steer(old_, 0, 0, kFadeS);
    fading_.push_back({std::exchange(old_, {}), synth.now_s() + kFadedS});
  }
  std::erase_if(fading_, [&](const Fading& f) {
    if (synth.now_s() < f.until) return false;
    synth.stop(f.stream);
    return true;
  });
  if (!sounding()) return;
  if (!now_->file) {
    error_ = now_->error;
    stop();
    return;
  }
  if (!stream_.valid()) {
    if (paused_) return;  // opened while paused: it starts when it is resumed
    stream_ = synth.stream({.bus = bus_, .stereo = true, .frames = kRingFrames});
    if (!stream_.valid()) return;  // every one in use: the next frame asks again
    synth.steer(stream_, gain_ * kMusicLevel, 0, 0);
    sent_gain_ = gain_;
    held_ = false;
    const std::lock_guard hold(now_->lock);
    now_->ring = synth.ring(stream_);
  }
  if (synth.queued(stream_) < kMusicLeadFrames) {  // else the reader is well ahead: no wait for it
    const std::lock_guard hold(now_->lock);
    now_->pump(kMusicLeadFrames);
  }
  const bool ended = now_->ended && synth.queued(stream_) == 0;
  if (paused_ != held_) {
    held_ = paused_;
    synth.hold(stream_, held_, 0.01f);
  }
  if (gain_ != sent_gain_) {
    synth.steer(stream_, gain_ * kMusicLevel, 0, 0.05f);
    sent_gain_ = gain_;
  }
  if (ended) stop();  // played to its end: done
}

}  // namespace ge::audio
