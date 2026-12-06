// The screenshot writer's worker: the queue, the name taken by the second, the PNG packed and
// written under a temporary name renamed over.
//
// ge:summary The screenshot writer's worker thread, its queue and the file's name and write
// ge:keywords screenshot worker queue localtime rename temporary png
// ge:skill replay
// ge:test tests/capture_screenshot_test.cpp
#include "capture/screenshot.hpp"

#include <cstdlib>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <utility>

#include "console/console.hpp"
#include "console/cvar.hpp"
#include "core/num_text.hpp"
#include "core/safe_path.hpp"
#include "lab/png.hpp"
#include "lab/raster.hpp"

namespace ge::capture {

namespace fs = std::filesystem;

namespace {

std::tm local_now() {
  const std::time_t now = std::time(nullptr);
  std::tm t{};
#if defined(_WIN32)
  localtime_s(&t, &now);
#else
  localtime_r(&now, &t);
#endif
  return t;
}

std::string megabytes(size_t bytes) {
  return core::num::to_fixed(static_cast<double>(bytes) / (1024.0 * 1024.0), 1) + " MB";
}

}  // namespace

std::string screenshot_stem(std::string_view prefix, const std::tm& t) {
  // Each field at least `digits` wide, zero-padded (no format buffer for a compiler to doubt).
  const auto padded = [](int v, size_t digits) {
    std::string d = std::to_string(v);
    return d.size() < digits ? std::string(digits - d.size(), '0') + d : d;
  };
  return std::string(prefix) + "-" + padded(t.tm_year + 1900, 4) + "-" + padded(t.tm_mon + 1, 2) +
         "-" + padded(t.tm_mday, 2) + "-" + padded(t.tm_hour, 2) + padded(t.tm_min, 2) +
         padded(t.tm_sec, 2);
}

void add_screenshot_cvars(console::Cvars& cvars, ScreenshotSettings& s) {
  cvars.bind(
      {.name = "scr_format",
       .fallback = "jpg",
       .flags = console::kArchive,
       .help = "The screenshot's format.",
       .kind = console::CvarKind::text,
       .values =
           "png: lossless, the largest; jpg: smaller, a little lost (the default); avif: the "
           "smallest, jpg without the encoders; heic: the platform's encoder, avif without it",
       .related = "screenshot scr_quality scr_compression"},
      &s.format);
  cvars.bind({.name = "scr_quality",
              .fallback = "90",
              .flags = console::kArchive,
              .help = "The screenshot's quality for jpg, avif and heic.",
              .kind = console::CvarKind::integer,
              .min = 1,
              .max = 100,
              .values = "1..100: 1 the smallest to 100 the best (90 the default)",
              .related = "scr_format scr_chroma"},
             &s.quality);
  cvars.bind({.name = "scr_chroma",
              .fallback = "444",
              .flags = console::kArchive,
              .help = "A jpg screenshot's colour detail, avif and heic always halving it.",
              .kind = console::CvarKind::integer,
              .min = 420,
              .max = 444,
              .values = "420: halved each way, about a quarter smaller; 444: full, sharp coloured "
                        "text (the default)",
              .related = "scr_quality scr_format"},
             &s.chroma);
  cvars.bind({.name = "scr_folder",
              .fallback = "",
              .flags = console::kArchive,
              .help = "The folder screenshots are kept in: beside the game's own, or anywhere.",
              .kind = console::CvarKind::text,
              .values = "\"\": the game's screenshots folder (the default); NAME: a folder of "
                        "that name in the game's folder; PATH: a whole path (~/Desktop/quake, "
                        "/Volumes/shots)",
              .related = "scr_template screenshot"},
             &s.folder);
  cvars.bind({.name = "scr_template",
              .fallback = "",
              .flags = console::kArchive,
              .help = "The screenshot's file name, its X's numbered.",
              .kind = console::CvarKind::text,
              .values = "\"\": named by the time it was taken (the default); NAME: that name, "
                        "its last run of X's the first free number (shotXXX: shot000, shot001 "
                        "...)",
              .related = "scr_folder"},
             &s.name_template);
  cvars.bind({.name = "scr_compression",
              .fallback = "6",
              .flags = console::kArchive,
              .help = "How hard a png screenshot is packed.",
              .kind = console::CvarKind::integer,
              .min = 0,
              .max = 9,
              .values = "0: stored, the largest and the fastest to write; 1..9: packed (6 the "
                        "default)",
              .related = "scr_format"},
             &s.compression);
}

void add_screenshot_command(console::Console& console, Screenshots& writer,
                            std::string_view where) {
  console.add_command("screenshot",
                      "screenshot [silent] [name]: Saves the next frame to " + std::string(where) +
                          " in scr_format, named by the time or the name you give; silent says "
                          "nothing once it is saved. Bound to F12.",
                      [&writer](console::Console& c, const console::Args& a) {
                        if (a.size() < 2) {
                          writer.request();
                          return;
                        }
                        if (a[1] == "silent") {  // screenshot silent [name]: no line when written
                          std::string why;
                          if (a.size() > 2 && !writer.request(a[2], &why)) {
                            c.print(why);
                            return;
                          }
                          writer.request_silent();
                          return;
                        }
                        std::string why;
                        if (!writer.request(a[1], &why)) c.print(why);
                      });
  add_screenshot_format_commands(console, writer);
}

void add_levelshot_command(console::Console& console, Screenshots& writer,
                           std::function<std::string()> map_name) {
  console.add_command(
      "levelshot", "levelshot: Saves the next frame as the map's picture in the menus.",
      [&writer, map_name = std::move(map_name)](console::Console& c, const console::Args&) {
        std::string why;
        if (!writer.request_levelshot(map_name ? map_name() : std::string(), &why)) c.print(why);
      });
  console.set_related("levelshot", "screenshot");
}

void add_screenshot_format_commands(console::Console& console, Screenshots& writer) {
  // screenshotjpg [name] [quality], screenshotpng [name] [level], screenshottga [name]: the next
  // frame in that format whatever scr_format says (a TGA is written as a PNG, as scr_format tga).
  struct Kind {
    const char* word;
    const char* format;
    const char* usage;
    const char* name;  // the format's name in the help
  };
  static constexpr Kind kKinds[] = {{"screenshotjpg", "jpg", " [name] [quality]", "a JPEG"},
                                    {"screenshotpng", "png", " [name] [compression]", "a PNG"},
                                    {"screenshottga", "tga", " [name]", "a TGA"}};
  for (const Kind& k : kKinds) {
    console.add_command(k.word,
                        std::string(k.word) + k.usage + ": Saves the next frame as " + k.name + ".",
                        [&writer, k](console::Console& c, const console::Args& a) {
                          const size_t most = std::string_view(k.format) == "tga" ? 2 : 3;
                          if (a.size() > most) {
                            c.print(std::string("Usage: ") + k.word + k.usage);
                            return;
                          }
                          int quality = 0;
                          if (a.size() > 2 && std::string_view(k.format) == "jpg")
                            quality = std::atoi(a[2].c_str());
                          if (a.size() < 2) {
                            writer.request();
                          } else {
                            std::string why;
                            if (!writer.request(a[1], &why)) {
                              c.print(why);
                              return;
                            }
                          }
                          writer.request_format(k.format, quality);
                        });
  }
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"screenshotjpg", "screenshot scr_quality"},
      {"screenshotpng", "screenshot scr_compression"},
      {"screenshottga", "screenshot"}};
  for (const auto& [word, related] : kRelated) console.set_related(word, related);
}

