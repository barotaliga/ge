// The cache read back by a game (cached.hpp).
//
// ge:summary Reads the enhanced cache back: the pack's folder, textures, skins and pictures by name
// ge:keywords classicenhance cache read find_cache cached_texture cached_skins albedo emissive
// ge:keywords cached_surface relief cached_picture pictures enhanced hud menu conchars
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_cached_test.cpp
#include "shooters_edge/classic/enhance/cached.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

#include "assets/sha256.hpp"
#include "core/parallel.hpp"
#include "core/read_file.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/room.hpp"
#include "shooters_edge/classic/enhance/sent.hpp"
#include "shooters_edge/classic/enhance/stored_png.hpp"

namespace ge::classic {

namespace fs = std::filesystem;

namespace {

// The picture at `path` as a hub sent it (sent.hpp), or as any PNG.
std::optional<lab::Picture> read_packed(const std::string& path) {
  std::vector<uint8_t> bytes;
  if (!core::read_file(path, bytes) || !is_sent(bytes)) return lab::read_png(path);
  std::optional<assets::Image> sent = read_sent(bytes);
  if (!sent) return {};
  lab::Picture p;
  p.width = sent->width;
  p.height = sent->height;
  p.rgba = std::move(sent->rgba);
  return p;
}

// The cache's picture at `path`: straight off the disk as the cache writes them, else one packed
// by a hub or by hand. Nothing when it is missing or damaged.
std::optional<lab::Picture> read_picture(const std::string& path) {
  StoredPng png;
  if (!png.open(path)) return read_packed(path);
  lab::Picture p;
  p.width = png.width;
  p.height = png.height;
  const size_t stride = size_t(png.width) * 4;
  p.rgba.resize(stride * size_t(png.height));
  for (size_t y = 0; y < size_t(png.height); ++y)
    if (!png.row(&p.rgba[y * stride])) return {};
  return p;
}

// The relief of an earlier cache packed as its three pictures are read, a row of each at a time;
// false when one of them is not as the cache writes them.
bool packed_relief(const fs::path& at, uint32_t w, uint32_t h, std::vector<uint8_t>& rgba) {
  StoredPng normal, height, rough;
  for (const auto& [png, name] :
       {std::pair{&normal, "normal.png"}, std::pair{&height, "height.png"},
        std::pair{&rough, "roughness.png"}})
    if (!png->open(at / name) || uint32_t(png->width) != w || uint32_t(png->height) != h)
      return false;
  const size_t stride = size_t(w) * 4;
  std::vector<uint8_t> hv(stride), rv(stride);
  rgba.resize(stride * h);
  for (uint32_t y = 0; y < h; ++y) {
    uint8_t* to = &rgba[y * stride];
    if (!normal.row(to) || !height.row(hv.data()) || !rough.row(rv.data())) return false;
    const uint8_t* const deep = hv.data();
    const uint8_t* const dull = rv.data();
    for (size_t i = 0; i < stride; i += 4) {
      to[i + 2] = deep[i];
      to[i + 3] = dull[i];
    }
  }
  return true;
}

// The multiple of w x h a picture is at (1, 2, 4 or 8); 0 when it is none of them.
uint32_t scale_of(const lab::Picture& p, uint32_t w, uint32_t h) {
  for (uint32_t k : {1u, 2u, 4u, 8u}) {
    if (uint32_t(p.width) == w * k && uint32_t(p.height) == h * k) return k;
  }
  return 0;
}

// Whether the game has room for `p`, kept at `at` (room.hpp).
bool room_for(PictureKind kind, const fs::path& at, const lab::Picture& p, uint32_t times = 1) {
  return picture_fits(kind, at.string(), uint32_t(p.width), uint32_t(p.height), times);
}

// A row of `colour` with alpha 255 where the row of `glow` is lit, 0 elsewhere.
void mark_row(uint8_t* colour, const uint8_t* glow, size_t bytes) {
  for (size_t i = 0; i < bytes; i += 4) {
    const uint8_t most = std::max({glow[i], glow[i + 1], glow[i + 2]});
    colour[i + 3] = most > 24 ? 255 : 0;
  }
}

// `colour` with alpha 255 where the glow picture at `path` (the same size) is lit, 0 elsewhere and
// where there is no such picture.
void mark_glow(lab::Picture& colour, const fs::path& path) {
  const size_t stride = size_t(colour.width) * 4;
  const auto none = [&] {
    for (size_t i = 3; i < colour.rgba.size(); i += 4) colour.rgba[i] = 0;
  };
  std::error_code ec;
  if (!fs::exists(path, ec)) return none();
  // A row at a time as the cache writes it.
  StoredPng png;
  if (png.open(path)) {
    if (png.width != colour.width || png.height != colour.height) return none();
    std::vector<uint8_t> row(stride);
    for (size_t y = 0; y < size_t(png.height); ++y) {
      if (!png.row(row.data())) return none();
      mark_row(&colour.rgba[y * stride], row.data(), stride);
    }
    return;
  }
  const std::optional<lab::Picture> glow = read_packed(path.string());
  if (!glow || glow->width != colour.width || glow->height != colour.height) return none();
  mark_row(colour.rgba.data(), glow->rgba.data(), colour.rgba.size());
}

// A pack's SHA-256, worked once for the bytes at one place: a game asks for its cache folder each
// time it makes a map's world, reads its pictures and starts its enhancing, and a full pack takes
// nearly half a second to hash. Keyed by where the bytes are, how many, and a probe of their first
// and last 64 KiB, so bytes freed and others put in their place are hashed afresh.
struct Digested {
  const uint8_t* at = nullptr;
  size_t size = 0;
  uint64_t probe = 0;
  std::string sha256;
};

uint64_t probe_of(std::span<const uint8_t> b) {
  uint64_t h = 1469598103934665603ull;
  const size_t edge = std::min<size_t>(b.size(), 65536);
  for (size_t i = 0; i < edge; ++i) h = (h ^ b[i]) * 1099511628211ull;
  for (size_t i = b.size() - edge; i < b.size(); ++i) h = (h ^ b[i]) * 1099511628211ull;
  return h;
}

std::string pack_digest(std::span<const uint8_t> pack) {
  static std::mutex mutex;
  static std::vector<Digested> known;
  const uint64_t probe = probe_of(pack);
  {
    const std::lock_guard lock(mutex);
    for (const Digested& d : known)
      if (d.at == pack.data() && d.size == pack.size() && d.probe == probe) return d.sha256;
  }
  std::string sha = assets::sha256_hex(pack);
  const std::lock_guard lock(mutex);
  if (known.size() >= 16) known.erase(known.begin());
  known.push_back({pack.data(), pack.size(), probe, sha});
  return sha;
}

// A pack's digest kept on disk across runs (the root's kDigestsFile, a line a pack): the file's
// path, size, write time and probe, then the digest. A full game's first pack is hundreds of
// megabytes; hashing it at every start was most of a map's first load.
constexpr const char* kDigestsFile = "pack-digests.tsv";
constexpr size_t kDigestsKept = 64;

struct KeptDigest {
  uint64_t size = 0;
  int64_t time = 0;
  uint64_t probe = 0;
  std::string sha256;
  std::string path;
};

std::vector<KeptDigest> read_kept_digests(const fs::path& base) {
  std::vector<KeptDigest> out;
  std::ifstream in(base / kDigestsFile);
  KeptDigest d;
  while (in >> d.size >> d.time >> d.probe >> d.sha256 && std::getline(in, d.path)) {
    if (!d.path.empty() && d.path.front() == '\t') d.path.erase(0, 1);
    if (d.sha256.size() == 64 && !d.path.empty()) out.push_back(d);
  }
  return out;
}

// Written beside and renamed over, so a reader never sees half a file.
void write_kept_digests(const fs::path& base, const std::vector<KeptDigest>& kept) {
  const fs::path to = base / kDigestsFile;
  fs::path tmp = to;
  tmp += ".tmp";
  {
    std::ofstream out(tmp, std::ios::trunc);
    if (!out) return;
    for (const KeptDigest& d : kept)
      out << d.size << '\t' << d.time << '\t' << d.probe << '\t' << d.sha256 << '\t' << d.path
          << '\n';
    if (!out) return;
  }
  std::error_code ec;
  fs::rename(tmp, to, ec);
  if (ec) fs::remove(tmp, ec);
}

// The file's size and write time, or false when it cannot be read.
bool file_stamp(const std::string& path, uint64_t* size, int64_t* time) {
  std::error_code ec;
  const uintmax_t n = fs::file_size(path, ec);
  if (ec) return false;
  const fs::file_time_type t = fs::last_write_time(path, ec);
  if (ec) return false;
  *size = uint64_t(n);
  *time = int64_t(t.time_since_epoch().count());
  return true;
}

// Whether any folder under the cache root holds a finished textures' or pictures' stage: with none,
// no pack's folder can, so a game that was never enhanced hashes nothing to find that out.
bool any_enhanced(const fs::path& base) {
  std::error_code ec;
  for (fs::directory_iterator it(base, ec), end; !ec && it != end; it.increment(ec)) {
    if (!it->is_directory(ec)) continue;
    if (!recorded_key(it->path(), "textures").empty() ||
        !recorded_key(it->path(), "pictures").empty())
      return true;
  }
  return false;
}

// Whether the pack's own texture `name` is left to the pack (a liquid, the sky).
bool left_to_pack(std::string_view name) {
  return name.empty() || name[0] == '*' ||
         (name.size() >= 3 && (name[0] | 0x20) == 's' && (name[1] | 0x20) == 'k' &&
          (name[2] | 0x20) == 'y');
}

// The first of `dir`'s folders (cache.hpp's `program_dirs`) that holds `file`, or the last.
fs::path holding(const fs::path& dir, const fs::path& file) {
  const std::vector<fs::path> dirs = program_dirs(dir);
  std::error_code ec;
  for (const fs::path& d : dirs)
    if (dirs.size() > 1 && fs::exists(d / file, ec)) return d;
  return dirs.back();
}

}  // namespace

fs::path find_cache(std::span<const uint8_t> pack, const fs::path& root) {
  const std::span<const uint8_t> one[] = {pack};
  return find_cache(std::span<const std::span<const uint8_t>>(one), root);
}

fs::path find_cache(std::span<const std::span<const uint8_t>> packs, const fs::path& root) {
  return find_cache(packs, {}, root);
}

fs::path find_cache(std::span<const std::span<const uint8_t>> packs,
                    std::span<const std::string> paths, const fs::path& root) {
  const fs::path base = root.empty() ? default_cache_root() : root;
  if (base.empty() || packs.empty() || packs[0].empty() || !any_enhanced(base)) return {};
  // A pack whose file is as it was when its digest was kept takes the kept digest.
  std::vector<std::string> digests(packs.size());
  std::vector<KeptDigest> kept =
      paths.empty() ? std::vector<KeptDigest>{} : read_kept_digests(base);
  std::vector<KeptDigest> stamps(packs.size());
  for (size_t i = 0; i < packs.size() && i < paths.size(); ++i) {
    KeptDigest& st = stamps[i];
    if (paths[i].empty() || !file_stamp(paths[i], &st.size, &st.time) || st.size != packs[i].size())
      continue;
    st.path = paths[i];
    st.probe = probe_of(packs[i]);
    for (const KeptDigest& d : kept)
      if (d.path == st.path && d.size == st.size && d.time == st.time && d.probe == st.probe)
        digests[i] = d.sha256;
  }
  // Each pack left on its own worker: a full game's packs are hundreds of megabytes.
  core::parallel_bands(packs.size(), [&](size_t lo, size_t hi) {
    for (size_t i = lo; i < hi; ++i)
      if (digests[i].empty()) digests[i] = pack_digest(packs[i]);
  });
  bool added = false;
  for (size_t i = 0; i < packs.size(); ++i) {
    KeptDigest& st = stamps[i];
    if (st.path.empty() || st.sha256 == digests[i]) continue;
    const auto same = std::find_if(kept.begin(), kept.end(), [&](const KeptDigest& d) {
      return d.path == st.path && d.sha256 == digests[i] && d.size == st.size &&
             d.time == st.time && d.probe == st.probe;
    });
    if (same != kept.end()) continue;
    std::erase_if(kept, [&](const KeptDigest& d) { return d.path == st.path; });
    st.sha256 = digests[i];
    kept.push_back(st);
    added = true;
  }
  if (added) {
    if (kept.size() > kDigestsKept) kept.erase(kept.begin(), kept.end() - kDigestsKept);
    write_kept_digests(base, kept);
  }
  const fs::path dir = pack_dir(base, set_key(digests));
  // A cache that holds either the textures or the pictures (a run of one stage alone) is found.
  const bool any = !recorded_key(dir, "textures").empty() || !recorded_key(dir, "pictures").empty();
  return any ? dir : fs::path{};
}

fs::path texture_folder(const fs::path& dir, std::string_view name) {
  const fs::path at = fs::path("textures") / safe_name(std::string(name));
  return holding(dir, at / "albedo.png") / at;
}

bool cached_texture(const fs::path& dir, std::string_view name, uint32_t w, uint32_t h,
                    std::vector<uint8_t>* rgba) {
  if (dir.empty() || left_to_pack(name)) return false;
  const fs::path at = texture_folder(dir, name);
  std::optional<lab::Picture> colour = read_picture((at / "albedo.png").string());
  if (!colour || scale_of(*colour, w, h) == 0) return false;
  std::error_code ec;
  const uint32_t times = fs::exists(at / kReliefFile, ec) ? 2 : 1;
  if (!room_for(PictureKind::wall, at, *colour, times)) return false;
  mark_glow(*colour, at / "emissive.png");
  *rgba = std::move(colour->rgba);
  return true;
}

bool cached_surface(const fs::path& dir, std::string_view name, uint32_t w, uint32_t h,
                    std::vector<uint8_t>* rgba) {
  if (dir.empty() || left_to_pack(name) || w == 0 || h == 0) return false;
  const fs::path at = texture_folder(dir, name);
  if (std::optional<lab::Picture> whole = read_picture((at / kReliefFile).string());
      whole && uint32_t(whole->width) == w && uint32_t(whole->height) == h) {
    *rgba = std::move(whole->rgba);
    return true;
  }
  // A cache made before the relief was one file.
  if (std::vector<uint8_t> packed; packed_relief(at, w, h, packed)) {
    *rgba = std::move(packed);
    return true;
  }
  const std::optional<lab::Picture> normal = read_picture((at / "normal.png").string());
  const std::optional<lab::Picture> height = read_picture((at / "height.png").string());
  const std::optional<lab::Picture> rough = read_picture((at / "roughness.png").string());
  const auto fits = [&](const std::optional<lab::Picture>& p) {
    return p && uint32_t(p->width) == w && uint32_t(p->height) == h &&
           p->rgba.size() == size_t(w) * h * 4;
  };
  if (!normal || !height || !rough || !fits(normal) || !fits(height) || !fits(rough)) return false;
  const std::vector<uint8_t>& nv = normal->rgba;
  const std::vector<uint8_t>& hv = height->rgba;
  const std::vector<uint8_t>& rv = rough->rgba;
  rgba->resize(size_t(w) * h * 4);
  for (size_t i = 0; i < rgba->size(); i += 4) {
    (*rgba)[i] = nv[i];
    (*rgba)[i + 1] = nv[i + 1];
    (*rgba)[i + 2] = hv[i];
    (*rgba)[i + 3] = rv[i];
  }
  return true;
}

bool cached_skins(const fs::path& dir, std::string_view name, uint32_t w, uint32_t h,
                  std::vector<assets::Image>* skins) {
  if (dir.empty()) return false;
  const fs::path models = fs::path("models") / safe_name(std::string(name));
  const fs::path at = holding(dir, models) / models;
  std::vector<assets::Image> out;
  std::error_code ec;
  for (int k = 0;; ++k) {
    const fs::path file = at / ("skin" + std::to_string(k) + ".png");
    if (!fs::exists(file, ec)) break;
    std::optional<lab::Picture> p = read_picture(file.string());
    if (!p || scale_of(*p, w, h) == 0 || !room_for(PictureKind::thing, file, *p)) return false;
    mark_glow(*p, at / ("glow" + std::to_string(k) + ".png"));
    out.push_back({p->width, p->height, std::move(p->rgba)});
  }
  if (out.empty()) return false;
  *skins = std::move(out);
  return true;
}

bool cached_rebake(const fs::path& dir, std::string_view name, size_t vertices, brush::Rebaked* out,
                   bool sourced) {
  if (dir.empty() || name.empty()) return false;
  std::vector<uint8_t> bytes;
  const fs::path light = fs::path("lightmaps") /
                         (safe_name(std::string(name)) + (sourced ? kSourcedRebake : "") + ".gerb");
  if (!core::read_file(holding(dir, light) / light, bytes)) return false;
  brush::Rebaked baked;
  std::string error;
  if (!brush::read_rebaked(bytes, &baked, &error)) return false;
  if (vertices > 0 && baked.lm.size() != vertices * 2) return false;
  *out = std::move(baked);
  return true;
}

uint32_t cached_picture(const fs::path& dir, std::string_view name, uint32_t w, uint32_t h,
                        assets::Image* out) {
  if (dir.empty() || name.empty() || name.find("..") != std::string_view::npos) return 0;
  const fs::path picture = fs::path("pictures") / "enhanced" / (std::string(name) + ".png");
  const fs::path file = holding(dir, picture) / picture;
  std::error_code ec;
  if (!fs::exists(file, ec)) return 0;
  std::optional<lab::Picture> p = read_picture(file.string());
  if (!p) return 0;
  const uint32_t k = scale_of(*p, w, h);
  if (k == 0 || !room_for(PictureKind::flat, file, *p)) return 0;
  *out = {p->width, p->height, std::move(p->rgba)};
  return k;
}

uint32_t cached_skin(const fs::path& dir, std::string_view path, uint32_t w, uint32_t h,
                     assets::Image* out, assets::Image* glow) {
  if (dir.empty() || path.empty() || path.find("..") != std::string_view::npos) return 0;
  std::string stem(path);
  if (const size_t dot = stem.rfind('.');
      dot != std::string::npos && stem.find('/', dot) == std::string::npos)
    stem.resize(dot);
  const fs::path skin = fs::path("skins") / safe_name(stem);
  const fs::path at = holding(dir, skin) / skin;
  std::error_code ec;
  if (!fs::exists(at / "albedo.png", ec)) return 0;
  std::optional<lab::Picture> p = read_picture((at / "albedo.png").string());
  if (!p) return 0;
  const uint32_t k = scale_of(*p, w, h);
  if (k == 0 || !room_for(PictureKind::thing, at, *p)) return 0;
  std::optional<lab::Picture> alpha;
  if (fs::exists(at / "alpha.png", ec)) alpha = read_picture((at / "alpha.png").string());
  const bool fits = alpha && alpha->width == p->width && alpha->height == p->height;
  if (glow != nullptr) {
    glow->width = p->width;
    glow->height = p->height;
    glow->rgba.assign(p->rgba.size(), 0);
  }
  for (size_t i = 0; i + 3 < p->rgba.size(); i += 4) {
    if (glow != nullptr) {
      const uint8_t g = p->rgba[i + 3];
      glow->rgba[i] = glow->rgba[i + 1] = glow->rgba[i + 2] = g;
      glow->rgba[i + 3] = 255;
    }
    p->rgba[i + 3] = fits ? alpha->rgba[i] : uint8_t{255};
  }
  *out = {p->width, p->height, std::move(p->rgba)};
  return k;
}

namespace {

// The cached sound `name` under `dir`, or "" when it holds none.
fs::path sound_file(const fs::path& dir, std::string_view name) {
  // The cache keeps the pack's own spelling ("weapons/Rocklr1b.wav") and a game asks in any case:
  // the exact spelling first, then each part of the name matched ignoring case.
  fs::path at = dir / "sounds" / fs::path(std::string(name));
  std::error_code ec;
  if (!fs::is_regular_file(at, ec)) {
    at = dir / "sounds";
    size_t from = 0;
    while (from <= name.size()) {
      const size_t to = std::min(name.find('/', from), name.size());
      const std::string_view part = name.substr(from, to - from);
      from = to + 1;
      if (part.empty()) continue;
      bool found = false;
      for (fs::directory_iterator it(at, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string have = it->path().filename().string();
        if (have.size() == part.size() &&
            std::equal(have.begin(), have.end(), part.begin(), [](char x, char y) {
              return std::tolower(static_cast<unsigned char>(x)) ==
                     std::tolower(static_cast<unsigned char>(y));
            })) {
          at = it->path();
          found = true;
          break;
        }
      }
      if (!found) return {};
    }
  }
  return at;
}

}  // namespace

bool cached_sound(const fs::path& dir, std::string_view name, std::vector<uint8_t>* wav) {
  if (dir.empty() || name.empty() || name.find("..") != std::string_view::npos ||
      name.front() == '/')
    return false;
  fs::path at;
  for (const fs::path& d : program_dirs(dir))
    if (at.empty()) at = sound_file(d, name);
  if (at.empty()) return false;
  std::vector<uint8_t> bytes;
  if (!core::read_file(at, bytes) || bytes.empty()) return false;
  *wav = std::move(bytes);
  return true;
}

namespace {

// Each pack's file on disk, found by its bytes among the search path's sources ("" when none).
std::vector<std::string> pack_paths(const classic::content::SearchPath& path,
                                    std::span<const std::span<const uint8_t>> packs) {
  std::vector<std::string> out(packs.size());
  for (size_t i = 0; i < packs.size(); ++i)
    for (const vfs::Source& s : path.vfs.sources)
      if (!s.bytes.empty() && s.bytes.data() == packs[i].data()) out[i] = s.path;
  return out;
}

}  // namespace

namespace {

// Whether two folders' names are one, whatever their letters' case.
bool same_folder(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return std::tolower(static_cast<unsigned char>(x)) ==
                  std::tolower(static_cast<unsigned char>(y));
         });
}

// The cache of `base`'s packs, or of `laid` (a mission pack over them) when it was made.
fs::path cache_of(const classic::content::SearchPath& path,
                  const std::vector<std::span<const uint8_t>>& base,
                  const std::vector<std::span<const uint8_t>>& laid, const fs::path& root) {
  // A second program's own copies stand in a folder of their own, once they are made.
  const auto of_program = [&path](const fs::path& dir) {
    std::error_code ec;
    const fs::path own = program_dir(dir, path.multiplayer);
    return !dir.empty() && fs::is_directory(own, ec) ? own : dir;
  };
  if (laid.size() > base.size()) {
    const fs::path dir = find_cache(laid, pack_paths(path, laid), root);
    if (!dir.empty()) return of_program(dir);
  }
  return of_program(find_cache(base, pack_paths(path, base), root));
}

// What a hub sent of the game `id` (sent.hpp), or an empty path. No game named: the one game's
// there is.
fs::path sent_folder(const fs::path& root, std::string_view id) {
  const fs::path base = root.empty() ? default_cache_root() : root;
  if (base.empty()) return {};
  const fs::path sent = base / kSentFolder;
  std::error_code ec;
  if (!id.empty()) return fs::is_directory(sent / id, ec) ? sent / id : fs::path{};
  fs::path only;
  for (fs::directory_iterator it(sent, ec), end; !ec && it != end; it.increment(ec)) {
    if (!only.empty()) return {};
    only = it->path();
  }
  return only;
}

}  // namespace

