// LAB `content-open`: a game folder mounted as its content row says, then every map, model,
// picture, sound and script in it opened by the content layer's shared calls (content/open.hpp),
// counted: how many of each kind the files hold, how many read, and why each of the rest did not.
//
// `--basedir` is an install (the folder that holds the game's base folder) and `--game` its
// content row (`q1`, `q2`, `q3`, `rtcw`); with no install, a small set of the third row's shape
// built in memory (a zip holding a version 46 map, a model whose skin its pack keeps as a JPEG, a
// TGA, a sound and a script). What comes back: the search path from the source searched first, a
// table of the kinds with their counts, a table of what did not read with the reason, a bar a kind,
// and a sheet of pictures picked evenly through the set, each read by the call a game reads it
// with. Read a set nobody may publish locally: the report stays in previews/, never in the tree.
//
// ge:summary Lab: a game folder mounted by its content row, every asset opened and counted
// ge:keywords lab content open mount search-path install maps models pictures sounds scripts
// ge:keywords content-open q3 pk3 jpg tga md3 shader refused unread contact-sheet
// ge:skill classic labs
// ge:test tests/classic_content_open_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "audio/wav.hpp"
#include "brush/write.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace lab = ge::lab;
using lab::Picture;
using lab::Rgba;

// A JPEG picture of 11 by 9 texels that carries its own Huffman tables (the picture
// tests/golden/brush_jpeg.txt's row `own_tables` holds).
constexpr std::array<uint8_t, 371> kSmallJpeg = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x10, 0x0B, 0x0C, 0x0E, 0x0C, 0x0A, 0x10,
    0x0E, 0x0D, 0x0E, 0x12, 0x11, 0x10, 0x13, 0x18, 0x28, 0x1A, 0x18, 0x16, 0x16, 0x18, 0x31, 0x23,
    0x25, 0x1D, 0x28, 0x3A, 0x33, 0x3D, 0x3C, 0x39, 0x33, 0x38, 0x37, 0x40, 0x48, 0x5C, 0x4E, 0x40,
    0x44, 0x57, 0x45, 0x37, 0x38, 0x50, 0x6D, 0x51, 0x57, 0x5F, 0x62, 0x67, 0x68, 0x67, 0x3E, 0x4D,
    0x71, 0x79, 0x70, 0x64, 0x78, 0x5C, 0x65, 0x67, 0x63, 0xFF, 0xDB, 0x00, 0x43, 0x01, 0x11, 0x12,
    0x12, 0x18, 0x15, 0x18, 0x2F, 0x1A, 0x1A, 0x2F, 0x63, 0x42, 0x38, 0x42, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0xFF, 0xC0,
    0x00, 0x11, 0x08, 0x00, 0x09, 0x00, 0x0B, 0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xFF, 0xC4, 0x00, 0x16, 0x00, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x04, 0x06, 0xFF, 0xC4, 0x00, 0x26, 0x10, 0x00, 0x01,
    0x02, 0x03, 0x06, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02,
    0x03, 0x00, 0x04, 0x05, 0x11, 0x12, 0x21, 0x32, 0x51, 0x73, 0x13, 0x31, 0x35, 0x41, 0xB1, 0xB2,
    0xC2, 0xFF, 0xC4, 0x00, 0x15, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x04, 0xFF, 0xC4, 0x00, 0x1C, 0x11, 0x00, 0x02, 0x02,
    0x02, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x00,
    0x11, 0x03, 0x71, 0x04, 0x05, 0xB1, 0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03,
    0x11, 0x00, 0x3F, 0x00, 0x92, 0x4A, 0x9E, 0xD2, 0x64, 0xD4, 0xF2, 0x92, 0xD8, 0x48, 0xC2, 0xEF,
    0x09, 0x78, 0xE8, 0x75, 0xE6, 0x75, 0xED, 0x0B, 0x35, 0x43, 0x0B, 0x69, 0x2B, 0x0D, 0xB5, 0x62,
    0x85, 0xB9, 0x08, 0xF2, 0x21, 0x49, 0x6C, 0x8D, 0x6E, 0x7C, 0x98, 0xC6, 0x55, 0x3A, 0xAC, 0xDE,
    0xF2, 0xFD, 0x8C, 0x48, 0x72, 0xB3, 0x83, 0xB8, 0xBD, 0x5B, 0x37, 0x28, 0x55, 0xD5, 0x0D, 0xFB,
    0x3F, 0xFF, 0xD9,
};