StillOptions still_options(const ScreenshotSettings& s, std::string& note) {
  StillOptions o;
  if (s.format == "tga" || s.format == "pcx") {
    o.format = StillFormat::kPng;  // the lossless formats of old, written as the lossless one now
  } else if (!still_format_of(s.format, o.format)) {
    note = "the screenshot format " + s.format + " isn't png, jpg, avif or heic, so it is jpg";
    o.format = StillFormat::kJpg;
  }
  o.quality = s.quality;
  o.subsample = s.chroma != 444;
  o.stored = s.compression <= 0;
  return o;
}

Screenshots::Screenshots(std::string dir, std::string prefix, const ScreenshotSettings* settings)
    : dir_(std::move(dir)), prefix_(std::move(prefix)), settings_(settings) {}

Screenshots::~Screenshots() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    stop_ = true;
  }
  wake_.notify_all();
  if (worker_.joinable()) worker_.join();
}

bool Screenshots::request(std::string name, std::string* why) {
  const fs::path p(name);
  bool bad = name.empty() || p.is_absolute() || name[0] == '/' || name[0] == '\\';
  for (const fs::path& part : p) bad = bad || part == "..";
  if (bad) {
    if (why)
      *why = name.empty() ? "A screenshot needs a name."
                          : "A screenshot's name can't leave its folder: " + name + ".";
    return false;
  }
  if (static_cast<int>(asked_names_.size()) < kMaxQueued) asked_names_.push_back(std::move(name));
  asked_ = file_asked_ = true;
  return true;
}

