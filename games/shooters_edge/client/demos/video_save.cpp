// Videos saved from the game by its own program beside the window (video_save.hpp).
//
// ge:summary VideoSaver: the program started, its log read, the file named, one after another
// ge:keywords video_save video-saver spawn_detached process_stop progress part-file video_moment
// ge:skill replay shooter
// ge:test tests/shooters_edge_video_save_test.cpp
#include "shooters_edge/client/demos/video_save.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "capture/phone.hpp"
#include "replay/highlights.hpp"
#include "server/process.hpp"

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace gs = ge::server;

namespace {

constexpr double kLookS = 0.25;
constexpr double kBeforeS = 10, kAfterS = 5;
constexpr std::string_view kSays = "video: ";
constexpr std::string_view kPart = ".video-";

std::string seconds(double s) {
  char b[32];
  std::snprintf(b, sizeof b, "%.3f", s);
  return b;
}

// "0:42", "12:05".
std::string clock_words(double s) {
  const auto t = static_cast<long long>(std::floor(std::max(0.0, s) + 0.5));
  char b[32];
  std::snprintf(b, sizeof b, "%lld:%02lld", t / 60, t % 60);
  return b;
}

std::string left_words(double s) {
  if (s < 50) return "less than a minute left";
  const auto m = static_cast<long long>(std::ceil(s / 60 - 0.2));
  return "about " + std::to_string(std::max(1LL, m)) + (m <= 1 ? " minute left" : " minutes left");
}

// A recording's name without its folders and extensions ("a.mvd.gz" is "a").
std::string demo_stem(const std::string& demo) {
  std::string name = fs::path(demo).filename().string();
  if (name.empty()) name = demo;
  for (int i = 0; i < 2; i++) {
    const size_t dot = name.find_last_of('.');
    // An extension is short and starts with a letter: "koff_203.187" keeps its scores.
    if (dot == std::string::npos || dot == 0 || name.size() - dot > 6 || dot + 1 >= name.size() ||
        (name[dot + 1] >= '0' && name[dot + 1] <= '9' && !name.ends_with(".7z")))
      break;
    name.resize(dot);
  }
  return name;
}

bool whole(const VideoAsk& a) { return a.to_s <= 0; }

constexpr std::string_view kUpright = "-upright";  // the end of an upright video's name

}  // namespace

long this_process() {
#ifdef _WIN32
  return static_cast<long>(_getpid());
#else
  return static_cast<long>(getpid());
#endif
}

std::string video_line(const VideoLine& l) {
  std::string out(kSays);
  switch (l.kind) {
    case VideoLine::Kind::none:
      return {};
    case VideoLine::Kind::at:
      return out + "at " + seconds(l.at_s) + " of " + seconds(l.of_s);
    case VideoLine::Kind::saved:
      return out + "saved " + l.words;
    case VideoLine::Kind::failed:
      return out + "failed " + l.words;
  }
  return {};
}

VideoLine read_video_line(std::string_view line) {
  VideoLine l;
  while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.remove_suffix(1);
  const size_t at = line.find(kSays);  // the terminal's own mark may stand before it
  if (at == std::string_view::npos) return l;
  line.remove_prefix(at + kSays.size());
  const auto rest = [&](std::string_view word) {
    return std::string(line.substr(std::min(line.size(), word.size())));
  };
  if (line.starts_with("at ")) {
    const std::string words = rest("at ");
    char* end = nullptr;
    l.at_s = std::strtod(words.c_str(), &end);
    if (end == nullptr || !std::string_view(end).starts_with(" of ")) return l;
    l.of_s = std::strtod(end + 4, nullptr);
    l.kind = VideoLine::Kind::at;
  } else if (line.starts_with("saved ")) {
    l.words = rest("saved ");
    l.kind = VideoLine::Kind::saved;
  } else if (line.starts_with("failed ")) {
    l.words = rest("failed ");
    l.kind = VideoLine::Kind::failed;
  }
  return l;
}

