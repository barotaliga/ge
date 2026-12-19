// debugshot and gpudebug: the frame without the console, its notes below it, to the clipboard and
// (debugshot) a file (debug_shot.hpp).
//
// ge:summary debugshot's and gpudebug's commands, the notes and picture, the PNG packed off-thread
// ge:keywords gpudebug debug-shot clipboard notes add_gpudebug_command debugshot png_with_comment
// ge:skill replay agent-interface
// ge:test tests/capture_debug_shot_test.cpp
#include "capture/debug_shot.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

#include "capture/still.hpp"
#include "console/console.hpp"
#include "core/inflate.hpp"

namespace ge::capture {

DebugShot::~DebugShot() { flush(); }

void DebugShot::flush() {
  if (worker_.joinable()) worker_.join();
}

bool DebugShot::start(int frames, std::string* why, bool save, std::string name) {
  if (busy_ || hiding_) {
    if (why != nullptr) *why = "The last picture is still being made.";
    return false;
  }
  frames = std::clamp(frames, 1, 6000);
  hiding_ = true;
  asked_ = false;
  save_ = save;
  name_ = std::move(name);
  left_ = frames;
  if (on_start) on_start(frames);
  return true;
}

bool DebugShot::due() {
  if (asked_) {
    asked_ = false;
    return true;
  }
  if (left_ <= 0) return false;
  --left_;
  return left_ == 0;
}

std::string DebugShot::text_of(std::span<const std::string> lines) {
  std::string out;
  for (const std::string& l : lines) out += l + "\n";
  return out;
}

bool DebugShot::write(uint32_t width, uint32_t height, std::span<const uint8_t> rgba) {
  if (!hiding_ || busy_) return false;  // a frame nobody asked for
  hiding_ = false;
  busy_ = true;
  // The notes: when, which build, the frame; then the game's own.
  const std::time_t now = std::time(nullptr);
  std::tm local{};
#if defined(_WIN32)
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  char when[32], stamp[32];
  std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &local);
  std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &local);
  std::vector<std::string> lines = {
      std::string(save_ ? "# debugshot " : "# gpudebug ") + when,
      "build " + (build.empty() ? std::string("unknown") : build),
      "frame " + std::to_string(width) + "x" + std::to_string(height) + " (the console left out)"};
  if (notes)
    for (std::string& l : notes()) lines.push_back(std::move(l));
  // The picture on this thread (its font is the frame's); packed on the worker.
  SheetPixels sheet;
  if (compose) {
    sheet = compose(static_cast<int>(width), static_cast<int>(height), rgba, lines);
  } else {
    sheet = {static_cast<int>(width), static_cast<int>(height), {rgba.begin(), rgba.end()}};
  }
  // debugshot's file: `<folder>/<name>.png`, by the time unless named; a second in the same
  // second gets -2, -3.
  std::filesystem::path file;
  std::string save_why;
  if (save_) {
    const std::string dir = folder ? folder() : std::string();
    if (dir.empty()) {
      save_why = "this game has no folder for pictures";
    } else {
      std::string base = name_.empty() ? std::string("debugshot-") + stamp : name_;
      if (base.size() > 4 && base.compare(base.size() - 4, 4, ".png") == 0)
        base.resize(base.size() - 4);
      file = std::filesystem::path(dir) / (base + ".png");
      std::error_code ec;
      for (int n = 2; name_.empty() && std::filesystem::exists(file, ec); ++n)
        file = std::filesystem::path(dir) / (base + "-" + std::to_string(n) + ".png");
    }
  }
  save_ = false;
  name_.clear();
  flush();
  std::string text = text_of(lines);
  {
    const std::lock_guard<std::mutex> lock(mutex_);
    packed_ = false;
    text_ = text;
    width_ = sheet.width;
    height_ = sheet.height;
    saved_.clear();
    save_why_ = std::move(save_why);
  }
  worker_ = std::thread([this, sheet = std::move(sheet), file, text = std::move(text)] {
    std::vector<uint8_t> png;
    StillFormat used = StillFormat::kPng;
    std::string note;
    StillOptions o;
    o.format = StillFormat::kPng;
    encode_still(o, sheet.width, sheet.height, sheet.rgba, png, used, note);
    png = png_with_comment(png, text);
    // The file and its notes beside it.
    std::string saved, why;
    if (!file.empty() && !png.empty()) {
      std::error_code ec;
      std::filesystem::create_directories(file.parent_path(), ec);
      std::ofstream out(file, std::ios::binary);
      out.write(reinterpret_cast<const char*>(png.data()),
                static_cast<std::streamsize>(png.size()));
      std::filesystem::path words = file;
      words.replace_extension(".txt");
      std::ofstream notes_out(words, std::ios::binary);
      notes_out << text;
      if (out && notes_out)
        saved = file.string();
      else
        why = file.string() + " could not be written";
    }
    const std::lock_guard<std::mutex> lock(mutex_);
    png_ = std::move(png);
    note_ = std::move(note);
    if (!saved.empty()) saved_ = std::move(saved);
    if (!why.empty()) save_why_ = std::move(why);
    packed_ = true;
  });
  return true;
}

