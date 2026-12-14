// A recording filmed (film_run.hpp): the reads, the pictures, the sound and the two outputs.
//
// ge:summary A recording filmed: reads, pictures, sound on its sample, the GIF or the video
// ge:keywords replay film video gif export recording sound highlight
// ge:skill replay
// ge:test tests/replay_film_run_test.cpp
#include "replay/film_run.hpp"

#include <cstdio>
#include <fstream>
#include <limits>
#include <optional>

#include "audio/voice.hpp"
#include "capture/av_export.hpp"
#include "lab/gif.hpp"

namespace ge::replay {

namespace {

std::string nothing_to_film(double from_s, double length_s) {
  char line[200];
  std::snprintf(line, sizeof line,
                "Nothing to film from %g s: the recording is %g s long. Pick a start inside it.",
                from_s, length_s);
  return line;
}

bool write_file(const std::string& path, const std::vector<uint8_t>& bytes, std::string& error) {
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
  if (out) return true;
  error = "Could not write the GIF to " + path + ".";
  return false;
}

class Film {
 public:
  Film(const FilmOptions& o, const FilmHooks& h, audio::Synth* synth, FilmReport& r)
      : ask_(o), hooks_(h), report_(r), gif_(films_gif(o)), synth_(gif_ ? nullptr : synth) {
    from_ = std::max(0.0, o.clip.from_s);
    most_ = o.clip.most_s;
  }

  bool run(std::string& error, std::vector<uint8_t>* memory) {
    const bool ready =
        (gif_ || open_video(error)) && (ask_.clip.highlight <= 0 || pick_highlight(error));
    if (!ready || !film_pictures(error)) return false;
    report_.clip_from_s = from_;
    report_.seconds = static_cast<double>(report_.pictures) / ask_.shape.rate;
    report_.clip_to_s = report_.seconds + from_;
    return finish(error, memory);
  }

 private:
  bool heard() const { return synth_ != nullptr && ask_.looks.sound; }

  bool open_video(std::string& error) {
    capture::AvExportOptions v;
    v.file = ask_.out.file;
    v.container = ask_.out.container;
    v.codec = ask_.out.codec;
    v.crf = ask_.out.quality;
    v.width = ask_.shape.width;
    v.height = ask_.shape.height;
    v.fps = ask_.shape.rate;
    v.synth = heard() ? synth_ : nullptr;
    return encoder_.open(v, error);
  }

  bool read_one(std::string& error) {
    if (hooks_.before_read) hooks_.before_read();
    FrameRead got = hooks_.read();
    if (got.outcome == FrameOutcome::failed) {
      error = std::move(got.error);
      return false;
    }
    if (got.outcome == FrameOutcome::ended) {
      ended_ = true;
      return true;
    }
    const bool level = got.outcome == FrameOutcome::new_level;
    if (level) {
      ++report_.levels;
      if (hooks_.load_level && !hooks_.load_level(error)) return false;
    }
    const double moved = clock_.read(got.own_s, level);
    report_.frames_read = clock_.reads();
    if (heard()) sound_frame(moved);
    return true;
  }

  void sound_frame(double moved) {
    const FrameSounds frame{moved, ask_.effects_gain, ask_.voices_gain};
    if (hooks_.lasting) hooks_.lasting(frame.step_s);
    // The synth catches up to this frame's sample first, so its sounds start exactly there; a
    // frame before the clip starts none.
    const int64_t sample = film_sample(clock_.at(), from_, audio::kRate);
    if (sample < 0 || from_ > clock_.at()) return;
    encoder_.sound_to(sample);
    if (hooks_.sounds) hooks_.sounds(frame, report_.sound);
  }

  // Picture `k`'s place on the timeline, or nothing once the clip's length is spent.
  std::optional<double> due(int64_t k) const {
    const double t = picture_time(from_, k, ask_.shape.rate);
    if (most_ > 0 && t >= from_ + most_) return std::nullopt;
    return t;
  }

  bool film_pictures(std::string& error) {
    for (int64_t k = 0;; ++k) {
      const std::optional<double> at = due(k);
      if (!at.has_value()) return true;
      if (!read_until(*at, error)) return false;
      if (ended_) return true;
      if (!take(k, *at, error)) return false;
    }
  }