std::vector<std::string> program_args(const VideoPlace& place, const std::vector<std::string>& job,
                                      long beside) {
  std::vector<std::string> argv = {
      place.program.empty() ? gs::program_path(gs::self_dir(nullptr), "se") : place.program};
  if (!place.folder.empty()) argv.insert(argv.end(), {"-game", place.folder});
  argv.insert(argv.end(), job.begin(), job.end());
  argv.push_back("--beside=" + std::to_string(beside));
  if (!place.home.empty()) argv.insert(argv.end(), {"+set", "fs_homedir", place.home});
  if (!place.game.empty()) {
    argv.insert(argv.end(), {"+set", "fs_basegame", place.game});
    if (!place.basedir.empty())
      argv.insert(argv.end(), {"+set", "fs_basedir_" + place.game, place.basedir});
  }
  for (const auto& [set, value] : place.sets) argv.insert(argv.end(), {"+set", set, value});
  return argv;
}

std::vector<std::string> video_args(const VideoAsk& ask, const VideoPlace& place, long beside) {
  std::string name = ask.name.empty() ? demo_stem(ask.demo) : ask.name;
  if (ask.upright) name += kUpright;
  std::vector<std::string> job = {"-demovideo", ask.demo, (fs::path(place.videos) / name).string()};
  if (!whole(ask)) {
    job.push_back("--from=" + seconds(ask.from_s));
    job.push_back("--to=" + seconds(ask.to_s));
  }
  if (ask.upright) job.emplace_back("--size=upright");
  std::vector<std::string> argv = program_args(place, job, beside);
  if (ask.track >= 0) argv.insert(argv.end(), {"+demo_track", std::to_string(ask.track)});
  return argv;
}

std::vector<std::string> upload_notes(const std::string& file, double length_s, bool upright) {
  std::vector<std::string> out;
  if (const std::string longer = ge::capture::phone_limits(length_s); upright && !longer.empty())
    out.push_back(longer);
  if (fs::path(file).extension() == ".webm") {
    const std::string stem = file.substr(0, file.size() - 5);
    out.push_back("ffmpeg makes one that every phone plays" +
                  std::string(upright ? " and Instagram and TikTok take" : "") + ":\nffmpeg -i \"" +
                  file +
                  "\" -c:v libx264 -crf 18 -maxrate 24M -bufsize 48M -pix_fmt yuv420p -c:a aac "
                  "-b:a 320k -movflags +faststart \"" +
                  stem + "-phone.mp4\"");
  }
  return out;
}

fs::path video_file(const fs::path& folder, const std::string& name, std::string_view ext) {
  std::error_code ec;
  for (int n = 1;; n++) {
    fs::path p = folder / (name + (n > 1 ? "-" + std::to_string(n) : "") + "." + std::string(ext));
    if (!fs::exists(p, ec)) return p;
  }
}

fs::path video_part(const fs::path& folder, long pid, std::string_view ext) {
  return folder / (std::string(kPart) + std::to_string(pid) + ".part." + std::string(ext));
}

void drop_old_parts(const fs::path& folder) {
  std::error_code ec;
  std::vector<fs::path> old;
  for (fs::directory_iterator it(folder, ec), last; !ec && it != last; it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (!name.starts_with(kPart) || name.find(".part.") == std::string::npos) continue;
    if (!gs::process_alive(std::atol(name.c_str() + kPart.size()))) old.push_back(it->path());
  }
  for (const fs::path& p : old) fs::remove(p, ec);
}

VideoMoment video_moment(const ge::replay::Highlight* on,
                         std::span<const ge::replay::Highlight> found, double now,
                         double length_s) {
  VideoMoment m{now - kBeforeS, now + kAfterS};
  if (on != nullptr) {
    m = {on->from_s, on->to_s};
  } else {
    for (const ge::replay::Highlight& h : found)
      if (now >= h.from_s && now <= h.to_s) {
        m = {h.from_s, h.to_s};
        break;
      }
  }
  m.from_s = std::max(0.0, m.from_s);
  if (length_s > 0) m.to_s = std::min(m.to_s, length_s);
  m.to_s = std::max(m.to_s, m.from_s + 1);
  return m;
}

SavedVideo* VideoSaver::current() {
  for (SavedVideo& v : videos_)
    if (v.state == VideoState::making) return &v;
  return nullptr;
}

