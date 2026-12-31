// What a page's picture has of the upscaled graphics (finer.hpp).
//
// ge:summary A pack's names led to the cache's files, each halved to a page's size and packed once
// ge:keywords hub finer pack_picture halve jpeg zstd relief glow alpha gfx-wad map-textures
// ge:skill net enhance
// ge:test tests/shooters_edge_hub_finer_test.cpp
#include "shooters_edge/hub/finer.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>

#include "assets/image.hpp"
#include "bsp/read.hpp"
#include "capture/jpeg.hpp"
#include "core/side_work.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/layout.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/enhance/sent.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "shooters_edge/hub/enhancer.hpp"
#include "shooters_edge/hub/installs.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/zstd.hpp"

namespace shooters_edge::hub {

namespace fs = std::filesystem;
namespace pf = profiles;
using ge::assets::Image;
using ge::classic::SentPart;

namespace {

constexpr int kColourQuality = 80, kReliefQuality = 80, kPictureQuality = 88;
// A picture of this many pixels is a screen's: it is stretched over the page, not read up close.
constexpr int64_t kScreenPixels = int64_t{1024} * 768;
// Where the packed copies are kept. Its number goes up with every change of how they are packed.
constexpr const char* kPacked = "packed-3";
constexpr const char* kPackedBefore[] = {"packed", "packed-2"};
constexpr ge::vfs::ZstdLevel kEdges{15};
constexpr uint8_t kGlows = 24;  // what `cached_texture` takes for a texel that glows

std::string lower(std::string_view s) {
  std::string out(s);
  std::ranges::transform(out, out.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return out;
}

bool any_of(std::string_view name, std::initializer_list<std::string_view> endings) {
  return std::ranges::any_of(endings, [&](std::string_view e) { return name.ends_with(e); });
}

std::vector<uint8_t> bytes_of(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// `p` at half its size, each texel the mean of four; a relief's directions average as well as its
// heights do at this step.
Image halved(const Image& p) {
  Image out{std::max(p.width / 2, 1), std::max(p.height / 2, 1), {}};
  out.rgba.resize(size_t(out.width) * size_t(out.height) * 4);
  const int dx = p.width > 1 ? 1 : 0, dy = p.height > 1 ? 1 : 0;
  for (int y = 0; y < out.height; ++y)
    for (int x = 0; x < out.width; ++x)
      for (int c = 0; c < 4; ++c) {
        const auto at = [&](int ax, int ay) {
          return int(
              p.rgba[(size_t(y * 2 * dy + ay) * size_t(p.width) + size_t(x * 2 * dx + ax)) * 4 +
                     size_t(c)]);
        };
        out.rgba[(size_t(y) * size_t(out.width) + size_t(x)) * 4 + size_t(c)] =
            uint8_t((at(0, 0) + at(dx, 0) + at(0, dy) + at(dx, dy) + 2) / 4);
      }
  return out;
}

// `p` halved, or as it is when a side is odd (the reader draws a half back out by two).
Image half_of(const Image& p) { return p.width % 2 == 0 && p.height % 2 == 0 ? halved(p) : p; }

// See-through in sixteen steps, both ends kept: an outline's edge needs no more, and packs to a
// quarter.
void in_steps(std::vector<uint8_t>& one) {
  for (uint8_t& v : one) v = uint8_t((v * 15 + 127) / 255 * 17);
}

std::vector<uint8_t> channel(const Image& p, size_t c) {
  std::vector<uint8_t> out(p.rgba.size() / 4);
  for (size_t i = 0; i < out.size(); ++i) out[i] = p.rgba[i * 4 + c];
  return out;
}

// One channel as a grey picture, for the encoder.
std::vector<uint8_t> grey(std::span<const uint8_t> one) {
  std::vector<uint8_t> out(one.size() * 4, 255);
  for (size_t i = 0; i < one.size(); ++i) out[i * 4] = out[i * 4 + 1] = out[i * 4 + 2] = one[i];
  return out;
}

// Whether the cache's `path` is a picture of the status bar's or the menus', in the game `row`.
bool is_flat(const ge::classic::content::Profile* row, std::string_view path) {
  const auto in = [path](std::string_view folder) {
    const std::string at = std::string(ge::classic::kDropIn) + "/" + std::string(folder);
    return !folder.empty() && path.starts_with(at);
  };
  if (in("textures/wad/") || in("textures/charsets/")) return true;
  return row != nullptr && (in(row->pictures.dir) || std::ranges::any_of(row->more_pictures, in));
}

// The cache's file `path` packed, by what it is (its place says), to be laid down as `as`.
std::vector<uint8_t> packed(const fs::path& dir, std::string_view id, const std::string& path,
                            const std::string& as) {
  const ge::classic::content::Profile* row = ge::classic::content::find_profile(id);
  std::optional<Image> p = ge::assets::decode_png(bytes_of(dir / path));
  if (!p || p->width <= 0 || p->height <= 0) return {};
  // A picture of the status bar's or the menus' is laid out by its whole scale: it keeps its size.
  const bool laid_out = is_flat(row, path);
  while (!laid_out && std::max(p->width, p->height) > kLongestSide && p->width % 2 == 0 &&
         p->height % 2 == 0)
    p = halved(*p);
  if (std::max(p->width, p->height) > 0xffff) return {};
  ge::classic::SentPicture out;
  out.path = std::string(id) + "/" + as;
  out.width = uint16_t(p->width);
  out.height = uint16_t(p->height);
  const auto jpeg = [&](const Image& of, int quality, bool subsample) {
    out.colour = SentPart::jpeg;
    out.colour_bytes = ge::capture::encode_jpeg(of.width, of.height, of.rgba, quality, subsample);
  };
  const auto sharp = [&](std::span<const uint8_t> one) {
    out.fourth = SentPart::zstd;
    out.fourth_bytes = ge::vfs::zstd_pack(one, kEdges);
  };
  if (path.ends_with("_luma.png")) {
    std::vector<uint8_t> lit(p->rgba.size() / 4);
    for (size_t i = 0; i < lit.size(); ++i)
      lit[i] =
          std::max({p->rgba[i * 4], p->rgba[i * 4 + 1], p->rgba[i * 4 + 2]}) > kGlows ? 255 : 0;
    sharp(lit);
  } else if (path.starts_with("relief/")) {
    // Bumps are soft, and light only bends over them: half the colours' size does.
    const Image half = half_of(*p);
    jpeg(half, kReliefQuality, false);
    out.fourth = SentPart::jpeg;
    out.fourth_bytes = ge::capture::encode_jpeg(half.width, half.height, grey(channel(half, 3)),
                                                kReliefQuality, true);
  } else {
    // The fourth channel is what is seen through it.
    if (laid_out) {
      // A full-colour game's screen is 640 wide: four times that is past any page, so its colours
      // go at half and its outlines, which make them sharp, whole. A palette game's is 320 wide.
      const bool wide = row != nullptr && row->palette.empty();
      const bool screen = int64_t{p->width} * p->height >= kScreenPixels;
      jpeg(wide || screen ? half_of(*p) : *p, kPictureQuality, false);
    } else {
      jpeg(*p, kColourQuality, true);
    }
    if (std::vector<uint8_t> a = channel(*p, 3);
        std::ranges::any_of(a, [](uint8_t v) { return v != 255; })) {
      if (laid_out) in_steps(a);
      sharp(a);
    }
  }
  return ge::classic::write_sent(out);
}

// The packed copy kept beside the cache, made when it is missing or older than what it is of.
std::vector<uint8_t> kept(const FinerPath& of, std::string_view id) {
  const fs::path& dir = of.under;
  const fs::path at = dir / kPacked / (of.as + ".gep");
  std::error_code ec, none;
  const auto made = fs::last_write_time(at, ec);
  const auto from = fs::last_write_time(dir / of.path, none);
  if (none) return {};
  if (!ec && made >= from)
    if (std::vector<uint8_t> b = bytes_of(at); ge::classic::is_sent(b)) return b;
  std::vector<uint8_t> b = packed(dir, id, of.path, of.as);
  if (b.empty()) return b;
  fs::create_directories(at.parent_path(), ec);
  ge::classic::write_whole(at, b);  // a full disk: packed again next time
  return b;
}

// A short name for `path`, one a browser's pack has room for.
std::string short_name(std::string_view path) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (const char c : path) h = (h ^ uint8_t(c)) * 0x100000001b3ull;
  char out[32];
  std::snprintf(out, sizeof out, "finer/%016llx.gep", static_cast<unsigned long long>(h));
  return out;
}

void add_map(const client::SearchPath& files, const std::string& name, FinerNames& out) {
  std::vector<uint8_t> store;
  std::string why;
  ge::bsp::Map map;
  const std::span<const uint8_t> bytes = ge::classic::content::find_file(files, name, store);
  if (bytes.empty() || !ge::bsp::read_bsp(bytes, &map, &why)) return;
  for (const ge::bsp::Texture& t : map.textures)
    if (!t.sky && !t.name.empty()) out.textures.insert(lower(t.name));
}

// Every picture in the folder `at` below `dir`, by its path there.
std::vector<std::string> pictures_in(const fs::path& dir, const fs::path& at) {
  std::vector<std::string> out;
  std::error_code ec;
  for (fs::directory_iterator it(dir / at, ec), end; !ec && it != end; it.increment(ec))
    if (it->path().extension() == ".png")
      out.push_back((at / it->path().filename()).generic_string());
  return out;
}

}  // namespace

FinerNames finer_names(const client::SearchPath& files, std::span<const std::string> names) {
  FinerNames out;
  for (const std::string& raw : names) {
    const std::string name = lower(raw);
    const std::string stem = name.substr(0, name.rfind('.'));
    if (name.ends_with(".bsp")) {
      add_map(files, raw, out);
    } else if (name.ends_with(".wad")) {
      out.every_picture = true;
    } else if (any_of(name, {".mdl", ".md2", ".md3", ".spr", ".sp2"})) {
      out.models.insert(ge::classic::safe_name(ge::classic::model_name(name)));
    } else if (any_of(name, {".tga", ".jpg", ".png", ".pcx", ".wal", ".lmp"})) {
      out.pictures.insert(stem);
    }
  }
  return out;
}

std::vector<FinerPath> finer_paths(const fs::path& dir, const FinerNames& of) {
  namespace gc = ge::classic;
  const std::vector<fs::path> dirs = gc::program_dirs(dir);
  std::map<std::string, FinerPath> found;  // by the path it is laid down as
  std::error_code ec;
  // `file` of the first folder that has it, with its glow and its relief out of the same one.
  const auto picture = [&](const fs::path& file) {
    for (const fs::path& d : dirs) {
      if (!fs::is_regular_file(d / file, ec)) continue;
      for (const fs::path& at : {file, gc::luma_file(file), gc::relief_file(file)})
        if (const std::string path = at.generic_string(); fs::is_regular_file(d / at, ec))
          found.try_emplace(path, FinerPath{d, path, path});
      return;
    }
  };
  if (of.every_picture)
    for (const fs::path& d : dirs)
      for (const char* name : {"sbar", "conchars"})
        for (std::string& path : pictures_in(d, gc::picture_file(name).parent_path()))
          found.try_emplace(path, FinerPath{d, path, path});
  for (const std::string& t : of.textures) picture(gc::texture_file(t));
  for (const std::string& p : of.pictures) {
    picture(gc::painted_file(p + ".png"));
    picture(gc::texture_file(p));
  }
  for (const std::string& m : of.models)
    for (const fs::path& d : dirs) {
      const std::vector<fs::path> skins = gc::skin_files(d, m);
      for (size_t k = 0; k < skins.size(); ++k) {
        // Numbered, whatever the game calls them: a page has no list of them.
        const fs::path as = gc::skin_file(m, k);
        for (const auto& [at, to] :
             {std::pair{skins[k], as}, std::pair{gc::luma_file(skins[k]), gc::luma_file(as)}})
          if (fs::is_regular_file(d / at, ec))
            found.try_emplace(to.generic_string(),
                              FinerPath{d, at.generic_string(), to.generic_string()});
      }
      if (!skins.empty()) break;
    }
  std::vector<FinerPath> out;
  out.reserve(found.size());
  for (auto& [as, path] : found) out.push_back(std::move(path));
  return out;
}

FinerFiles finer_of(std::string_view id, std::span<const FinerPath> paths) {
  std::set<fs::path> folders;
  for (const FinerPath& p : paths) folders.insert(p.under);
  for (const fs::path& f : folders) {  // copies packed another way: nobody reads them any more
    std::error_code ec;
    for (const char* before : kPackedBefore) fs::remove_all(f / before, ec);
  }
  FinerFiles out(paths.size());
  ge::core::run_pieces(paths.size(), {.beside_a_game = true}, {},
                       [&](size_t i) { out[i] = {short_name(paths[i].as), kept(paths[i], id)}; });
  std::erase_if(out, [](const auto& f) { return f.second.empty(); });
  return out;
}

bool hub_finer_files(std::string_view content, std::string_view game,
                     std::span<const std::string> names, FinerFiles& out, bool& more) {
  more = false;
  const pf::GameProfile* g = pf::find_game(game.empty() ? pf::home_game().id : game);
  if (g == nullptr) return false;
  client::SearchPath files;
  std::string why;
  if (!open_hub_content(content, g->id, files, why)) return false;
  const FinerNames of = finer_names(files, names);
  enhance_shown(content, g->id);
  // As the pipeline calls what it makes (`RunOptions::sooner`).
  std::set<std::string> own;
  for (const std::string& m : of.models) own.insert("models/" + m);
  for (const std::string& t : of.textures) own.insert("textures/" + ge::classic::safe_name(t));
  for (const std::string& p : of.pictures)
    for (const char* set : {"textures/", "skins/"}) own.insert(set + ge::classic::safe_name(p));
  hub_enhancer().sooner(std::string(g->id), own);
  // Asked before the cache is read, so what is made in between is asked for again.
  more = hub_enhancer().making(g->id);
  if (const fs::path dir = ge::classic::content_cache(files); !dir.empty())
    out = finer_of(pf::content_of(*g).id, finer_paths(dir, of));
  return more || !out.empty();
}

}  // namespace shooters_edge::hub