  bool read_until(double at, std::string& error) {
    while (!ended_ && clock_.at() < at) {
      if (!read_one(error)) return false;
    }
    return true;
  }

  bool pick_highlight(std::string& error) {
    from_ = std::numeric_limits<double>::infinity();  // nothing is heard until it is known
    if (!read_one(error)) return false;
    const std::vector<Highlight> list =
        hooks_.highlights ? hooks_.highlights() : std::vector<Highlight>{};
    const auto wanted = static_cast<size_t>(ask_.clip.highlight);
    if (wanted > list.size()) {
      char line[200];
      std::snprintf(line, sizeof line, "There is no highlight %zu: the recording has %zu for %s.",
                    wanted, list.size(), hooks_.highlights_whose.c_str());
      error = line;
      return false;
    }
    const Highlight& h = list[wanted - 1];
    from_ = std::max(0.0, h.from_s);
    most_ = h.to_s - h.from_s;
    report_.highlight_words = h.text;
    return true;
  }

  bool take(int64_t k, double at, std::string& error) {
    const FilmPicture ask{
        k,    at, clock_.at() - at, 1.0 / ask_.shape.rate, ask_.looks.between, ask_.looks.curve,
        from_};
    lab::Picture p = lab::create_picture(ask_.shape.width, ask_.shape.height, {0, 0, 0, 255});
    if (!hooks_.draw(ask, p, error)) return false;
    if (gif_) {
      shrunk_.push_back(lab::shrink(p, ask_.gif_columns));
    } else if (!encoder_.frame(p, error)) {
      return false;
    }
    if (hooks_.took) hooks_.took(ask, p);
    ++report_.pictures;
    return true;
  }

  // What the run made, whichever output it was.
  struct Made {
    std::vector<uint8_t> held;  // kept for memory, or a GIF still to be written
    int64_t size{0};
    std::string kind, coding;
  };

  std::optional<Made> from_encoder(std::string& error) {
    if (!encoder_.close(error)) return std::nullopt;
    Made m{{},
           encoder_.bytes(),
           std::string(encoder_.doc_type()),
           std::string(encoder_.video_codec())};
    if (ask_.out.file.empty()) m.held = encoder_.memory();
    return m;
  }

  std::optional<Made> from_shrunk(std::string& error) {
    std::optional<Made> m;
    if (shrunk_.empty()) {
      error = nothing_to_film(from_, clock_.at());
    } else {
      m.emplace(Made{{}, 0, "gif", "gif"});
      m->held = lab::encode_gif_frames(shrunk_, gif_frame_hundredths(ask_.shape.rate));
      m->size = static_cast<int64_t>(m->held.size());
    }
    return m;
  }

  bool finish(std::string& error, std::vector<uint8_t>* memory) {
    std::optional<Made> made = gif_ ? from_shrunk(error) : from_encoder(error);
    if (!made.has_value()) return false;
    report_.bytes = made->size;
    report_.container = std::move(made->kind);
    report_.codec = std::move(made->coding);
    if (!ask_.out.file.empty()) return !gif_ || write_file(ask_.out.file, made->held, error);
    if (memory != nullptr) *memory = std::move(made->held);
    return true;
  }

  const FilmOptions& ask_;
  const FilmHooks& hooks_;
  FilmReport& report_;
  bool gif_;
  audio::Synth* synth_;
  double from_{0};
  double most_{0};
  bool ended_{false};
  FilmTimeline clock_;
  capture::AvExport encoder_;
  std::vector<lab::Picture> shrunk_;
};

}  // namespace

bool film_recording(const FilmOptions& o, const FilmHooks& hooks, audio::Synth* synth,
                    FilmReport& report, std::string& error, std::vector<uint8_t>* memory) {
  if (std::string why = film_refusal(o); !why.empty()) {
    error = std::move(why);
    return false;
  }
  if (!hooks.read || !hooks.draw) {
    error = "A recording is filmed with a frame reader and a drawing call; one was not given.";
    return false;
  }
  Film film(o, hooks, synth, report);
  return film.run(error, memory);
}

}  // namespace ge::replay
