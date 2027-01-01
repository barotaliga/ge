// The player's own Qizmo read (qizmo_files.hpp): the counts summed to bounds, the program's
// strings found.
//
// ge:summary The counts of compress.dat as bounds, and the word lists found in Qizmo's program
// ge:keywords qwz qizmo compress-dat elf string-table bounds read_qizmo_files
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_qwz_test.cpp
#include "shooters_edge/games/q1/net/qizmo_files.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string_view>
#include <utility>

#include "assets/sha256.hpp"
#include "vfs/tar.hpp"
#include "vfs/unpack.hpp"

namespace shooters_edge::net {

namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

constexpr uint64_t kWhole = 0xffffffffu;
// Qizmo 2.91's compress.dat: another release's would read every recording wrong, and say nothing.
constexpr std::string_view kCompressSum =
    "d5013d85ad4a0df70b34cb292078ef51be05a67935dbefeaddcadb0e483546e0";

uint32_t u32_at(std::span<const uint8_t> b, size_t at) {
  return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
         static_cast<uint32_t>(b[at + 2]) << 16 | static_cast<uint32_t>(b[at + 3]) << 24;
}
uint32_t u16_at(std::span<const uint8_t> b, size_t at) {
  return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8;
}

// `counts` summed so far as a share of all of them, each symbol's end on a scale of 2^32 - 1.
void to_bounds(std::span<const uint32_t> counts, std::span<uint32_t> bounds) {
  uint64_t all = 0;
  for (const uint32_t c : counts) all += c;
  uint64_t sum = 0;
  for (size_t i = 0; i < counts.size(); i++) {
    sum += counts[i];
    bounds[i] = static_cast<uint32_t>(sum * kWhole / std::max<uint64_t>(all, 1));
  }
}

bool read_counts(std::span<const uint8_t> file, QizmoFiles& out) {
  if (file.size() != kQizmoRows * kQizmoSymbols * 4) return false;
  std::vector<uint32_t> counts(kQizmoRows * kQizmoSymbols);
  for (size_t i = 0; i < counts.size(); i++) {
    counts[i] = u32_at(file, i * 4);
    // No symbol is impossible, and a row's sum times the scale stays within 64 bits.
    if (counts[i] == 0 || counts[i] > (1u << 22)) return false;
  }
  counts[1] += 256;  // the row of how far back a packet builds on leans to the packet just before
  const std::span<const uint32_t> all = counts;
  for (size_t r = 0; r < kQizmoRows; r++)
    to_bounds(all.subspan(r * kQizmoSymbols, kQizmoSymbols), out.rows[r]);
  for (size_t p = 0; p < kQizmoPairs.size(); p++)
    to_bounds(all.subspan(kQizmoPairs[p] * kQizmoSymbols, 2 * kQizmoSymbols), out.pairs[p]);
  to_bounds(all.subspan(kQizmoFlagRow * kQizmoSymbols, 2), out.flag);
  return true;
}

// A 32-bit little-endian ELF program's bytes by the address they are loaded at.
struct Program {
  struct Part {
    uint32_t address, at, size;
  };
  std::span<const uint8_t> file;
  std::vector<Part> parts;

  bool open(std::span<const uint8_t> bytes) {
    static constexpr uint8_t kMagic[] = {0x7f, 'E', 'L', 'F', 1, 1};
    if (bytes.size() < 52 || !std::equal(std::begin(kMagic), std::end(kMagic), bytes.begin()))
      return false;
    file = bytes;
    const uint64_t table = u32_at(bytes, 28);
    const uint32_t each = u16_at(bytes, 42), count = u16_at(bytes, 44);
    for (uint64_t i = 0; each >= 32 && i < count; i++) {
      const uint64_t from = table + i * each;
      if (from + 32 > bytes.size()) return false;
      const auto h = static_cast<size_t>(from);  // within the file, so it fits
      const Part p{u32_at(bytes, h + 8), u32_at(bytes, h + 4), u32_at(bytes, h + 16)};
      if (u32_at(bytes, h) == 1 && uint64_t{p.at} + p.size <= bytes.size()) parts.push_back(p);
    }
    return !parts.empty();
  }