fs::path content_cache(const classic::content::SearchPath& path, const fs::path& root) {
  if (fs::path sent = sent_folder(root, {}); !sent.empty()) return sent;
  if (path.made_cache && !path.made_cache->empty()) return *path.made_cache;
  const std::vector<std::span<const uint8_t>> base = classic::content::content_packs(path);
  if (base.empty()) return {};
  return cache_of(path, base, classic::content::content_packs_with_mission(path), root);
}

fs::path content_cache(const classic::content::SearchPath& path,
                       const classic::content::Profile& game, std::string_view pack,
                       const fs::path& root) {
  if (fs::path sent = sent_folder(root, game.id); !sent.empty()) return sent;
  const std::vector<std::span<const uint8_t>> base =
      classic::content::content_packs(path, game.base_dir);
  if (base.empty()) return {};
  return cache_of(path, base, classic::content::content_packs_with_mission(path, game, pack), root);
}

GameCaches::GameCaches(const classic::content::SearchPath& files,
                       const classic::content::Profile& played, fs::path root)
    : files_(files), played_(played), root_(std::move(root)) {}

fs::path GameCaches::of_game(const classic::content::Profile& game, std::string_view pack) {
  const std::scoped_lock hold(lock_);
  const auto [at, fresh] = found_.try_emplace(std::string(game.id) + "/" + std::string(pack));
  if (fresh) at->second = content_cache(files_, game, pack, root_);
  return at->second;
}

fs::path GameCaches::of_file(std::string_view name) {
  const vfs::FileRef* at = vfs::find(files_.vfs, name);
  if (at == nullptr && name.ends_with(".tga"))
    at = vfs::find(files_.vfs, std::string(name.substr(0, name.size() - 4)) + ".jpg");
  if (at == nullptr) return of_played();
  const std::string& folder = files_.vfs.sources[at->source].game;
  for (const classic::content::Profile& p : classic::content::kProfiles) {
    if (p.id == played_.id) continue;
    if (same_folder(folder, p.base_dir)) return of_game(p);
    if (classic::content::find_pack(p, folder) != nullptr) return of_game(p, folder);
  }
  return of_played();
}

}  // namespace ge::classic