bool Screenshots::request_levelshot(std::string map, std::string* why) {
  if (map.empty() || !core::stays_inside(map)) {
    if (why)
      *why = map.empty() ? "There is no map loaded to take a levelshot of."
                         : "A levelshot's map name can't leave its folder: " + map + ".";
    return false;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  asked_level_ = std::move(map);
  asked_ = true;
  return true;
}

std::string Screenshots::levelshot_path(std::string_view map) const {
  return (fs::path(dir_).parent_path() / "levelshots" / (std::string(map) + ".jpg")).string();
}

std::string Screenshots::folder() const {
  if (settings_ == nullptr || settings_->folder.empty()) return dir_;
  const std::string& asked = settings_->folder;
  // A whole path (`/...`, `~/...`, a drive's) is the player's own folder, taken as it is: only
  // this machine's console and cfgs set scr_folder (a server's stuffed `set` is refused, cvar.hpp).
  if (asked == "~" || asked.starts_with("~/")) {
    const char* home = std::getenv("HOME");
    if (home == nullptr || *home == 0) home = std::getenv("USERPROFILE");
    if (home == nullptr || *home == 0) return dir_;  // no home to put it under
    return (fs::path(home) / asked.substr(std::min<size_t>(asked.size(), 2))).string();
  }
  const fs::path f(asked);
  if (f.is_absolute()) return f.string();
  bool bad = false;
  for (const fs::path& part : f) bad = bad || part == "..";
  if (bad) return dir_;  // a name that climbs out of the game's folder is not taken
  return (fs::path(dir_).parent_path() / f).string();
}

bool Screenshots::grab(int width, int height, int quality) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (grab_wanted_ || grab_out_ || width <= 0 || height <= 0) return false;
  grab_wanted_ = grab_out_ = true;
  grab_width_ = width;
  grab_height_ = height;
  grab_quality_ = std::clamp(quality, 1, 100);
  asked_ = true;
  return true;
}

bool Screenshots::take_grab(std::vector<uint8_t>& out) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!grab_ready_) return false;
  out = std::move(grabbed_);
  grabbed_.clear();
  grab_ready_ = grab_out_ = false;
  return true;
}

bool Screenshots::due() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!asked_) return false;
  asked_ = false;
  Taken k;
  k.names = std::move(asked_names_);
  asked_names_.clear();
  k.file = file_asked_;
  k.grab = grab_wanted_;
  k.format = std::move(asked_format_);
  asked_format_.clear();
  k.quality = asked_quality_;
  k.silent = silent_;
  k.level = std::move(asked_level_);
  asked_level_.clear();
  file_asked_ = grab_wanted_ = silent_ = false;
  asked_quality_ = 0;
  taken_.push_back(std::move(k));
  return true;
}

void Screenshots::retry() {
  std::lock_guard<std::mutex> lock(mutex_);
  asked_ = true;
  if (taken_.empty()) return;
  Taken k = std::move(taken_.back());
  taken_.pop_back();
  asked_names_.insert(asked_names_.begin(), k.names.begin(), k.names.end());
  file_asked_ = file_asked_ || k.file;
  grab_wanted_ = grab_wanted_ || k.grab;
  silent_ = silent_ || k.silent;
  if (asked_level_.empty()) asked_level_ = std::move(k.level);
  if (asked_format_.empty()) {
    asked_format_ = std::move(k.format);
    asked_quality_ = k.quality;
  }
}

bool Screenshots::taken(const std::string& path) const {
  return std::find(handed_.begin(), handed_.end(), path) != handed_.end();
}

std::string screenshot_template_name(std::string_view tpl, int n) {
  const size_t end = tpl.find_last_of('X');
  if (end == std::string_view::npos) return std::string(tpl);
  size_t start = end;
  while (start > 0 && tpl[start - 1] == 'X') --start;
  std::string digits = std::to_string(n);
  const size_t width = end + 1 - start;
  if (n < 0 || digits.size() > width) return {};
  digits.insert(0, width - digits.size(), '0');
  return std::string(tpl.substr(0, start)) + digits + std::string(tpl.substr(end + 1));
}

