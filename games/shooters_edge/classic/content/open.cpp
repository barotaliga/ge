// The open calls every shooter game shares (open.hpp).
//
// ge:summary The shared open calls: a model by its kind, a sound, map textures, configs, places
// ge:keywords content open_model open_sound map_textures map_info find_config open_locations
// ge:keywords stand_in skeletal iqm mdl md2 md3 spr sp2 wal replacement-texture open_picture
// ge:skill classic shooter
// ge:test tests/classic_content_open_test.cpp
#include "shooters_edge/classic/content/open.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <map>
#include <utility>

#include "assets/iqm.hpp"
#include "assets/pcx.hpp"
#include "assets/tga.hpp"
#include "audio/sound_file.hpp"
#include "bsp/jpeg.hpp"
#include "bsp/material_face.hpp"
#include "bsp/read.hpp"
#include "bsp/surface_maps.hpp"
#include "bsp/wal.hpp"
#include "core/output.hpp"
#include "core/parallel.hpp"
#include "morph/read.hpp"
#include "morph/skeletal.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/own_art.hpp"
#include "shooters_edge/classic/content/own_maps.hpp"
#include "shooters_edge/classic/content/own_pictures.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

std::string folded(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

std::optional<assets::Image> stand_in(const SearchPath& files, std::span<const std::string> stems,
                                      const std::string& own) {
  std::optional<OwnPicture> got = own_picture(files, stems, own);
  if (!got) return std::nullopt;
  return std::move(got->image);
}

namespace {

// The files a picture by `name` is looked for as, in order: the name's own kind (a `.tga` when it
// names none), then a `.tga`'s `.jpg`.
std::vector<std::string> picture_tries(std::string_view name) {
  std::string path(name);
  const size_t dot = path.rfind('.');
  if (dot == std::string::npos || path.find('/', dot) != std::string::npos) path += ".tga";
  const std::string kind = folded(std::string_view(path).substr(path.rfind('.')));
  std::vector<std::string> tries = {path};
  if (kind == ".tga") tries.push_back(path.substr(0, path.size() - 4) + ".jpg");
  return tries;
}

// How the game of `files` lays out a `.tga`'s rows (profile.hpp's `tga_from_bottom`).
assets::TgaRows tga_rows(const SearchPath& files) {
  return files.tga_from_bottom ? assets::TgaRows::from_bottom : assets::TgaRows::as_said;
}

// The file `at`'s bytes read as the kind of picture its name ends in (a `.tga` by `rows`); a
// picture with no texels, or none (with `fault`), when they do not read.
std::optional<assets::Image> decode_picture(const std::string& at, std::span<const uint8_t> bytes,
                                            assets::TgaRows rows, std::string* fault) {
  const std::string ext = folded(std::string_view(at).substr(at.size() - 4));
  std::optional<assets::Image> img;
  if (ext == ".tga") {
    img = assets::decode_tga(bytes, fault, rows);
  } else if (ext == ".jpg") {
    img = bsp::decode_jpeg(bytes, fault);
  } else if (ext == ".png") {
    img = assets::decode_png(bytes);
    if (!img) *fault = "it is not a PNG this game reads";
  } else if (ext == ".pcx") {
    assets::IndexedImage indexed;
    if (assets::decode_pcx(bytes, at, &indexed, fault) && indexed.palette.size() == 768)
      img = assets::Image{indexed.width, indexed.height, assets::pcx_rgba(indexed)};
    else if (fault->empty())
      *fault = "it holds no palette of its own";
  } else {
    *fault =
        "a picture of a kind this game does not read (" + ext + "); use a .tga, .jpg, .png or .pcx";
  }
  return img;
}

// The pictures of a map a player's own stood in for (`key_of` their names): where each was found.
using OwnFound = std::map<std::string, std::string>;

// A picture's name without its ending, as the player's listings hold it.
std::string key_of(std::string_view name) {
  const size_t dot = name.rfind('.');
  const bool ends = dot != std::string_view::npos && name.find('/', dot) == std::string_view::npos;
  return own_key(ends ? name.substr(0, dot) : name);
}

// Where a player's own of the full-colour picture `name` is looked for: a map's texture in the
// textures' places, any other picture under its own name.
std::vector<std::string> places_over(const SearchPath& files, std::string_view name,
                                     std::string_view map) {
  const std::string key = key_of(name);
  if (key.starts_with("textures/")) return own_places(files, map, key);
  return {key};
}

// The player's own picture over the game's full-colour picture `name`, if there is one.
std::optional<OwnPicture> own_over(const SearchPath& files, std::string_view name,
                                   std::string_view map) {
  if (files.pure || !files.own_shelf) return std::nullopt;
  return own_picture(files, places_over(files, name, map), "the game's own",
                     theirs_of(files, name));
}

bool has_texels(const std::optional<assets::Image>& img) {
  return img && img->width > 0 && img->height > 0;
}

// Pictures by name as `open_picture` reads them, the files found on this thread (the folder
// listings are its own) and decoded side by side: a 46 map's hundreds of textures. The player's own
// for the map stand in, their names in `own`.
std::vector<std::optional<assets::Image>> open_pictures(const SearchPath& files,
                                                        std::span<const std::string> names,
                                                        std::string_view map, OwnFound& own) {
  struct Found {
    std::string at;
    std::vector<uint8_t> store;
    std::span<const uint8_t> bytes;
  };
  std::vector<Found> found(names.size());
  std::vector<std::optional<assets::Image>> out(names.size());
  for (size_t i = 0; i < names.size(); ++i) {
    if (std::optional<OwnPicture> mine = own_over(files, names[i], map)) {
      own.emplace(key_of(names[i]), mine->stem);
      out[i] = std::move(mine->image);
      continue;
    }
    for (std::string& at : picture_tries(names[i])) {
      found[i].bytes = find_file(files, at, found[i].store);
      if (found[i].bytes.empty()) continue;
      found[i].at = std::move(at);
      break;
    }
  }
  std::vector<uint8_t> refused(names.size(), 0);
  const assets::TgaRows rows = tga_rows(files);
  core::parallel_bands(names.size(), [&](size_t begin, size_t end) {
    for (size_t i = begin; i < end; ++i) {
      if (found[i].bytes.empty()) continue;
      std::string fault;
      std::optional<assets::Image> img = decode_picture(found[i].at, found[i].bytes, rows, &fault);
      if (has_texels(img))
        out[i] = std::move(img);
      else
        refused[i] = 1;
    }
  });
  // A file that did not read: the next kind may stand in, as open_picture tries it.
  for (size_t i = 0; i < names.size(); ++i)
    if (refused[i] != 0) out[i] = open_picture(files, names[i]);
  return out;
}

}  // namespace

std::span<const uint8_t> find_art(const SearchPath& files, std::string_view name,
                                  std::vector<uint8_t>& store) {
  if (!own_key(name).ends_with(".tga")) return find_file(files, name, store);
  std::optional<OwnPicture> mine = own_over(files, name, {});
  if (!mine || !has_texels(mine->image)) return find_file(files, name, store);
  assets::Image& img = mine->image;
  const std::string theirs = theirs_of(files, name);
  const vfs::FileRef* packed = vfs::find(files.vfs, theirs);
  const bool boxed = theirs.starts_with("levelshots/") || theirs.starts_with("models/");
  std::vector<uint8_t> bytes;
  if (packed != nullptr && !boxed && vfs::read(files.vfs, *packed, &bytes, nullptr)) {
    const std::optional<assets::Image> pack =
        decode_picture(theirs, bytes, tga_rows(files), nullptr);
    if (pack && has_texels(pack) && (pack->width != img.width || pack->height != img.height)) {
      img.rgba = bsp::resized_picture(img.rgba, uint32_t(img.width), uint32_t(img.height),
                                      uint32_t(pack->width), uint32_t(pack->height));
      img.width = pack->width, img.height = pack->height;
    }
  }
  // Stored from the bottom row, as every reader of the format takes it, whether or not it heeds
  // the header's row order.
  constexpr size_t kOrder = 17;
  constexpr uint8_t kFromTop = 0x20;
  const auto row = ptrdiff_t(img.width) * 4;
  for (ptrdiff_t top = 0, low = img.height - 1; top < low; ++top, --low)
    std::swap_ranges(img.rgba.begin() + top * row, img.rgba.begin() + (top + 1) * row,
                     img.rgba.begin() + low * row);
  store = assets::encode_tga(img);
  store[kOrder] &= uint8_t(~kFromTop);
  return store;
}

uint32_t own_larger(const SearchPath& files, std::string_view name, int w, int h,
                    assets::Image* out) {
  if (w <= 0 || h <= 0) return 0;
  const std::optional<OwnPicture> mine = own_over(files, name, {});
  if (!mine || !has_texels(mine->image)) return 0;
  return fitted_art(mine->image, w, h, kLargestOwnArt, out);
}

void dress_picture(const SearchPath& files, std::string_view map, bsp::MapPicture& p) {
  if (files.pure || !files.own_shelf) return;
  std::vector<std::string> places = places_over(files, p.base, map);
  const std::string theirs = theirs_of(files, p.base);
  if (std::optional<OwnPicture> mine = own_picture(files, places, "the game's own", theirs)) {
    p.own = true;
    p.rgba_width = uint32_t(mine->image.width);
    p.rgba_height = uint32_t(mine->image.height);
    p.rgba = std::move(mine->image.rgba);
    places.insert(places.begin(), std::move(mine->stem));
  }
  p.maps = own_maps(files, places, theirs);
}

std::optional<assets::Image> open_picture(const SearchPath& files, std::string_view name,
                                          std::string* found, std::string* why, bool* own,
                                          std::string_view map) {
  if (why != nullptr) why->clear();
  std::optional<OwnPicture> mine = own_over(files, name, map);
  if (own != nullptr) *own = mine.has_value();
  if (mine) {
    if (found != nullptr) *found = mine->stem;
    return std::move(mine->image);
  }
  std::string said;
  for (const std::string& at : picture_tries(name)) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(files, at, store);
    if (bytes.empty()) continue;
    std::string fault;
    std::optional<assets::Image> img = decode_picture(at, bytes, tga_rows(files), &fault);
    if (has_texels(img)) {
      if (found != nullptr) *found = at;
      return img;
    }
    if (said.empty()) said.append(at).append(" did not read: ").append(fault);
  }
  if (why != nullptr) *why = said;
  return std::nullopt;
}

