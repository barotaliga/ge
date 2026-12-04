// LAB se-q3-film: Quake III Arena's films read by the film reader (classic/content/roq.hpp). A
// film written here by the fixture writer (bars of the cells sliding a cell a picture, a second
// with a rising tone) is read back picture by picture; with `--film=<file.roq>` a film taken out
// of the player's own packs is read instead (a private page only: nothing of it is committed).
// Pictures spread over the film are drawn, the sound is measured, and `--dump=<folder>` writes
// every picture as raw RGBA (`frames.rgba`) and the sound as 16-bit mono pairs (`sound.s16`), to
// hold beside another decoder's.
//
// ge:summary Lab: a Quake III Arena film read picture by picture, its sound measured, frames dumped
// ge:keywords lab se-q3-film roq film cinematic idlogo intro frames sound dump compare
// ge:skill classic labs
// ge:test tests/classic_content_roq_test.cpp
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/roq.hpp"

namespace {

namespace cc = ge::classic::content;

constexpr int kW = 64, kH = 48, kPictures = 30;

// The fixture: sixteen cells from dark to bright, two of them tinted, laid as bars that slide.
std::vector<uint8_t> fixture() {
  std::vector<cc::RoqCell> cells;
  for (int n = 0; n < 16; ++n) {
    cc::RoqCell c;
    for (size_t p = 0; p < 4; ++p) c.luma[p] = static_cast<uint8_t>(n * 15 + 12);
    if (n % 5 == 1) c.blue = 200;
    if (n % 5 == 3) c.red = 210;
    cells.push_back(c);
  }
  std::vector<std::vector<uint8_t>> frames;
  for (int k = 0; k < kPictures; ++k) {
    std::vector<uint8_t> grid(static_cast<size_t>(kW / 2) * static_cast<size_t>(kH / 2));
    for (int y = 0; y < kH / 2; ++y)
      for (int x = 0; x < kW / 2; ++x)
        grid[static_cast<size_t>(y) * static_cast<size_t>(kW / 2) + static_cast<size_t>(x)] =
            static_cast<uint8_t>(((x + k) / 2 + y / 6) % 16);
    frames.push_back(std::move(grid));
  }
  std::vector<int16_t> tone(cc::kRoqSoundRate);
  for (size_t i = 0; i < tone.size(); ++i) {
    const double seconds = static_cast<double>(i) / cc::kRoqSoundRate;
    tone[i] = static_cast<int16_t>(
        6000.0 * ge::core::libm::sin(seconds * (220.0 + 220.0 * seconds) * 6.2832));
  }
  return cc::write_roq(kW, kH, 30, cells, frames, 1, tone);
}

void run(ge::lab::Lab& lab) {
  std::vector<uint8_t> bytes;
  const std::string film = lab.arg("film");
  if (film.empty()) {
    bytes = fixture();
  } else {
    std::ifstream in(film, std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    if (bytes.empty()) {
      lab.fail("se-q3-film: nothing read from " + film,
               "Pass --film=<a .roq taken out of the game's packs>. Skill: classic.");
      return;
    }
  }
  const std::string where = film.empty() ? "the lab's film" : film;
  cc::Roq roq;
  std::string error;
  if (!cc::open_roq(bytes, where, &roq, &error)) {
    lab.fail("se-q3-film: " + error, "Check the file. Skill: classic.");
    return;
  }
  // Once through for the count, then again for the pictures spread over it.
  cc::RoqFrame f;
  int64_t pictures = 0, samples = 0;
  float loudest = 0;
  const std::string dump = lab.arg("dump");
  std::ofstream frames_out, sound_out;
  if (!dump.empty()) {
    frames_out.open(dump + "/frames.rgba", std::ios::binary);
    sound_out.open(dump + "/sound.s16", std::ios::binary);
  }
  cc::RoqStep step = cc::RoqStep::frame;
  while ((step = cc::next_roq_frame(roq, &f, &error)) == cc::RoqStep::frame) {
    ++pictures;
    samples += static_cast<int64_t>(f.left.size());
    for (size_t i = 0; i < f.left.size(); ++i) {
      loudest = std::max({loudest, std::fabs(f.left[i]), std::fabs(f.right[i])});
      if (!dump.empty())
        for (const float v : {f.left[i], f.right[i]}) {
          const auto s = static_cast<int16_t>(std::lround(v * 32767.0F));
          sound_out.write(reinterpret_cast<const char*>(&s), 2);
        }
    }
    if (!dump.empty())
      frames_out.write(reinterpret_cast<const char*>(f.rgba.data()),
                       static_cast<std::streamsize>(f.rgba.size()));
  }
  if (step == cc::RoqStep::fault)
    lab.fail("se-q3-film: " + error,
             "The film is damaged: take it out of the packs again. Skill: classic.");
  lab.metric("width", roq.width, "px");
  lab.metric("height", roq.height, "px");
  lab.metric("fps", roq.fps, "pictures/s");
  lab.metric("pictures", static_cast<double>(pictures), "count");
  lab.metric("seconds", static_cast<double>(pictures) / roq.fps, "s");
  lab.metric("sound", static_cast<double>(samples) / cc::kRoqSoundRate, "s");
  lab.metric("loudest", loudest, "of full scale");
  if (pictures == 0) return;
  const int shots = std::max(1, std::min(6, static_cast<int>(pictures)));
  cc::open_roq(bytes, where, &roq, &error);
  int64_t at = 0;
  for (int s = 0; s < shots; ++s) {
    const int64_t want = shots == 1 ? 0 : (pictures - 1) * s / (shots - 1);
    while (at <= want && cc::next_roq_frame(roq, &f, &error) == cc::RoqStep::frame) ++at;
    ge::lab::Picture pic;
    pic.width = roq.width, pic.height = roq.height, pic.rgba = f.rgba;
    lab.shot({"picture-" + std::to_string(s),
              "PICTURE " + std::to_string(want) + " OF " + std::to_string(pictures),
              "The film's picture as the reader gives it, a pixel a pixel.",
              "whole blocks, no stray squares of an earlier picture, colours as the film's",
              {{"film", film.empty() ? "the lab's own" : "the player's"},
               {"at", std::to_string(static_cast<double>(want) / roq.fps) + " s"}}},
             pic);
  }
}

const ge::lab::LabSpec kSpec{
    "se-q3-film",
    ge::lab::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/classic/content/roq (Quake III Arena's films read picture by picture)",
    "classic",
    "Does a Quake III Arena film read whole, every picture in its place and colours, with its "
    "sound as long as its pictures?",
    {{"film", "", "a .roq file taken out of the player's packs (none: a film written here)"},
     {"dump", "", "a folder to write every picture (frames.rgba) and the sound (sound.s16) into"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