std::string Screenshots::next_path(std::string_view ext, const std::string& named,
                                   const std::string& tpl) {
  std::error_code ec;
  bool tpl_ok = named.empty() && !tpl.empty() && !fs::path(tpl).is_absolute() && tpl[0] != '/' &&
                tpl[0] != '\\';
  for (const fs::path& part : fs::path(tpl)) tpl_ok = tpl_ok && part != "..";
  // The template's first free number; one with no X is a name, numbered as a named one is.
  if (tpl_ok && tpl.find('X') != std::string::npos) {
    for (int n = 0; n < 100000; ++n) {  // a long run of X's searched no further
      const std::string name = screenshot_template_name(tpl, n);
      if (name.empty()) break;  // every number taken: the time's name below
      const fs::path path = fs::path(folder()) / (name + "." + std::string(ext));
      if (fs::exists(path, ec) || taken(path.string())) continue;
      handed_.push_back(path.string());
      return path.string();
    }
  }
  const std::string& as =
      named.empty() && tpl_ok && tpl.find('X') == std::string::npos ? tpl : named;
  if (!as.empty()) {
    const fs::path base = fs::path(folder()) / as;
    fs::path path = base.string() + "." + std::string(ext);
    for (int n = 2; fs::exists(path, ec) || taken(path.string()); ++n)
      path = base.string() + "-" + std::to_string(n) + "." + std::string(ext);
    handed_.push_back(path.string());
    return path.string();
  }
  // Two in one second are told apart by a count: the second's name on disk is checked too, so a
  // session started again within the second does not write over the first one's.
  const std::string stem = screenshot_stem(prefix_, local_now());
  if (stem != last_stem_) {
    last_stem_ = stem;
    last_count_ = 0;
  }
  for (;;) {
    ++last_count_;
    const std::string name = stem +
                             (last_count_ > 1 ? "-" + std::to_string(last_count_) : std::string()) +
                             "." + std::string(ext);
    const fs::path path = fs::path(folder()) / name;
    if (!fs::exists(path, ec)) return path.string();
  }
}

bool Screenshots::write(uint32_t width, uint32_t height, std::span<const uint8_t> rgba) {
  std::lock_guard<std::mutex> lock(mutex_);
  // The asks of the copy this frame is (`due`'s, oldest first); a frame handed in with no copy
  // asked for takes whatever is asked now, a file by the time when nothing is.
  Taken k;
  if (!taken_.empty()) {
    k = std::move(taken_.front());
    taken_.pop_front();
  } else {
    k.names = std::move(asked_names_);
    asked_names_.clear();
    k.grab = grab_wanted_;
    k.level = std::move(asked_level_);
    asked_level_.clear();
    k.file = (!k.grab && k.level.empty()) || file_asked_;
    k.format = std::move(asked_format_);
    asked_format_.clear();
    k.quality = asked_quality_;
    k.silent = silent_;
    grab_wanted_ = file_asked_ = silent_ = false;
    asked_quality_ = 0;
  }
  if (static_cast<int>(jobs_.size()) >= kMaxQueued) {
    lines_.push_back("screenshot: " + std::to_string(jobs_.size()) +
                     " still being written, so this one was not taken; next: press the key again "
                     "in a moment");
    if (k.grab) grab_out_ = false;  // the grab is lost: the next one may be asked
    return false;
  }
  if (rgba.size() != static_cast<size_t>(width) * height * 4 || width == 0 || height == 0) {
    if (k.grab) grab_out_ = false;
    lines_.push_back("screenshot: the frame came back as " + std::to_string(rgba.size()) +
                     " bytes, not " + std::to_string(width) + "x" + std::to_string(height) +
                     " RGBA; this is a bug in the game's copy of its frame");
    return false;
  }
  if (k.grab) {
    Job g;
    g.grab_width = grab_width_;
    g.grab_height = grab_height_;
    g.width = width;
    g.height = height;
    g.rgba.assign(rgba.begin(), rgba.end());
    g.options = {StillFormat::kJpg, grab_quality_, false};
    jobs_.push_back(std::move(g));
  }
  if (!k.level.empty()) {  // the map's picture for the menus, over its last one
    Job l;
    l.path = levelshot_path(k.level);
    l.width = width;
    l.height = height;
    l.rgba.assign(rgba.begin(), rgba.end());
    l.options = {StillFormat::kJpg, 90, false};
    l.silent = k.silent;
    l.fit_width = kLevelshotWidth;
    jobs_.push_back(std::move(l));
  }
  if (k.file) {
    std::string note;
    ScreenshotSettings settings = settings_ ? *settings_ : ScreenshotSettings{};
    if (!k.format.empty()) {  // screenshotpng, screenshotjpg: this picture's own format
      settings.format = k.format;
      if (k.quality > 0) settings.quality = k.quality;
    }
    const StillOptions o = still_options(settings, note);
    if (k.names.empty()) k.names.emplace_back();
    for (const std::string& named : k.names) {
      if (static_cast<int>(jobs_.size()) >= kMaxQueued) {
        lines_.push_back("screenshot: " + std::to_string(jobs_.size()) +
                         " still being written, so " + (named.empty() ? "one" : named) +
                         " was not taken; ask for it again in a moment");
        break;
      }
      jobs_.push_back(
          {next_path(still_extension(still_writable(o.format)), named, settings.name_template),
           0,
           0,
           width,
           height,
           {rgba.begin(), rgba.end()},
           o,
           note,
           k.silent});
    }
  }
  if (!worker_.joinable()) worker_ = std::thread([this] { work(); });
  wake_.notify_one();
  return true;
}