namespace {

// Whether the file `name` lies in the folder of Quake III Arena or of a mission pack of it.
bool of_third_family(const SearchPath& files, std::string_view name) {
  const vfs::FileRef* at = vfs::find(files.vfs, name);
  const content::Profile* q3 = content::find_profile("q3");
  if (at == nullptr || q3 == nullptr) return false;
  const std::string folder = folded(files.vfs.sources[at->source].game);
  return folder == q3->base_dir || content::find_pack(*q3, folder) != nullptr;
}

// The player's own picture for the texture `p.name` of map `map` (own_pictures.hpp), and the maps
// he gives with it or with the map's own, into `p`.
void replace_picture(const SearchPath& files, std::string_view map, bsp::MapPicture& p) {
  std::vector<std::string> places = own_places(files, map, p.name);
  if (std::optional<OwnPicture> mine = own_picture(files, places, "the map's own " + p.name)) {
    p.rgba_width = static_cast<uint32_t>(mine->image.width);
    p.rgba_height = static_cast<uint32_t>(mine->image.height);
    p.rgba = std::move(mine->image.rgba);
    // Only a wall the game has holes in (`{fence`) is open where the picture is: a pack may keep
    // anything else in its alpha (the big Quake II one a shine), and its walls are solid.
    if (!p.name.starts_with('{'))
      for (size_t i = 3; i < p.rgba.size(); i += 4) p.rgba[i] = 255;
    p.own = true;
    places.insert(places.begin(), std::move(mine->stem));
  }
  p.maps = own_maps(files, places);
}

// The same for the pictures of a 46 map's materials, read already with the player's own in
// (`own`): which of them are, and the maps he gives.
void dress_materials(const SearchPath& files, std::string_view map, const OwnFound& own,
                     std::vector<bsp::MapPicture>& pictures) {
  for (bsp::MapPicture& p : pictures) {
    if (p.base.empty() || p.rgba.empty()) continue;
    std::vector<std::string> places = places_over(files, p.base, map);
    if (const auto mine = own.find(key_of(p.base)); mine != own.end()) {
      p.own = true;
      p.file.clear();  // the enhanced copies are of the game's own picture
      places.insert(places.begin(), mine->second);
    }
    p.maps = own_maps(files, places, theirs_of(files, p.base));
  }
}

// A mod's skeletal model (`.iqm`): read, posed through its clips into frames (a clip a frame
// group, morph/skeletal.hpp), its materials' pictures laid one under another in one skin, each
// found as the material's name (its extension dropped) beside the model, at the files' root, or
// under `textures/`; a material with no picture is the palette's grey.
bool open_skeletal(const SearchPath& files, const std::string& name, std::span<const uint8_t> bytes,
                   OpenedModel& out, std::string& error) {
  const assets::LoadResult read = assets::load_iqm(bytes, name);
  if (!read.ok) {
    error = read.error;
    return false;
  }
  const fs::path dir = fs::path(name).parent_path();
  std::vector<assets::Image> pictures;
  int width = 0, height = 0;
  for (const assets::Material& mat : read.model.materials) {
    const std::string stem = fs::path(mat.name).replace_extension().generic_string();
    const std::string stems[] = {(dir / stem).generic_string(), stem, "textures/" + stem};
    std::optional<assets::Image> img =
        mat.name.empty() ? std::nullopt : stand_in(files, stems, "grey for " + mat.name);
    if (!img) {
      img = assets::Image{8, 8, {}};
      img->rgba.assign(size_t{256}, 128);
    }
    width = std::max(width, img->width);
    height += img->height;
    pictures.push_back(std::move(*img));
  }
  std::vector<std::array<float, 4>> rects;
  assets::Image atlas{width, height, std::vector<uint8_t>(size_t(width) * height * 4, 0)};
  int y = 0;
  for (const assets::Image& img : pictures) {
    for (int r = 0; r < img.height; ++r)
      std::copy_n(img.rgba.begin() + ptrdiff_t(r) * img.width * 4, size_t(img.width) * 4,
                  atlas.rgba.begin() + (ptrdiff_t(y + r) * width) * 4);
    rects.push_back({0, float(y) / float(height), float(img.width) / float(width),
                     float(y + img.height) / float(height)});
    y += img.height;
  }
  if (!morph::bake_skeletal(read.model, name, {.rects = rects}, &out.morph, &error)) return false;
  out.form = ModelForm::morph;
  out.skins.clear();
  if (width > 0 && height > 0) out.skins.push_back(std::move(atlas));
  return true;
}

// The player's picture at `places` as `out`'s next skin (an empty one: the model's own), and the
// maps he gives with it.
void own_skin(const SearchPath& files, std::vector<std::string> places, const std::string& theirs,
              std::string_view over, OpenedModel& out) {
  std::optional<OwnPicture> mine = own_picture(files, places, theirs, over);
  if (mine) places.insert(places.begin(), mine->stem);
  out.skins.push_back(mine ? std::move(mine->image) : assets::Image{});
  out.maps.push_back(own_maps(files, places, over));
}

// A picture the second model family names (a skin, a sprite's frame) read as palette indices; an
// unreadable or missing one says so and is left out.
bool named_picture(const SearchPath& files, const std::string& path, const std::string& model,
                   assets::IndexedImage& out) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, path, store);
  std::string why;
  if (bytes.empty() || !assets::decode_pcx(bytes, path, &out, &why)) {
    core::output::status("content: " + model + "'s picture " + path +
                         (bytes.empty() ? " is not in the files" : " did not read (" + why + ")") +
                         "; it is drawn without it");
    return false;
  }
  return true;
}

}  // namespace

