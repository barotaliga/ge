// The film saved, a picture a call (film.hpp).
//
// ge:summary The upload and editor films stepped: moment, picture, words, sound up to the next
// ge:keywords movie save-film read_film_size upload editor disk-room stems srt
// ge:skill movie replay
// ge:test tests/movie_film_test.cpp
#include "movie/film.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

#include "audio/voice.hpp"
#include "console/cvar.hpp"
#include "movie/words.hpp"

namespace ge::movie {
namespace {

namespace fs = std::filesystem;

constexpr int kUploadSound = 384000;  // bits a second
constexpr double kUploadBits = 0.15;  // a pixel, for the room it is expected to take
constexpr double kKeySeconds = 0.5;
constexpr double kJustBefore = 1e-3;
constexpr int64_t kRoomLeft = int64_t{1} << 30;

fs::path path_of(const std::string& s) { return {std::u8string(s.begin(), s.end())}; }

bool take_number(std::string_view& s, double& out) {
  size_t n = !s.empty() && s.front() == '-' ? 1 : 0;
  while (n < s.size() && ((s[n] >= '0' && s[n] <= '9') || s[n] == '.')) n++;
  if (!console::parse_number(s.substr(0, n), out)) return false;
  s.remove_prefix(n);
  return true;
}

}  // namespace

bool read_film_kind(std::string_view word, FilmOptions& o) {
  o.prores.reset();
  if (word == "prores" || word == "prores422hq") o.prores = capture::ProRes::k422Hq;
  if (word == "prores422") o.prores = capture::ProRes::k422;
  if (word == "prores4444") o.prores = capture::ProRes::k4444;
  const bool editor = o.prores || word == "editor" || word == "lossless";
  if (editor || word == "upload") o.kind = editor ? FilmKind::editor : FilmKind::upload;
  return editor || word == "upload";
}

bool read_film_size(std::string_view word, FilmOptions& o) {
  if (word == "rough") word = "640x360@30";  // to see how it goes
  if (word == "upright" || word == "phone") word = "1080x1920@60";
  if (word == "upright30") word = "1080x1920@30";
  double a = 0, b = 0, fps = 0;
  if (!take_number(word, a) || word.empty()) return false;
  const char kind = word[0];
  word.remove_prefix(1);
  int w = 0, h = 0;
  if (kind == 'k' || kind == 'K') {
    if (a != 4 && a != 8) return false;
    h = a == 4 ? 2160 : 4320;
    w = h * 16 / 9;
  } else if (kind == 'p') {
    h = static_cast<int>(a);
    w = h * 16 / 9;
  } else if (kind == 'x') {
    if (!take_number(word, b)) return false;
    w = static_cast<int>(a);
    h = static_cast<int>(b);
    if (!word.empty() && word[0] != '@') return false;
  } else {
    return false;
  }
  if (!word.empty() && word[0] == '@') word.remove_prefix(1);
  if (!word.empty() && (!take_number(word, fps) || !word.empty() || !(fps >= 1 && fps <= 240)))
    return false;
  w += w % 2, h += h % 2;  // the encoders take pairs
  if (w < 16 || h < 16 || w > 8192 || h > 8192) return false;
  o.width = w;
  o.height = h;
  if (fps > 0) o.fps = fps;
  return true;
}

capture::EditorMovOptions SaveFilm::editor_options() const {
  capture::EditorMovOptions o;
  o.width = opt_.width;
  o.height = opt_.height;
  o.fps = opt_.fps;
  o.rate = audio::kRate;
  o.stems = {"Voices", "Effects", "Music"};
  o.prores = opt_.prores;
  return o;
}

int64_t SaveFilm::expected_bytes() const {
  const double seconds = static_cast<double>(frames_) / opt_.fps;
  if (opt_.kind == FilmKind::editor) return capture::editor_mov_bytes(editor_options(), seconds);
  const double bits = double(opt_.width) * opt_.height * opt_.fps * kUploadBits + kUploadSound;
  return static_cast<int64_t>(seconds * bits / 8);
}

Stems SaveFilm::stems() {
  audio::Synth* first = synths_[0].get();
  if (synths_.size() == 1) return {first, first, first};
  return {first, synths_[1].get(), synths_[2].get()};
}

const std::vector<uint8_t>& SaveFilm::memory() const {
  return editor_ ? editor_->bytes() : upload_->memory();
}

bool SaveFilm::open(const Plan& plan, FilmOptions o, FilmHooks hooks, std::string& error) {
  plan_ = &plan;
  opt_ = std::move(o);
  hooks_ = std::move(hooks);
  if (opt_.to < 0 || opt_.to > plan.seconds) opt_.to = plan.seconds;
  frame_ = 0;
  frames_ = static_cast<int64_t>(std::llround((opt_.to - opt_.from) * opt_.fps));
  if (!hooks_.draw || !(opt_.from >= 0) || frames_ <= 0) {
    error = "nothing of the film lies between those times";
    return false;
  }
  const bool editor = opt_.kind == FilmKind::editor;
  if (!opt_.file.empty()) {
    std::error_code ec;
    const fs::path folder = path_of(opt_.file).parent_path();
    const fs::space_info room = fs::space(folder.empty() ? fs::path(".") : folder, ec);
    const int64_t takes = expected_bytes() + kRoomLeft;
    if (!ec && static_cast<int64_t>(room.available) < takes) {
      const auto gb = [](double bytes) {
        return std::to_string(static_cast<int64_t>(std::ceil(bytes / 1e9)));
      };
      error = "the film would take about " + gb(double(takes)) + " GB and the disk has " +
              gb(double(room.available)) + " GB free";
      return false;
    }
  }
  track_ = std::make_unique<Soundtrack>(plan, hooks_.read);
  art_.load(plan.script, hooks_.read, hooks_.letters);
  missing_ = track_->missing();
  missing_.insert(missing_.end(), art_.missing().begin(), art_.missing().end());
  held_ = {};
  synths_.clear();
  for (uint32_t i = 0; i < (editor ? 3u : 1u); i++)
    synths_.push_back(std::make_unique<audio::Synth>(i + 1));
  if (editor) {
    editor_ = std::make_unique<capture::EditorMov>();
    return editor_->open(opt_.file, editor_options(), error);
  }
  capture::AvExportOptions a;
  a.file = opt_.file;
  a.width = opt_.width;
  a.height = opt_.height;
  a.fps = opt_.fps;
  a.synth = synths_[0].get();
  a.codec = opt_.codec;
  a.container = "mp4";
  a.crf = 24;
  a.key_seconds = kKeySeconds;
  a.audio_bitrate = kUploadSound;
  a.edit_list = false;
  a.whole = true;
  a.aac = true;
  upload_ = std::make_unique<capture::AvExport>();
  return upload_->open(a, error);
}

bool draw_moment(const Moment& m, const FilmHooks& hooks, const Over& over, lab::Picture& picture,
                 std::string& error) {
  const bool empty_page = m.page && m.actors.empty();  // draw_over fills it
  if (!empty_page && !hooks.draw(m, picture, error)) {
    if (error.empty()) error = "the game drew no picture";
    return false;
  }
  draw_over(m, picture, over);
  return true;
}

bool drawn_before(const Plan& plan, double t, const FilmHooks& hooks, const Over& over, int width,
                  int height, ui::Image& held, std::string& error) {
  held = {};
  if (moment_at(plan, t).join.turn < Turn::dissolve) return true;
  double from = 0;
  for (const Join& j : plan.joins)
    if (j.at_s <= t) from = j.at_s;
  lab::Picture before = lab::create_picture(width, height, {0, 0, 0});
  const Moment last = moment_at(plan, std::max(0.0, from - kJustBefore));
  if (!draw_moment(last, hooks, {over.words, over.art, nullptr}, before, error)) return false;
  held.width = width;
  held.height = height;
  held.rgba = std::move(before.rgba);
  return true;
}

bool SaveFilm::next(std::string& error) {
  if (finished()) return true;
  const auto at = [&](int64_t k) { return opt_.from + static_cast<double>(k) / opt_.fps; };
  const double from = at(frame_), to = at(frame_ + 1);
  const Moment now = moment_at(*plan_, from);
  picture_.width = opt_.width;
  picture_.height = opt_.height;
  picture_.rgba.resize(size_t(opt_.width) * size_t(opt_.height) * 4);
  if (now.join.turn >= Turn::dissolve) {
    // The first picture of the scene coming in: what is in `picture_` is the last one's.
    if (held_.empty() && frame_ > 0) {
      held_.width = opt_.width;
      held_.height = opt_.height;
      held_.rgba = picture_.rgba;
    }
  } else {
    held_ = {};
  }
  const Over over{opt_.words.value_or(opt_.kind == FilmKind::upload), &art_, &held_};
  if (frame_ == 0 &&
      !drawn_before(*plan_, from, hooks_, over, opt_.width, opt_.height, held_, error))
    return false;
  if (!draw_moment(now, hooks_, over, picture_, error)) return false;
  const Stems s = stems();
  track_->play(now, from, to, s);
  if (hooks_.sounds) hooks_.sounds(now, from, to, *s.effects);
  frame_++;
  if (upload_) return upload_->frame(picture_, error);  // which renders the sound under it
  if (!editor_->frame(picture_, error)) return false;
  const int64_t n = capture::frame_sample(frame_, opt_.fps, audio::kRate) -
                    capture::frame_sample(frame_ - 1, opt_.fps, audio::kRate);
  samples_.resize(static_cast<size_t>(n) * 2);
  for (size_t i = 0; i < synths_.size(); i++) {
    synths_[i]->render(samples_.data(), static_cast<int>(n));
    if (!editor_->sound(i, samples_, error)) return false;
  }
  return true;
}

bool SaveFilm::close(std::string& error) {
  srt_.clear();
  if (!upload_ && !editor_) return true;
  if (!(upload_ ? upload_->close(error) : editor_->close(error))) return false;
  if (opt_.kind != FilmKind::editor || opt_.file.empty()) return true;
  const std::string text =
      srt_text(*plan_, opt_.from, opt_.from + static_cast<double>(frame_) / opt_.fps);
  if (text.empty()) return true;
  fs::path beside = path_of(opt_.file);
  beside.replace_extension(".srt");
  std::ofstream out(beside, std::ios::binary | std::ios::trunc);
  out << text;
  out.close();
  if (!out) {
    error = "the video is whole, but its words could not be written beside it";
    return false;
  }
  const auto u8 = beside.u8string();
  srt_.assign(u8.begin(), u8.end());
  return true;
}

}  // namespace ge::movie