  // The zero-ended string loaded at `address`; nothing when that is none of the file's bytes.
  std::optional<std::string_view> text(uint32_t address) const {
    for (const Part& p : parts) {
      if (address < p.address || address - p.address >= p.size) continue;
      const size_t from = p.at + (address - p.address), end = size_t{p.at} + p.size;
      const auto* s = reinterpret_cast<const char*>(file.data() + from);
      const void* zero = std::memchr(s, 0, std::min<size_t>(end - from, 1024));
      if (zero == nullptr) return std::nullopt;
      return std::string_view(s, static_cast<const char*>(zero) - s);
    }
    return std::nullopt;
  }
};

// `n` strings whose addresses stand one after another from `at`.
bool take(const Program& p, size_t at, size_t n, std::vector<std::string>& out) {
  out.clear();
  for (size_t i = 0; i < n; i++) {
    if (at + (i + 1) * 4 > p.file.size()) return false;
    const auto s = p.text(u32_at(p.file, at + i * 4));
    if (!s) return false;
    out.emplace_back(*s);
  }
  return true;
}

bool all_sorted(const std::vector<std::string>& names, std::string_view head,
                std::string_view tail) {
  return std::ranges::is_sorted(names) && std::ranges::all_of(names, [&](const std::string& s) {
           return s.starts_with(head) && s.ends_with(tail);
         });
}

// The names are the one run of sorted models with sorted sounds right after it; the words the one
// run as long as they are before it, with no address of a string on either side.
bool read_words(const Program& p, QizmoFiles& out) {
  const size_t end = p.file.size() / 4 * 4;
  size_t run = 0, words_at = 0;
  bool words = false, names = false;
  for (size_t at = 0; at + 4 <= end; at += 4) {
    const auto s = p.text(u32_at(p.file, at));
    if (!s) {
      if (run == kQizmoWords && !words) {
        words_at = at - run * 4;
        words = true;
      }
      run = 0;
      continue;
    }
    run++;
    if (!names && s->starts_with("progs/") && take(p, at, kQizmoModels, out.models) &&
        all_sorted(out.models, "progs/", "") &&
        take(p, at + kQizmoModels * 4, kQizmoSounds, out.sounds) &&
        all_sorted(out.sounds, "", ".wav"))
      names = true;
  }
  return words && names && take(p, words_at, kQizmoWords, out.words);
}

Bytes read_file(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

std::mutex g_lock;
std::vector<fs::path> g_folders;
std::shared_ptr<const QizmoFiles> g_read, g_given;

constexpr std::string_view kBoth =
    "compress.dat and the Linux program (qizmo) of your own copy of Qizmo 2.91";

// The files of `folder` read; `error` stays as it was when none of them is there.
std::shared_ptr<const QizmoFiles> read_folder(const fs::path& folder, std::string& error) {
  std::error_code ec;
  Bytes compress;
  std::vector<fs::path> programs;
  bool windows = false;
  for (const fs::directory_entry& e : fs::directory_iterator(folder, ec)) {
    std::error_code no_size;
    const uintmax_t size = e.is_regular_file(no_size) ? e.file_size(no_size) : 0;
    if (no_size || size == 0 || size > (1u << 24)) continue;
    const std::string name = lower(e.path().filename().string());
    if (name == "compress.dat") compress = read_file(e.path());
    if (name.starts_with("qizmo") && name.ends_with(".exe")) windows = true;
    if (name.starts_with("qizmo") && !name.ends_with(".exe")) programs.push_back(e.path());
  }
  std::ranges::sort(programs);
  const std::string place = folder.string();
  if (compress.empty() && programs.empty() && !windows) return nullptr;
  if (compress.empty()) {
    error = "it is packed by Qizmo, and " + place + " has no compress.dat of Qizmo 2.91's";
    return nullptr;
  }
  if (ge::assets::sha256_hex(compress) != kCompressSum) {
    error = "it is packed by Qizmo, and the compress.dat in " + place + " is not Qizmo 2.91's";
    return nullptr;
  }
  for (const fs::path& program : programs) {
    auto files = std::make_shared<QizmoFiles>();
    std::string why;
    if (read_qizmo_files(compress, read_file(program), *files, why)) return files;
  }
  error = "it is packed by Qizmo, and " + place + " has " +
          (windows && programs.empty() ? "only Qizmo's Windows program, whose words are scrambled"
                                       : "no program of Qizmo 2.91's") +
          ": put its Linux program (qizmo) there too";
  return nullptr;
}

}  // namespace

bool read_qizmo_files(std::span<const uint8_t> compress, std::span<const uint8_t> program,
                      QizmoFiles& out, std::string& error) {
  if (!read_counts(compress, out)) {
    error = "compress.dat is not Qizmo's: it holds 262144 bytes, none of its counts 0";
    return false;
  }
  Program p;
  if (!p.open(program)) {
    error = "the program is not Qizmo's for Linux (a 32-bit ELF file)";
    return false;
  }
  if (!read_words(p, out)) {
    error = "the program does not hold Qizmo 2.91's word lists";
    return false;
  }
  return true;
}

void qizmo_look_in(std::vector<fs::path> folders) {
  const std::scoped_lock lock(g_lock);
  if (folders == g_folders) return;
  g_folders = std::move(folders);
  g_read = nullptr;
}

std::shared_ptr<const QizmoFiles> qizmo_files(std::string& error) {
  const std::scoped_lock lock(g_lock);
  if (g_given != nullptr) return g_given;
  if (g_read != nullptr) return g_read;
  std::string why;
  for (const fs::path& f : g_folders)
    for (const fs::path& at : {f / "qizmo", f / "qw" / "qizmo"}) {
      std::string lacks;
      g_read = read_folder(at, lacks);
      if (g_read != nullptr) return g_read;
      if (why.empty()) why = lacks;  // the first folder with something in it says what it lacks
    }
  if (why.empty())
    why = "it is packed by Qizmo. To play it, put " + std::string(kBoth) + " in " +
          (g_folders.empty() ? std::string("a folder called qizmo in your Quake folder")
                             : (g_folders.front() / "qizmo").string());
  error = std::move(why);
  return nullptr;
}

bool qizmo_missing() {
  std::string why;
  return qizmo_files(why) == nullptr;
}

std::string qizmo_folder() {
  const std::scoped_lock lock(g_lock);
  if (g_folders.empty()) return {};
  const fs::path folder = g_folders.back() / "qizmo";
  std::error_code ec;
  fs::create_directories(folder, ec);
  return folder.string();
}

bool qizmo_take(std::span<const uint8_t> archive, std::string& where, std::string& error) {
  Bytes tar;
  std::vector<ge::vfs::TarEntry> entries;
  if (!ge::vfs::unpack_layer(archive, tar, error, size_t{16} << 20) ||
      !ge::vfs::read_tar(tar, entries, error))
    return false;
  constexpr std::string_view kNames[] = {"compress.dat", "qizmo"};
  std::span<const uint8_t> files[std::size(kNames)];
  for (size_t i = 0; i < std::size(kNames); ++i) {
    const auto at = std::ranges::find_if(entries, [&](const ge::vfs::TarEntry& e) {
      return fs::path(e.name).filename() == kNames[i];
    });
    if (at == entries.end()) {
      error = "it holds no " + std::string(kNames[i]);
      return false;
    }
    files[i] = std::span(tar).subspan(at->data, at->size);
  }
  const std::scoped_lock lock(g_lock);
  if (g_folders.empty()) {
    error = "there is no folder to put it in";
    return false;
  }
  const fs::path folder = g_folders.back() / "qizmo";
  std::error_code ec;
  fs::create_directories(folder, ec);
  for (size_t i = 0; i < std::size(kNames); ++i) {
    const std::string_view name = kNames[i];
    const std::span<const uint8_t> file = files[i];
    const fs::path to = folder / name;
    if (fs::exists(to, ec)) {
      if (std::ranges::equal(read_file(to), file)) continue;
      fs::rename(to, folder / (std::string(name) + ".old"), ec);
    }
    // Written beside its place and moved there whole. Never made a program: it is only read.
    const fs::path part = folder / (std::string(name) + ".part");
    std::ofstream out(part, std::ios::binary);
    out.write(reinterpret_cast<const char*>(file.data()),
              static_cast<std::streamsize>(file.size()));
    out.close();
    if (out) fs::rename(part, to, ec);
    if (!out || ec) {
      error = to.string() + " cannot be written";
      return false;
    }
  }
  where = folder.string();
  return true;
}

void use_qizmo_files(std::shared_ptr<const QizmoFiles> files) {
  const std::scoped_lock lock(g_lock);
  g_given = std::move(files);
}

}  // namespace shooters_edge::net