std::string VideoSaver::save(VideoAsk ask, const VideoPlace& place) {
  if (!whole(ask)) {
    ask.length_s = ask.to_s - ask.from_s;
    if (ask.name.empty())  // "duel-1m20s"
      ask.name = demo_stem(ask.demo) + "-" + std::to_string(static_cast<int>(ask.from_s) / 60) +
                 "m" + std::to_string(static_cast<int>(ask.from_s) % 60) + "s";
  }
  const bool waits = std::ranges::any_of(videos_, [](const SavedVideo& v) {
    return v.state == VideoState::making || v.state == VideoState::waiting;
  });
  const std::string kind = ask.upright ? "Saving an upright video of " : "Saving a video of ";
  std::string said = whole(ask) ? kind + "the whole demo"
                                : kind + "this moment, from " + clock_words(ask.from_s) + " to " +
                                      clock_words(ask.to_s);
  // The one before it of the same demo is told of no more.
  std::erase_if(videos_, [&](const SavedVideo& v) {
    return (v.state == VideoState::saved || v.state == VideoState::failed) &&
           v.ask.demo == ask.demo && whole(v.ask) == whole(ask);
  });
  videos_.push_back({.ask = std::move(ask), .place = place, .of_s = 0});
  videos_.back().of_s = videos_.back().ask.length_s;
  return said + (waits ? ", after the one being made." : ".");
}

bool VideoSaver::making(std::string_view demo) const {
  return std::ranges::any_of(videos_, [&](const SavedVideo& v) {
    return v.ask.demo == demo && whole(v.ask) &&
           (v.state == VideoState::making || v.state == VideoState::waiting);
  });
}

void VideoSaver::halt(SavedVideo& v) {
  std::error_code ec;
  if (v.state == VideoState::making && pid_ > 0) {
    std::string why;
    gs::process_stop(pid_, 500, why);
    drop_old_parts(v.place.videos);
    fs::remove(log_, ec);
    pid_ = 0;
  }
  if (v.ask.temporary) fs::remove(v.ask.demo, ec);
}

std::string VideoSaver::stop(std::string_view demo) {
  const auto it = std::ranges::find_if(videos_, [&](const SavedVideo& v) {
    return v.ask.demo == demo && whole(v.ask) &&
           (v.state == VideoState::making || v.state == VideoState::waiting);
  });
  if (it == videos_.end()) return {};
  halt(*it);
  videos_.erase(it);
  return "The video is stopped. Nothing of it is kept.";
}

std::string VideoSaver::stop_all() {
  size_t n = 0;
  for (SavedVideo& v : videos_)
    if (v.state == VideoState::making || v.state == VideoState::waiting) {
      halt(v);
      n++;
    }
  std::erase_if(videos_, [](const SavedVideo& v) {
    return v.state == VideoState::making || v.state == VideoState::waiting;
  });
  if (n == 0) return "No video is being saved.";
  return n == 1 ? "The video is stopped. Nothing of it is kept."
                : "The " + std::to_string(n) + " videos are stopped. Nothing of them is kept.";
}

void VideoSaver::end(SavedVideo& v, VideoState state, std::string words,
                     std::vector<std::string>& say) {
  std::error_code ec;
  v.state = state;
  pid_ = 0;
  if (v.ask.temporary) fs::remove(v.ask.demo, ec);
  if (state == VideoState::saved) {
    fs::remove(log_, ec);  // one that failed stays, for whoever looks into why
    v.file = std::move(words);
    say.push_back("The video is saved: " + v.file);
    if (v.ask.upright)  // one made for a phone: what the sites want of it
      for (std::string& note : upload_notes(v.file, v.of_s, true)) say.push_back(std::move(note));
  } else {
    v.why = std::move(words);
    say.push_back("The video of " + demo_stem(v.ask.demo) + " could not be saved. " + v.why);
  }
}

void VideoSaver::begin(SavedVideo& v, double now) {
  std::error_code ec;
  fs::create_directories(v.place.videos, ec);
  drop_old_parts(v.place.videos);
  const fs::path logs = v.place.logs.empty() ? fs::temp_directory_path(ec) : fs::path(v.place.logs);
  fs::create_directories(logs, ec);
  log_ = (logs / ("video-" + std::to_string(this_process()) + ".log")).string();
  fs::remove(log_, ec);
  log_read_ = 0;
  v.since = now;
  std::string why;
  v.state = VideoState::making;
  if (!gs::spawn_detached(video_args(v.ask, v.place, this_process()), "", log_, pid_, why)) {
    pid_ = 0;
    v.why = why;
  }
}