std::vector<std::string> Screenshots::poll() {
  std::lock_guard<std::mutex> lock(mutex_);
  std::vector<std::string> out;
  out.swap(lines_);
  return out;
}

void Screenshots::flush() {
  std::unique_lock<std::mutex> lock(mutex_);
  idle_.wait(lock, [this] { return jobs_.empty() && !busy_; });
}

void Screenshots::work() {
  for (;;) {
    Job job;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      wake_.wait(lock, [this] { return stop_ || !jobs_.empty(); });
      if (jobs_.empty()) return;  // stopped with nothing left to write
      job = std::move(jobs_.front());
      jobs_.pop_front();
      busy_ = true;
    }
    std::vector<uint8_t> bytes;
    StillFormat used = job.options.format;
    std::string why;
    if (job.path.empty()) {  // a grab: scaled, packed, kept for `take_grab`
      lab::Picture full{static_cast<int>(job.width), static_cast<int>(job.height),
                        std::move(job.rgba)};
      const lab::Picture small = lab::resized(full, job.grab_width, job.grab_height);
      encode_still(job.options, small.width, small.height, small.rgba, bytes, used, why);
      std::lock_guard<std::mutex> lock(mutex_);
      grabbed_ = std::move(bytes);
      grab_ready_ = true;
      busy_ = false;
      idle_.notify_all();
      continue;
    }
    if (job.fit_width > 0 && job.width > 0) {  // a levelshot: scaled to its width, shape kept
      const int w = std::min<int>(job.fit_width, static_cast<int>(job.width));
      const int h = std::max(1, static_cast<int>(static_cast<int64_t>(job.height) * w /
                                                 static_cast<int64_t>(job.width)));
      lab::Picture full{static_cast<int>(job.width), static_cast<int>(job.height),
                        std::move(job.rgba)};
      lab::Picture small = lab::resized(full, w, h);
      job.width = static_cast<uint32_t>(small.width);
      job.height = static_cast<uint32_t>(small.height);
      job.rgba = std::move(small.rgba);
    }
    encode_still(job.options, static_cast<int>(job.width), static_cast<int>(job.height), job.rgba,
                 bytes, used, why);
    if (!why.empty()) job.note += (job.note.empty() ? "" : "; ") + why;
    fs::path path(job.path);
    std::error_code ec;
    // An encoder that refused at open fell back to another format: the name follows it.
    if (path.extension() != "." + std::string(still_extension(used))) {
      const fs::path stem = fs::path(job.path).replace_extension();
      path = stem.string() + "." + std::string(still_extension(used));
      for (int n = 2; fs::exists(path, ec); ++n)
        path = stem.string() + "-" + std::to_string(n) + "." + std::string(still_extension(used));
      job.path = path.string();
    }
    const fs::path part = fs::path(job.path + ".part");
    fs::create_directories(path.parent_path(), ec);
    bool ok = lab::write_file(part.string(), bytes);
    if (ok) {
      fs::rename(part, path, ec);
      ok = !ec;
      if (!ok) fs::remove(part, ec);
    }
    const std::string quality =
        used == StillFormat::kPng
            ? std::string()
            : " quality " + std::to_string(job.options.quality) +
                  (used == StillFormat::kJpg && !job.options.subsample ? " 4:4:4" : " 4:2:0");
    std::string line =
        ok ? "screenshot: " + job.path + " (" + std::to_string(job.width) + "x" +
                 std::to_string(job.height) + ", " + std::string(still_extension(used)) + quality +
                 ", " + megabytes(bytes.size()) + ")" + (job.note.empty() ? "" : "; " + job.note)
           : "screenshot: could not write " + job.path +
                 "; next: check the folder is writable and the disk has room";
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (!ok || !job.silent) lines_.push_back(std::move(line));
      busy_ = false;
    }
    idle_.notify_all();
  }
}

}  // namespace ge::capture