bool map_info(const SearchPath& files, const classic::content::Profile& content,
              std::string_view name, MapInfo& out, std::string& error) {
  const classic::content::AssetKind& maps = content.maps;
  const std::string path = classic::content::asset_path(maps, name);
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = peek_file(files, path, store);
  if (bytes.empty()) {
    error = "There is no " + path + " in the game's files. Type \"maps\" to list the maps.";
    return false;
  }
  bsp::Map m;
  if (!bsp::read_bsp(bytes, &m, &error)) {
    error = path + ": " + error;
    return false;
  }
  out.name = std::string(name);
  out.title = m.entities.empty() ? std::string() : m.entities[0].get("message");
  out.family = m.family;
  out.textures = static_cast<uint32_t>(m.textures.size());
  return true;
}

bool open_model(const SearchPath& files, const std::string& name, OpenedModel& out,
                std::string& error) {
  out = {};
  error.clear();
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, name, store);
  if (bytes.empty()) return false;
  const std::string kind = folded(fs::path(name).extension().string());
  // A skeletal model by its name, or by its first bytes under another name (a mod's stand-in).
  constexpr char kSkeletal[16] = "INTERQUAKEMODEL";
  if (kind == ".iqm" || (bytes.size() >= 16 && std::memcmp(bytes.data(), kSkeletal, 16) == 0))
    return open_skeletal(files, name, bytes, out, error);
  if (kind == ".mdl") {
    if (!morph::read_model(bytes, name, &out.morph, &error)) return false;
    out.form = ModelForm::morph;
    // The player's picture stands in for each of its skins: "<model>_<skin>" beside the model, or
    // the model's plain name and the skin under textures/.
    const std::string plain = fs::path(name).stem().string();
    for (size_t s = 0; s < out.morph.skins.size(); s++) {
      const std::string nth = "_" + std::to_string(s);
      std::vector<std::string> places = {name, "textures/models/" + plain, "textures/" + plain};
      for (std::string& place : places) place += nth;
      own_skin(files, std::move(places), "the model's own skin " + std::to_string(s), "", out);
    }
    return true;
  }
  if (kind == ".md2") {
    if (!morph::read_model(bytes, name, &out.morph, &error)) return false;
    out.form = ModelForm::morph;
    // Its skins are the game's pictures, by name: read into the model as palette indices.
    for (const std::string& path : out.morph.skin_paths) {
      assets::IndexedImage img;
      if (!named_picture(files, path, name, img)) continue;
      out.morph.skins.push_back(
          {img.width, img.height, std::move(img.indices), 0.0f, int(out.morph.skins.size())});
      own_skin(files, {key_of(path)}, "the game's own " + path, "", out);
    }
    return true;
  }
  if (kind == ".md3" || kind == ".mdc") {
    if (!morph::read_model(bytes, name, &out.morph, &error)) return false;
    out.form = ModelForm::morph;
    out.own_colours = true;
    const bool own = of_third_family(files, name);
    // Its skin is a full-colour picture, named by its first surface: read beside the model.
    // A surface that names none takes its picture from elsewhere (a skin file).
    for (const std::string& path : out.morph.skin_paths) {
      std::string why;
      std::optional<assets::Image> img;
      bool mine = false;
      if (!path.empty()) img = open_picture(files, path, nullptr, &why, &mine);
      if (mine) out.own_colours = false;
      if (!img && !path.empty()) {
        std::string said = "content: ";
        said.append(name).append("'s picture ").append(path);
        if (why.empty())
          said.append(" is not in the files");
        else
          said.append(": ").append(why);
        said.append("; it is drawn without it");
        core::output::status(said);
      }
      // The game's own pictures say in their alpha where a second picture shows under the paint
      // (its boxes' chrome bands), not where the model is open: drawn alone, the paint is whole.
      if (img && own)
        for (size_t i = 3; i < img->rgba.size(); i += 4) img->rgba[i] = 255;
      out.skins.push_back(img ? std::move(*img) : assets::Image{});
      out.maps.push_back(path.empty()
                             ? bsp::SurfaceMaps{}
                             : own_maps(files, std::vector{key_of(path)}, theirs_of(files, path)));
    }
    return true;
  }
  if (kind == ".spr" || kind == ".sp2") {
    if (!morph::read_sprite(bytes, name, &out.sprite, &error)) return false;
    out.form = ModelForm::sprite;
    for (morph::SpriteFrame& f : out.sprite.frames) {
      assets::IndexedImage img;
      if (f.picture.empty() || !named_picture(files, f.picture, name, img)) continue;
      f.width = img.width;
      f.height = img.height;
      f.indices = std::move(img.indices);
    }
    // A frame whose picture is missing is dropped; a sprite with none left is not drawn.
    std::erase_if(out.sprite.frames, [](const morph::SpriteFrame& f) { return f.indices.empty(); });
    if (out.sprite.frames.empty()) {
      error = "none of its frames' pictures read";
      return false;
    }
    return true;
  }
  if (kind == ".bsp") {
    if (!bsp::read_bsp(bytes, &out.brush, &error)) return false;
    out.form = ModelForm::brush;
    return true;
  }
  error = "a model of a kind this game does not draw (" + kind +
          "); use a .mdl, .md2, .md3, .mdc, .iqm, .spr, .sp2 or .bsp";
  return false;
}