void VideoSaver::read_log(SavedVideo& v, std::vector<std::string>& say) {
  std::ifstream in(log_, std::ios::binary);
  if (!in) return;
  in.seekg(static_cast<std::streamoff>(log_read_));
  const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  for (size_t a = 0; v.state == VideoState::making;) {
    const size_t b = text.find('\n', a);
    if (b == std::string::npos) return;  // a line half written waits for the next look
    VideoLine l = read_video_line(std::string_view(text).substr(a, b - a));
    log_read_ += b + 1 - a;
    a = b + 1;
    switch (l.kind) {
      case VideoLine::Kind::none:
        break;
      case VideoLine::Kind::at:
        v.at_s = l.at_s;
        if (l.of_s > 0) v.of_s = l.of_s;
        break;
      case VideoLine::Kind::saved:
        end(v, VideoState::saved, std::move(l.words), say);
        break;
      case VideoLine::Kind::failed:
        end(v, VideoState::failed, std::move(l.words), say);
        break;
    }
  }
}

std::vector<std::string> VideoSaver::frame(double now) {
  std::vector<std::string> say;
  now_ = now;
  if (videos_.empty() || now < look_) return say;
  look_ = now + kLookS;
  SavedVideo* v = current();
  if (v == nullptr) {
    const auto next = std::ranges::find(videos_, VideoState::waiting, &SavedVideo::state);
    if (next == videos_.end()) return say;
    begin(*next, now);
    if (pid_ == 0) end(*next, VideoState::failed, std::string(next->why), say);
    return say;
  }
  const bool runs = gs::process_alive(pid_);  // asked before its last words are read
  read_log(*v, say);
  if (!runs && v->state == VideoState::making) {
    drop_old_parts(v->place.videos);
    end(*v, VideoState::failed, "It ended early; what it said is in " + log_ + ".", say);
  }
  return say;
}

std::string VideoSaver::words(std::string_view demo) const {
  const SavedVideo *of = nullptr, *made = nullptr;
  for (const SavedVideo& v : videos_) {
    if (v.ask.demo == demo && whole(v.ask)) of = &v;
    if (v.state == VideoState::making) made = &v;
  }
  const bool own = of != nullptr;
  if (!own) of = made;
  if (of == nullptr) return {};
  switch (of->state) {
    case VideoState::waiting:
      return "Its video is made after the one before it. V takes it back.";
    case VideoState::saved:
      return "The video is saved: " + of->file;
    case VideoState::failed:
      return "The video could not be saved. " + of->why;
    case VideoState::making:
      break;
  }
  std::string out = own ? "Saving the video" : "Saving the video of " + demo_stem(of->ask.demo);
  if (of->of_s <= 0) {
    if (of->at_s > 0) out += ": " + clock_words(of->at_s) + " made";
  } else {
    const double share = std::clamp(of->at_s / of->of_s, 0.0, 1.0);
    out += ": " + std::to_string(static_cast<int>(share * 100)) + "%";
    const double spent = now_ - of->since;
    if (share > 0.02 && spent > 5) out += ", " + left_words(spent * (1 - share) / share);
  }
  return out + (own ? ". V stops it." : ".");
}

std::string VideoSaver::saved(std::string_view demo) const {
  for (auto it = videos_.rbegin(); it != videos_.rend(); ++it)
    if (it->ask.demo == demo && it->state == VideoState::saved) return it->file;
  return {};
}

const SavedVideo* VideoSaver::of(std::string_view demo) const {
  const SavedVideo* moment = nullptr;
  for (auto it = videos_.rbegin(); it != videos_.rend(); ++it) {
    if (it->ask.demo != demo) continue;
    if (whole(it->ask)) return &*it;
    if (moment == nullptr && it->state == VideoState::saved) moment = &*it;
  }
  return moment;
}

}  // namespace shooters_edge::client
