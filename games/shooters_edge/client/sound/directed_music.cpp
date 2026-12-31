// Music a game module directs: directed_music.hpp.
//
// ge:summary Music a game module directs: the worker's decode, two panned voices, the end told once
// ge:keywords directed-music direct_music music-ask ended
// ge:skill audio shooter
// ge:test tests/shooters_edge_directed_music_test.cpp
#include "shooters_edge/client/sound/directed_music.hpp"

#include <algorithm>
#include <utility>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/soundtrack.hpp"

namespace shooters_edge::client {

namespace au = ge::audio;
namespace content = ge::classic::content;

namespace {

constexpr float kCutS = 0.1f;     // a file changed fades on this glide
constexpr float kSteerS = 0.05f;  // a loudness changed, a voice paused

float share(float v) { return std::clamp(v, 0.0f, 1.0f); }

// The file `name` decoded to a channel a side (one channel on both).
bool read_track(const SearchPath& files, const std::string& name, au::Pcm& left, au::Pcm& right) {
  content::MusicSource kind{};
  if (!content::music_source_of(name, &kind)) return false;
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = content::find_file(files, name, store);
  content::Samples s;
  std::string error;
  if (bytes.empty() || !content::decode_music(bytes, kind, &s, &error)) return false;
  if (s.channels < 1 || s.rate <= 0 || s.bits < 4 || s.bits > 32) return false;
  const size_t ch = size_t(s.channels), n = s.data.size() / ch;
  if (n == 0) return false;
  const float scale = 1.0f / float(int64_t{1} << (s.bits - 1));
  left.samples.resize(n);
  right.samples.resize(n);
  for (size_t i = 0; i < n; ++i) {
    left.samples[i] = float(s.data[i * ch]) * scale;
    right.samples[i] = float(s.data[i * ch + (ch > 1 ? 1 : 0)]) * scale;
  }
  left.rate = right.rate = s.rate;
  return true;
}

}  // namespace

void DirectedMusic::ask(const MusicAsk& a, const SearchPath& files) {
  const bool fresh = !directing_ || a.file != want_.file || a.starts != want_.starts ||
                     (done_ && a.loop && !want_.loop);  // ended, and now to go round
  want_ = a;
  files_ = &files;
  directing_ = asked_ = true;
  if (fresh) begin();
}

void DirectedMusic::begin() {
  cut_ = true;
  place_ = 0;
  done_ = ended_ = false;
  if (want_.file.empty()) return;
  if (now_ && now_->file == want_.file) return;                    // from its start again
  if (!jobs_.empty() && jobs_.back()->file == want_.file) return;  // on its way
  auto job = std::make_unique<Job>();
  job->file = want_.file;
  Job* const j = job.get();
  j->worker = std::thread([j, files = files_] {
    auto t = std::make_unique<Track>();
    t->file = j->file;
    if (read_track(*files, j->file, t->left, t->right)) j->track = std::move(t);
    j->done.store(true, std::memory_order_release);
  });
  jobs_.push_back(std::move(job));
}

void DirectedMusic::forget() {
  for (const auto& j : jobs_)
    if (j->worker.joinable()) j->worker.join();
  jobs_.clear();
  directing_ = asked_ = false;
  done_ = ended_ = false;
  want_ = {};
  cut_ = true;  // the voices stop at the next frame: the track is ours, not the search path's
}

bool DirectedMusic::take_ended() { return !covered_ && std::exchange(ended_, false); }

int64_t DirectedMusic::position(const au::Synth& synth) const {
  const int64_t n = now_->left.frames();
  const double played = std::max(0.0, synth.now_s() - started_at_) * now_->left.rate;
  const int64_t at = started_frame_ + int64_t(played);
  return voices_loop_ ? at % n : std::min(at, n);
}

void DirectedMusic::silence(au::Synth& synth, float fade_s) {
  if (left_.valid()) synth.sample_stop(left_, fade_s);
  if (right_.valid()) synth.sample_stop(right_, fade_s);
  left_ = right_ = {};
}

void DirectedMusic::start(au::Synth& synth, int bus) {
  au::SamplePlay p;
  sent_gain_ = share(want_.music) * au::kMusicLevel;
  p.gain = sent_gain_;
  p.loop = want_.loop ? au::Loop::whole : au::Loop::once;
  p.from = place_;
  p.keep = true;
  p.pan = -1;
  left_ = synth.sample(now_->left, p, bus);
  p.pan = 1;
  right_ = synth.sample(now_->right, p, bus);
  started_at_ = synth.now_s();
  started_frame_ = place_;
  voices_loop_ = want_.loop;
}

void DirectedMusic::harvest() {
  for (size_t i = 0; i < jobs_.size();) {
    Job& j = *jobs_[i];
    if (!j.done.load(std::memory_order_acquire)) {
      ++i;
      continue;
    }
    j.worker.join();
    if (i + 1 == jobs_.size() && j.file == want_.file && !now_) {
      now_ = std::move(j.track);
      if (!now_) done_ = ended_ = true;  // nothing to play: over at once
    }
    jobs_.erase(jobs_.begin() + std::ptrdiff_t(i));
  }
}

void DirectedMusic::frame(au::Synth& synth, bool covered, int bus) {
  if (!asked_ && directing_) {  // nobody asked since the last frame: let go
    directing_ = done_ = ended_ = false;
    want_ = {};
    cut_ = true;
  }
  asked_ = false;
  covered_ = covered;
  if (std::exchange(cut_, false)) {
    silence(synth, kCutS);
    if (now_ && now_->file != want_.file) retired_.push_back(std::move(now_));
  }
  harvest();
  const bool heard = directing_ && now_ && !done_ && !covered;
  if (left_.valid() && (!heard || voices_loop_ != want_.loop)) {
    place_ = position(synth);
    silence(synth, kSteerS);
  }
  if (heard && !left_.valid()) {
    start(synth, bus);
  } else if (heard && !voices_loop_ && !synth.sample_live(left_) && !synth.sample_live(right_)) {
    left_ = right_ = {};
    done_ = ended_ = true;
  } else if (const float g = share(want_.music) * au::kMusicLevel; heard && g != sent_gain_) {
    synth.sample_set(left_, g, -1, kSteerS);
    synth.sample_set(right_, g, 1, kSteerS);
    sent_gain_ = g;
  }
  std::erase_if(retired_, [&](const std::unique_ptr<Track>& t) {
    return !synth.reads(t->left) && !synth.reads(t->right);
  });
}

bool direct_music(DirectedMusic& d, au::MusicConsole& level, const GameScreens& screens,
                  MusicHear hear, const SearchPath& files) {
  hear.ended = d.take_ended();
  for (const auto& s : screens) {
    MusicAsk a;
    if (!s->direct_music(hear, a)) continue;
    if (!d.directing()) au::play_level_named(level, "");  // the level's own track put away
    d.ask(a, files);
    return true;
  }
  return false;
}

void directed_music_frame(DirectedMusic& d, const au::MusicConsole& player, au::Synth& synth) {
  d.frame(synth, !player.enabled || player.held || !player.player.playing().empty(),
          player.player.bus());
}

}  // namespace shooters_edge::client