std::vector<std::string> DebugShot::poll() {
  std::vector<std::string> out;
  if (!busy_) return out;
  std::vector<uint8_t> png;
  std::string text, saved, save_why;
  int w = 0, h = 0;
  {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (!packed_) return out;
    packed_ = false;
    png = std::move(png_);
    text = std::move(text_);
    saved = std::move(saved_);
    save_why = std::move(save_why_);
    w = width_, h = height_;
  }
  flush();
  busy_ = false;
  const std::string size = std::to_string(w) + "x" + std::to_string(h);
  const bool debugshot = text.rfind("# debugshot", 0) == 0;
  const std::string who = debugshot ? "debugshot: " : "gpudebug: ";
  if (png.empty()) {
    out.push_back(who + "the picture could not be made.");
    return out;
  }
  if (!saved.empty()) {
    std::filesystem::path words = saved;
    words.replace_extension(".txt");
    out.push_back(who + "saved " + saved + " with its notes in " + words.filename().string() +
                  " beside it.");
  } else if (debugshot && !save_why.empty()) {
    out.push_back(who + "not saved: " + save_why + ".");
  }
  std::string why;
  if (!to_clipboard) {
    out.push_back(who + "this game has no clipboard to copy the picture to.");
  } else if (!to_clipboard(png, text, &why)) {
    out.push_back(who + why + ".");
  } else {
    out.push_back(who + "the picture (" + size +
                  ") and its notes are on the clipboard; paste them to an agent.");
  }
  return out;
}

void add_gpudebug_command(console::Console& console, DebugShot& shot) {
  console.add_command(
      "gpudebug",
      "gpudebug [frames]: Shows the next frame without the console, with where you stand, the "
      "build and what the GPU spent over the frames before it. It is copied to the clipboard as "
      "one picture to share.",
      [&shot](console::Console& c, const console::Args& a) {
        const int frames = a.size() > 1 ? std::atoi(a[1].c_str()) : DebugShot::kDefaultFrames;
        std::string why;
        if (!shot.start(frames, &why)) {
          c.print("gpudebug: " + why);
          return;
        }
        c.print("gpudebug: measuring " + std::to_string(std::clamp(frames, 1, 6000)) +
                " frames, then copying the picture...");
      });
  console.set_command_related("gpudebug", "gpustats profile debugshot");
}

void add_debugshot_command(console::Console& console, DebugShot& shot) {
  console.add_command(
      "debugshot",
      "debugshot [name]: Takes a picture for a bug report: the screen without the console, with "
      "where you stand and look, the map, the build and your changed settings written below it. "
      "It is saved with the screenshots, its notes beside it, and copied to the clipboard to "
      "paste to whoever fixes it.",
      [&shot](console::Console& c, const console::Args& a) {
        if (a.source == console::Source::server) return;  // never a line a server sent
        std::string name = a.size() > 1 ? a[1] : std::string();
        if (!name.empty() &&
            (name.find_first_of("/\\:") != std::string::npos || name == "." || name == "..")) {
          c.print("debugshot: name the picture without a folder: debugshot <name>.");
          return;
        }
        std::string why;
        if (!shot.start(DebugShot::kQuickFrames, &why, true, std::move(name)))
          c.print("debugshot: " + why);
      });
  console.set_command_related("debugshot", "gpudebug screenshot getpos cfg_open");
}

std::vector<uint8_t> png_with_comment(std::span<const uint8_t> png, std::string_view text) {
  static constexpr uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
  std::vector<uint8_t> out(png.begin(), png.end());
  if (png.size() < 20 || !std::equal(kSignature, kSignature + 8, png.begin())) return out;
  // The last chunk is IEND: 12 bytes (length 0, the type, its CRC).
  const size_t iend = png.size() - 12;
  if (std::string_view(reinterpret_cast<const char*>(png.data() + iend + 4), 4) != "IEND")
    return out;
  // iTXt: the keyword, a 0, no compression (0, 0), no language (0), no translated keyword (0),
  // then the UTF-8 text.
  std::vector<uint8_t> chunk = {'i', 'T', 'X', 't'};
  for (const char ch : std::string_view("Comment")) chunk.push_back(static_cast<uint8_t>(ch));
  chunk.insert(chunk.end(), {0, 0, 0, 0, 0});
  chunk.insert(chunk.end(), text.begin(), text.end());
  const uint32_t length = static_cast<uint32_t>(chunk.size() - 4);
  const uint32_t crc = core::crc32(chunk.data(), chunk.size());
  std::vector<uint8_t> bytes;
  bytes.reserve(chunk.size() + 8);
  for (int s = 24; s >= 0; s -= 8) bytes.push_back(static_cast<uint8_t>(length >> s));
  bytes.insert(bytes.end(), chunk.begin(), chunk.end());
  for (int s = 24; s >= 0; s -= 8) bytes.push_back(static_cast<uint8_t>(crc >> s));
  out.insert(out.begin() + static_cast<std::ptrdiff_t>(iend), bytes.begin(), bytes.end());
  return out;
}

std::vector<std::string> changed_settings_notes(const console::Console& console) {
  constexpr size_t kMost = 120;  // past it, a count: the band stays a band
  std::vector<std::string> out = {"# settings changed from their defaults"};
  std::string line;
  size_t shown = 0, more = 0;
  for (const console::Cvar* c : console.cvars().sorted()) {
    if (c->is_default() || (c->flags & console::kReadOnly) != 0) continue;
    if (shown == kMost) {
      ++more;
      continue;
    }
    ++shown;
    std::string item = c->name + " \"" + c->value + "\"";
    if (!line.empty() && line.size() + item.size() + 2 > 96) {
      out.push_back(line);
      line.clear();
    }
    line += (line.empty() ? "" : ", ") + item;
  }
  if (!line.empty()) out.push_back(line);
  if (shown == 0) out.push_back("none");
  if (more > 0) out.push_back("and " + std::to_string(more) + " more");
  return out;
}

}  // namespace ge::capture