bool open_sound(const SearchPath& files, const classic::content::Profile& content,
                const std::string& name, audio::Pcm& out, std::string& error) {
  error.clear();
  const std::string path = std::string(content.sounds.dir) + name;
  std::vector<uint8_t> store;
  std::string found = path;
  const std::span<const uint8_t> bytes = find_sound(files, path, store, &found);
  if (bytes.empty()) return false;
  return audio::read_sound_mono(bytes, found, &out, &error);
}

bool find_config(const SearchPath& files, std::string_view name, std::string& text) {
  if (name.empty() || name.find("..") != std::string_view::npos) return false;  // in the files
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, name, store);
  if (bytes.empty()) return false;
  text.assign(bytes.begin(), bytes.end());
  return true;
}

bool open_entity_file(const SearchPath& files, std::span<const std::string> candidates,
                      std::string& text, std::vector<bsp::Entity>& parsed, std::string& said) {
  said.clear();
  for (const std::string& file : candidates) {
    if (file.find("..") != std::string::npos) continue;  // in the files
    std::vector<uint8_t> store;
    const std::span<const uint8_t> got = find_file(files, file, store);
    if (got.empty()) continue;
    if (got.size() < 2) {
      said = "Couldn't load entity string from " + file;
      said.append(": File too small");
      return false;
    }
    std::string read(got.begin(), got.end());
    std::vector<bsp::Entity> ents;
    std::string why;
    if (!bsp::parse_entities(read, &ents, &why)) {
      said = "Couldn't load entity string from " + file;
      said.append(": ").append(why);
      return false;
    }
    text = std::move(read);
    parsed = std::move(ents);
    said = "Loaded entity string from " + file;
    return true;
  }
  return false;
}

