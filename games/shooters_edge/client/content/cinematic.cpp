// Quake II's cinematics in the window (cinematic.hpp).
//
// ge:summary The cinematic chain played: files opened, frames on the clock, the skip, the sound
// ge:keywords cinematic cin movie victory skip sound fit
// ge:skill classic ui
// ge:test tests/shooters_edge_cinematic_test.cpp
#include "shooters_edge/client/content/cinematic.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

#include "assets/pcx.hpp"

namespace shooters_edge::client {
namespace {

namespace cc = ge::classic::content;

void to_picture(ge::ui::Image& img, int width, int height, std::span<const uint8_t> pixels,
                std::span<const uint8_t> palette) {
  img.width = width;
  img.height = height;
  img.rgba.resize(size_t(width) * size_t(height) * 4);
  const size_t count = std::min(pixels.size(), img.rgba.size() / 4);
  for (size_t i = 0; i < count; i++) {
    const auto texel = img.rgba.begin() + static_cast<std::ptrdiff_t>(i * 4);
    std::copy_n(palette.begin() + static_cast<std::ptrdiff_t>(pixels[i]) * 3, 3, texel);
    texel[3] = 255;
  }
  img.revision++;
}

void silence(Cinematic& c, ge::audio::Synth& synth) {
  if (c.left_sound) {
    synth.sample_stop(c.left_id);
    synth.sample_stop(c.right_id);
    c.retired.push_back(std::move(c.left_sound));
    c.retired.push_back(std::move(c.right_sound));
  }
  std::erase_if(c.retired,
                [&](const std::unique_ptr<ge::audio::Pcm>& p) { return !synth.reads(*p); });
}

// The frame last read put on the screen.
void show(Cinematic& c) {
  if (c.film) {
    c.picture.width = c.roq.width, c.picture.height = c.roq.height;
    c.picture.rgba = c.roq_frame.rgba;
    c.picture.revision++;
  } else {
    to_picture(c.picture, c.cin.width, c.cin.height, c.frame.pixels, c.frame.palette);
  }
}

// The file shown now put away.
void close(Cinematic& c, ge::audio::Synth& synth) {
  silence(c, synth);
  c.showing.clear();
  c.store.clear();
  c.bytes = {};
  c.still = false;
  c.at_end = false;
  c.shown = -1;
  c.picture = {};
}

// The game's two closing films (the demo's and the final arena's) keep their last picture up
// whatever word they were asked with, until a key: what follows them is the player's choice.
bool always_holds(std::string_view name) {
  std::string low(name);
  for (char& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return low == "demoend.roq" || low == "end.roq";
}

// The chain's next file opened; false when it cannot be (said why) and is passed over.
bool open_next(Cinematic& c, const SearchPath& files, ge::audio::Synth& synth, double t) {
  const size_t plus = c.left.find('+');
  c.entry = c.left.substr(0, plus);
  c.left = plus == std::string::npos ? std::string() : c.left.substr(plus + 1);
  // The file's name, then its own word: 1 holds its last picture, 2 plays it again and again.
  const size_t word = c.entry.find(' ');
  const std::string name = c.entry.substr(0, word);
  const std::string how = word == std::string::npos ? std::string() : c.entry.substr(word + 1);
  c.hold = how == "1" || always_holds(name), c.loop = how == "2";
  c.at_end = false;
  const bool still = name.size() > 4 && name.ends_with(".pcx");
  const std::string path = (still ? "pics/" : "video/") + name;
  c.bytes = find_file(files, path, c.store);
  if (c.bytes.empty()) {
    c.said.push_back(path + " is not in the game's files; it is passed over.");
    return false;
  }
  std::string error;
  if (still) {
    ge::assets::IndexedImage img;
    if (!ge::assets::decode_pcx(c.bytes, path, &img, &error)) {
      c.said.push_back(error);
      return false;
    }
    to_picture(c.picture, img.width, img.height, img.indices, img.palette);
    c.showing = name;
    c.still = true;
    return true;
  }
  std::string ending = name.size() > 4 ? name.substr(name.size() - 4) : std::string();
  for (char& ch : ending) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  c.film = ending == ".roq";
  if (c.film ? !ge::gen3::open_roq(c.bytes, path, &c.roq, &error)
             : !cc::open_cin(c.bytes, path, &c.cin, &error)) {
    c.said.push_back(error);
    return false;
  }
  c.showing = name;
  c.fps = c.film ? c.roq.fps : cc::kCinFps;
  c.shape = c.film ? 4.0F / 3.0F : 0;
  const int rate = c.film ? ge::gen3::kRoqSoundRate : c.cin.rate;
  if (rate > 0) {
    c.left_sound = std::make_unique<ge::audio::Pcm>();
    c.right_sound = std::make_unique<ge::audio::Pcm>();
    if (c.film)
      ge::gen3::roq_sound(c.roq, &c.left_sound->samples, &c.right_sound->samples);
    else
      cc::cin_sound(c.cin, &c.left_sound->samples, &c.right_sound->samples);
    c.left_sound->rate = c.right_sound->rate = rate;
    ge::audio::SamplePlay p;
    p.pan = -1;
    c.left_id = synth.sample(*c.left_sound, p);
    p.pan = 1;
    c.right_id = synth.sample(*c.right_sound, p);
  }
  c.started = t;
  return true;
}

}  // namespace

Cinematic cinematic_put_away(Cinematic&& c) {
  Cinematic rest;
  rest.left_sound = std::move(c.left_sound), rest.right_sound = std::move(c.right_sound);
  rest.left_id = c.left_id, rest.right_id = c.right_id;
  rest.retired = std::move(c.retired);
  return rest;
}

void cinematic_start(Cinematic& c, const std::string& files) {
  c.left = c.left.empty() ? files : c.left + "+" + files;
}

bool cinematic_frame(Cinematic& c, const SearchPath& files, ge::audio::Synth& synth, bool held,
                     bool paused, bool map_asked, double t) {
  if (c.still && map_asked) close(c, synth);
  while (c.showing.empty() && !c.left.empty()) open_next(c, files, synth, t);
  if (c.showing.empty()) {
    silence(c, synth);
    return false;
  }
  if (c.still) return true;  // the game's last picture: until the menu starts a game
  if (paused) {
    c.started = t - double(std::max<int64_t>(c.shown, 0)) / c.fps;  // the clock held
    return true;
  }
  if (held && t - c.started > kCinematicSkipAfter) {
    close(c, synth);
    return cinematic_frame(c, files, synth, false, false, false, t);
  }
  if (c.at_end) return true;
  const int64_t want = int64_t((t - c.started) * c.fps);
  while (c.shown < want) {  // one frame a window frame at most behind: slower, never dropped
    std::string error;
    bool more = false, damaged = false;
    if (c.film) {
      const ge::gen3::RoqStep step = ge::gen3::next_roq_frame(c.roq, &c.roq_frame, &error);
      more = step == ge::gen3::RoqStep::frame, damaged = step == ge::gen3::RoqStep::fault;
    } else {
      const cc::CinStep step = cc::next_cin_frame(c.cin, &c.frame, &error);
      more = step == cc::CinStep::frame, damaged = step == cc::CinStep::fault;
    }
    if (!more) {
      if (damaged) c.said.push_back(c.showing + ": " + error);
      if (!damaged && c.hold && c.shown >= 0) {  // its last picture stays until a key
        show(c);
        c.at_end = true;
        silence(c, synth);
        return true;
      }
      // Round again: the same file goes back to the chain's front.
      if (!damaged && c.loop && c.shown >= 0)
        c.left = c.left.empty() ? c.entry : c.entry + "+" + c.left;
      close(c, synth);
      return cinematic_frame(c, files, synth, false, false, false, t);
    }
    c.shown++;
    if (c.shown < want) continue;
    show(c);
  }
  return true;
}

bool draw_cinematic(ge::ui::DrawList& list, const Cinematic& c, int width, int height) {
  if (c.showing.empty()) return false;
  list.rect({0, 0, float(width), float(height)}, {0, 0, 0, 1});
  if (c.picture.empty()) return true;
  // Fitted with its shape kept: the picture's own, or the shape its game shows it at.
  const float wide = c.shape > 0 ? c.shape * float(c.picture.height) : float(c.picture.width);
  const float scale = std::min(float(width) / wide, float(height) / float(c.picture.height));
  const float w = wide * scale, h = float(c.picture.height) * scale;
  ge::ui::Box b;
  b.rect = {(float(width) - w) / 2, (float(height) - h) / 2, w, h};
  b.image = &c.picture;
  b.uv = {0, 0, float(c.picture.width), float(c.picture.height)};
  b.feather = 0;
  list.box(b);
  return true;
}

bool film_keys(const ge::console::Console& console) {
  for (const char* key : {"space", "enter", "escape", "mouse1"})
    if (console.key_down(key)) return true;
  return false;
}

bool film_step(Cinematic& c, std::string& ask, const SearchPath& files, ge::audio::Synth& synth,
               bool held, bool paused, bool map_asked, double t) {
  if (!ask.empty()) {  // what plays gives way
    c.left.clear();
    if (!c.showing.empty()) close(c, synth);
    cinematic_start(c, std::exchange(ask, {}));
  }
  return cinematic_frame(c, files, synth, held, paused, map_asked, t);
}

}  // namespace shooters_edge::client
