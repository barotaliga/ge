// A small classic pack made here for the tests of classic enhance: two maps, a palette, a looping
// sound, a model, a sprite, a wad with a picture, the font sheet and a lump of another kind, and a
// picture under gfx/. `shade` is the font sheet's ink: another one is another pack.
//
// ge:summary A fixture classic pack (maps, sound, models, pictures) for classic enhance's tests
// ge:keywords test fixture classicenhance pack fixture_pack
// ge:skill classicenhance testing
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "brush/write.hpp"
#include "check.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classicenhance/sound.hpp"
#include "vfs/pak.hpp"
#include "vfs/wad.hpp"

namespace ge::test {

inline std::vector<uint8_t> fixture_pack(uint8_t shade = 9) {
  std::vector<uint8_t> pal(768);
  for (size_t i = 0; i < pal.size(); i++) pal[i] = uint8_t((i * 37) >> 3);
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &map, &error),
            error);
  // A tone at the classic 11 025 Hz, 8 bits, looping from its 1000th sample.
  classicenhance::Pcm tone;
  tone.rate = 11025;
  tone.loop_start = 1000;
  for (int i = 0; i < 4000; i++) tone.samples.push_back(float((i % 50) - 25) / 50.0f);
  // The status bar's pictures: a 4x2 picture with a see-through pixel, the font sheet with one,
  // and a lump of another kind the stage leaves alone.
  ge::vfs::IndexedPicture bar;
  bar.width = 4, bar.height = 2, bar.indices = {1, 2, 255, 4, 5, 6, 7, 8};
  std::vector<uint8_t> sheet(size_t{128} * 128, shade);
  sheet[0] = 0;
  std::vector<uint8_t> wad;
  std::vector<ge::vfs::WadLump> lumps = {
      {"SBAR", ge::vfs::kPictureLump, ge::vfs::write_picture(bar)},
      {"CONCHARS", ge::vfs::kRawLump, sheet},
      {"PALETTE", 0x40, pal}};
  CHECK_MSG(ge::vfs::write_wad(lumps, &wad, &error), error);
  std::vector<uint8_t> out;
  CHECK_MSG(ge::vfs::write_pak(
                {{"gfx/palette.lmp", pal},
                 {"gfx.wad", wad},
                 {"gfx/ranking.lmp", ge::vfs::write_picture(bar)},
                 {"gfx/colormap.lmp", std::vector<uint8_t>(16385, 3)},
                 {"maps/b_hall.bsp", map},
                 {"maps/a_copy.bsp", map},
                 {"sound/ambience/hum1.wav", classicenhance::write_wav(tone)},
                 {"progs/thing.mdl", ge::morph::write_model(ge::morph::sample_model())},
                 {"progs/s_light.spr", ge::morph::write_sprite(ge::morph::sample_sprite())}},
                &out, &error),
            error);
  return out;
}

}  // namespace ge::test