std::vector<uint8_t> bytes_of(std::string_view s) { return {s.begin(), s.end()}; }

// The set built in memory: one zip of the third row's shape, with one file that does not read.
bool mount_own_set(cc::SearchPath& files, std::string& error) {
  std::vector<uint8_t> map;
  if (!ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v46, &map, &error))
    return false;
  ge::assets::Image wall{16, 16, std::vector<uint8_t>(size_t{16} * 16 * 4, 255)};
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 16; ++x) {
      uint8_t* t = &wall.rgba[(size_t(y) * 16 + size_t(x)) * 4];
      const bool joint = y % 8 == 0 || (x + (y / 8) * 4) % 8 == 0;
      t[0] = joint ? 70 : 150;
      t[1] = joint ? 66 : 84;
      t[2] = joint ? 60 : 62;
    }
  }
  ge::morph::Model box = ge::morph::sample_model();
  box.skins.clear();
  box.skin_paths = {"models/box/skin.tga"};
  const std::vector<uint8_t> jpeg(kSmallJpeg.begin(), kSmallJpeg.end());
  const std::vector<float> tone(96, 0.25f);
  return cc::add_archive(
      files, "pak0.pk3",
      ge::vfs::write_stored_zip(
          {{"maps/room.bsp", map},
           {"models/box/box.md3", ge::morph::write_model3(box)},
           {"models/box/skin.jpg", jpeg},
           {"textures/wall/bricks.tga", ge::assets::encode_tga(wall, true)},
           {"textures/wall/sign.jpg", jpeg},
           {"textures/wall/torn.tga", bytes_of("not a picture")},
           {"sound/misc/tone.wav", ge::audio::wav_bytes(tone)},
           {"scripts/wall.shader", bytes_of("textures/wall/sign\n{\n\t{\n\t\tmap "
                                            "textures/wall/sign.tga\n\t}\n}\n")}}),
      error);
}

bool ends_with(std::string_view name, std::string_view ext) {
  return !ext.empty() && name.size() > ext.size() && name.ends_with(ext);
}

// One kind's count: the files of it, those that read, and the first of the rest with the reason.
struct Kind {
  std::string name;
  int found = 0, read = 0;
  std::vector<std::pair<std::string, std::string>> unread;  // file, why
  void refuse(const std::string& file, std::string why) {
    unread.emplace_back(file, why.empty() ? "no reason given" : std::move(why));
  }
};

Picture as_picture(const ge::assets::Image& img) {
  Picture p;
  p.width = img.width;
  p.height = img.height;
  p.rgba = img.rgba;
  for (size_t i = 3; i < p.rgba.size(); i += 4) p.rgba[i] = 255;  // the sheet shows the colour
  return p;
}

// A sheet of `cells` pictures, each fitted into a square with its name under it.
Picture sheet(const std::vector<std::pair<std::string, Picture>>& cells) {
  constexpr int kCell = 104, kPad = 8, kLabel = 12, kCols = 8;
  const int rows = std::max(1, (int(cells.size()) + kCols - 1) / kCols);
  Picture out = lab::create_picture(kPad + kCols * (kCell + kPad),
                                    kPad + rows * (kCell + kLabel + kPad), Rgba{24, 26, 30});
  for (size_t i = 0; i < cells.size(); ++i) {
    const Picture& src = cells[i].second;
    const int x = kPad + int(i % kCols) * (kCell + kPad);
    const int y = kPad + int(i / kCols) * (kCell + kLabel + kPad);
    const int longest = std::max(src.width, src.height);
    const int w = std::max(1, src.width * kCell / longest);
    const int h = std::max(1, src.height * kCell / longest);
    lab::fill_rect(out, x, y, kCell, kCell, Rgba{12, 13, 15});
    lab::blit(out, lab::resized(src, w, h), x + (kCell - w) / 2, y + (kCell - h) / 2);
    std::string label = cells[i].first.substr(cells[i].first.rfind('/') + 1);
    if (label.size() > size_t(kCell / lab::kGlyphW)) label.resize(size_t(kCell / lab::kGlyphW));
    lab::draw_text(out, x, y + kCell + 2, label, Rgba{200, 204, 210});
  }
  return out;
}