bool open_locations(const SearchPath& files, std::string_view map, ge::classic::Locs& out) {
  std::string path = "locs/";
  path.append(map).append(".loc");
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, path, store);
  if (bytes.empty()) return false;
  const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  if (ge::classic::parse_locs(text, out) == 0) return false;
  out.from = path;
  return true;
}

std::vector<bsp::MapPicture> map_textures(const SearchPath& files, std::string_view map,
                                          std::span<const uint8_t> map_file,
                                          std::vector<uint8_t>& store, bool light_played,
                                          const bsp::MaterialOptions& reads,
                                          const bsp::MaterialOptions* guests) {
  // A map that carries its pictures (29, BSP2) gives them; any other family's are its wall
  // texture files, found by the textures' names in whichever game's files are open, so a map of
  // one game's family draws in another's folder. A picture file of the same name stands in.
  std::vector<bsp::MapPicture> out;
  const HoldFolderListings listed;
  if (files.own_shelf) refresh_own(files);  // the player's folders as they are now
  if (bsp::carries_pictures(map_file)) {
    out = bsp::read_map_pictures(map_file);
  } else {
    bsp::Map m;
    std::string error;
    if (!bsp::read_bsp(map_file, &m, &error)) return out;
    if (m.family == bsp::Family::v46) {
      // A 46 map's textures are materials: each read as the one picture a face shows, with how
      // the face is drawn (bsp/material_face.hpp).
      const MaterialSet set = open_materials(files, reads, {}, guests);
      OwnFound own;
      out = bsp::material_pictures(
          m, set.book,
          [&](std::string_view name, assets::Image* to) {
            bool mine = false;
            std::string at;
            std::optional<assets::Image> img = open_picture(files, name, &at, nullptr, &mine, map);
            if (!img) return false;
            if (mine) own.emplace(key_of(name), at);
            *to = std::move(*img);
            return true;
          },
          light_played,
          [&](std::span<const std::string> names) {
            return open_pictures(files, names, map, own);
          });
      if (files.own_shelf) dress_materials(files, map, own, out);
      return out;
    }
    // Every file's bytes first (a loose file's copied into `store`, which then never grows
    // again), then the views into them.
    std::vector<std::span<const uint8_t>> views(m.textures.size());
    std::vector<std::pair<size_t, size_t>> copied(m.textures.size(), {SIZE_MAX, 0});
    for (size_t i = 0; i < m.textures.size(); ++i) {
      std::vector<uint8_t> one;
      const std::span<const uint8_t> bytes =
          find_file(files, bsp::wal_path(m.textures[i].name), one);
      if (bytes.empty()) continue;
      if (one.empty()) {
        views[i] = bytes;  // a view into a pack
      } else {
        copied[i] = {store.size(), one.size()};
        store.insert(store.end(), one.begin(), one.end());
      }
    }
    for (size_t i = 0; i < copied.size(); ++i)
      if (copied[i].first != SIZE_MAX)
        views[i] = std::span<const uint8_t>(store).subspan(copied[i].first, copied[i].second);
    std::vector<std::string> faults;
    out = bsp::wal_pictures(m, views, &faults);
    if (!faults.empty())
      core::output::status("content: " + std::to_string(faults.size()) + " of " +
                           std::to_string(m.textures.size()) + " textures of " + std::string(map) +
                           " are drawn as checks (the first: " + faults[0] +
                           "); check that the game's packs are whole");
  }
  for (bsp::MapPicture& p : out)
    if (!p.name.empty()) replace_picture(files, map, p);
  return out;
}

}  // namespace ge::classic::content