void bar(Picture& p, int y, const Kind& k) {
  constexpr int kX = 110, kW = 700, kH = 26;
  lab::draw_text(p, 14, y + 6, k.name, Rgba{230, 230, 230}, 2);
  lab::fill_rect(p, kX, y, kW, kH, Rgba{48, 52, 60});
  if (k.found > 0) {
    const double good = double(kW) * k.read / k.found;
    lab::fill_rect(p, kX, y, good, kH, Rgba{80, 190, 110});
    lab::fill_rect(p, kX + good, y, kW - good, kH, Rgba{220, 80, 70});
  }
  lab::draw_text(p, kX + kW + 12, y + 6, std::to_string(k.read) + " OF " + std::to_string(k.found),
                 Rgba{230, 230, 230}, 2);
}

void run(lab::Lab& l) {
  const std::string basedir = l.arg("basedir");
  const std::string id = l.arg("game");
  const cc::Profile* content = cc::find_profile(id);
  if (content == nullptr) {
    l.fail("content-open: no content row is named " + id,
           "next: pass --game=q1, --game=q2 or --game=q3 "
           "(games/shooters_edge/classic/content/profile.hpp)");
    return;
  }
  cc::SearchPath files;
  std::string error;
  if (basedir.empty()
          ? !mount_own_set(files, error)
          : !cc::open_game_dir(basedir, std::string(content->base_dir), files, error, *content)) {
    l.fail("content-open: the files did not mount: " + error,
           "next: point --basedir at the folder that holds " + std::string(content->base_dir));
    return;
  }

  lab::LabTable sources{"Search path, the source searched first at the top", {"source"}, {}};
  {
    const std::string text = cc::search_path_text(files);
    for (size_t at = text.find('\n') + 1; at < text.size();) {
      const size_t end = std::min(text.find('\n', at), text.size());
      if (end > at) sources.rows.push_back({text.substr(at, end - at)});
      at = end + 1;
    }
  }
  l.table(sources);

  Kind maps{"MAPS", 0, 0, {}}, models{"MODELS", 0, 0, {}}, pictures{"PICTURES", 0, 0, {}};
  Kind sounds{"SOUNDS", 0, 0, {}}, scripts{"SCRIPTS", 0, 0, {}};
  int skins_named = 0, skins_read = 0, jpegs = 0, behind_tga = 0;
  std::vector<std::string> picture_files;
  for (const std::string& name : cc::map_names(files, *content)) {
    ++maps.found;
    cc::MapInfo info;
    std::string why;
    if (cc::map_info(files, *content, name, info, why)) {
      ++maps.read;
    } else {
      maps.refuse(name, why);
    }
  }
  for (const ge::vfs::Listed& f : ge::vfs::list(files.vfs)) {
    const std::string name(f.name);
    if (!cc::asset_name(content->models, name).empty()) {
      ++models.found;
      cc::OpenedModel model;
      std::string why;
      if (cc::open_model(files, name, model, why)) {
        ++models.read;
        for (const std::string& path : model.morph.skin_paths) skins_named += !path.empty();
        for (const ge::assets::Image& skin : model.skins) skins_read += skin.width > 0;
      } else {
        models.refuse(name, why);
      }
    } else if (const std::string_view s = cc::asset_name(content->sounds, name); !s.empty()) {
      ++sounds.found;
      ge::audio::Pcm pcm;
      std::string why;
      if (cc::open_sound(files, *content, std::string(s) + std::string(content->sounds.ext), pcm,
                         why)) {
        ++sounds.read;
      } else {
        sounds.refuse(name, why);
      }
    } else if (ends_with(name, ".tga") || ends_with(name, ".jpg") || ends_with(name, ".png")) {
      picture_files.push_back(name);
    }
  }
  // Every picture by its own name; a JPEG also by the `.tga` name a map's surface gives it.
  const size_t sheet_cells = size_t(std::max(1.0, l.arg_num("sheet")));
  const size_t every = std::max<size_t>(1, picture_files.size() / sheet_cells);
  std::vector<std::pair<std::string, Picture>> cells;
  for (size_t i = 0; i < picture_files.size(); ++i) {
    const std::string& name = picture_files[i];
    ++pictures.found;
    std::string why;
    const auto img = cc::open_picture(files, name, nullptr, &why);
    if (!img) {
      pictures.refuse(name, why);
      continue;
    }
    ++pictures.read;
    if (ends_with(name, ".jpg")) {
      ++jpegs;
      std::string found;
      const std::string as_tga = name.substr(0, name.size() - 4) + ".tga";
      behind_tga += cc::open_picture(files, as_tga, &found).has_value();
    }
    if (i % every == 0 && cells.size() < sheet_cells && img->width > 0)
      cells.emplace_back(name, as_picture(*img));
  }
  for (const std::string& name : cc::files_in(files, "scripts/", ".shader")) {
    ++scripts.found;
    std::string text;
    if (cc::find_config(files, name, text) && !text.empty()) {
      ++scripts.read;
    } else {
      scripts.refuse(name, "it is empty");
    }
  }

  const Kind* kinds[] = {&maps, &models, &pictures, &sounds, &scripts};
  lab::LabTable counts{"What the files hold, opened", {"kind", "files", "read", "not read"}, {}};
  lab::LabTable refused{"Not read", {"kind", "file", "why"}, {}};
  for (const Kind* k : kinds) {
    counts.rows.push_back({k->name, std::to_string(k->found), std::to_string(k->read),
                           std::to_string(k->found - k->read)});
    for (const auto& [file, why] : k->unread) refused.rows.push_back({k->name, file, why});
    std::string key = k->name;
    for (char& c : key) c = char(c - 'A' + 'a');
    l.metric(key, k->found, "count");
    l.metric(key + "-read", k->read, "count");
  }
  l.table(counts);
  l.table(refused);
  l.metric("sources", double(sources.rows.size()), "count");
  l.metric("model-pictures-named", skins_named, "count");
  l.metric("model-pictures-read", skins_read, "count");
  l.metric("jpegs", jpegs, "count");
  l.metric("jpegs-read-by-a-tga-name", behind_tga, "count");

  const std::string from = basedir.empty() ? "the lab's own set" : basedir;
  Picture bars = lab::create_picture(940, 24 + 5 * 42, Rgba{24, 26, 30});
  for (int i = 0; i < 5; ++i) bar(bars, 20 + i * 42, *kinds[i]);
  l.shot({"opened",
          "WHAT THE CONTENT LAYER OPENS",
          "Each bar is every file of one kind the mounted game folder holds: green the ones the "
          "shared open calls read, red the ones they refuse (the table Not read says why).",
          "all green, or every red one a file the game itself would refuse",
          {{"basedir", from}, {"game", id}}},
         bars);
  if (!cells.empty()) {
    l.shot({"pictures",
            "PICTURES READ THROUGH THE CONTENT LAYER",
            "Pictures picked evenly through the set's files, each read by the kind its name ends "
            "in and fitted to a square; alpha is not shown.",
            "pictures that look like textures: no noise, no torn rows, no swapped colours",
            {{"basedir", from}, {"game", id}, {"shown", std::to_string(cells.size())}}},
           sheet(cells));
  }
}

const lab::LabSpec kSpec{
    "content-open",
    lab::LabKind::scenario,
    "plugin:classic",
    "games/shooters_edge/classic/content (the search path by a content row, the open calls)",
    "classic",
    "Mounted as its content row says, what does a game folder hold, and does every map, model, "
    "picture, sound and script in it open by the content layer's shared calls?",
    {
        {"basedir", "",
         "the install: the folder holding the game's base folder (none: a set "
         "built in memory)"},
        {"game", "q3", "the content row: q1, q2, q3 or rtcw"},
        {"sheet", "64", "how many pictures the sheet shows"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
