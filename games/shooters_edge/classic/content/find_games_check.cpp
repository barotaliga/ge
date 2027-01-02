// A found pack told apart, its bytes checked, and a game weighed by what its packs hold
// (find_games.hpp § What a pack is, § What is checked, § What is missing).
//
// ge:summary The game finder's checks: a pack identified, hashed, its bad files named, a game
// ge:summary weighed
// ge:keywords find-games identify check_pack weigh verify sha256 crc damaged cut-short missing
// ge:keywords edition
// ge:skill classic
// ge:test tests/classic_content_find_games_test.cpp
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <set>

#include "assets/sha256.hpp"
#include "shooters_edge/classic/content/find_games_internal.hpp"
#include "shooters_edge/classic/content/import_internal.hpp"
#include "shooters_edge/classic/content/named_archive.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace ge::classic::content::detail::find {

using namespace detail::content_import;

namespace {

constexpr size_t kPiece = size_t(1) << 20;
constexpr size_t kMostBad = 200;  // files named in one pack

// A file on disk read by place.
vfs::BytesAt file_bytes(const std::string& path, std::string* error) {
  auto in = std::make_shared<std::ifstream>(path, std::ios::binary);
  if (!*in) {
    *error = "it cannot be opened";
    return {};
  }
  return [in](uint64_t at, std::span<uint8_t> out) {
    in->clear();
    in->seekg(static_cast<std::streamoff>(at));
    in->read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return static_cast<size_t>(in->gcount()) == out.size();
  };
}

std::string tidy(std::string path) {
  std::ranges::replace(path, '\\', '/');
  return lower(path);
}

uint32_t le32(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// Why a pack does not read, in words: its head says what it was, its length whether all came.
std::string unread_words(const vfs::BytesAt& at, uint64_t size) {
  std::array<uint8_t, 12> head{};
  if (size == 0) return "it is empty";
  if (size < head.size() || !at(0, head)) return "it cannot be read";
  if (std::memcmp(head.data(), "PACK", 4) == 0) {
    const uint64_t end = uint64_t(le32(&head[4])) + le32(&head[8]);
    if (end > size)
      return "it is cut short: " + std::to_string(size) + " bytes of at least " +
             std::to_string(end);
    return "its list of files is damaged";
  }
  if (game_archive_head(head)) {
    vfs::LumpDirectory lumps;
    std::string why;
    vfs::read_lumps_in(at, size, &lumps, &why);
    return why;
  }
  if (std::memcmp(head.data(), "PK\x03\x04", 4) == 0)
    return "it is cut short or its end is damaged: the list of files a zip ends with is not there";
  return "its first bytes are not a pack's";
}

struct Listed {
  bool zip = false;
  std::vector<vfs::PakEntry> pak;
  std::vector<vfs::ZipEntry> entries;
  vfs::LumpDirectory lumps;
};

bool list(const vfs::BytesAt& at, uint64_t size, Listed* out) {
  std::string why;
  vfs::Pak pak;
  if (vfs::read_pak_in(at, size, &pak, &why)) {
    out->pak = std::move(pak.entries);
    return true;
  }
  std::array<uint8_t, 4> head{};
  if (size >= head.size() && at(0, head) &&
      vfs::lump_archive_kind(head) != vfs::LumpArchiveKind::none)
    return vfs::read_lumps_in(at, size, &out->lumps, &why);
  out->zip = true;
  return vfs::list_zip_in(at, size, "the pack", &out->entries, &why);
}

// Whether a file called `path` begins as its kind does; any kind not listed here passes.
bool begins_right(std::string_view path, std::span<const uint8_t> head) {
  struct Kind {
    std::string_view ending;
    std::initializer_list<std::string_view> heads;
  };
  using namespace std::string_view_literals;
  static const Kind kKinds[] = {
      {".bsp", {"\x1d\0\0\0"sv, "BSP2"sv, "2PSB"sv, "IBSP"sv}},
      {".wav", {"RIFF"sv}},
      {".mdl", {"IDPO"sv}},
      {".spr", {"IDSP"sv}},
      {".md2", {"IDP2"sv}},
      {".sp2", {"IDS2"sv}},
      {".wad", {"WAD2"sv}},
  };
  for (const Kind& k : kKinds) {
    if (!path.ends_with(k.ending)) continue;
    const std::string_view h(reinterpret_cast<const char*>(head.data()), head.size());
    return std::ranges::any_of(k.heads, [&](std::string_view w) { return h == w; });
  }
  return true;
}

// The files of a pack that are bad: a zip's by their checksums, a pack file's by how they begin.
std::vector<std::string> bad_files(const vfs::BytesAt& at, uint64_t size, const Listed& l) {
  std::vector<std::string> bad;
  std::string why;
  std::vector<uint8_t> bytes;
  for (const vfs::ZipEntry& e : l.entries) {
    if (bad.size() >= kMostBad) break;
    if (e.name.empty() || e.name.back() == '/') continue;
    if (!vfs::read_zip_entry_in(at, size, "the pack", e, &bytes, &why)) bad.push_back(tidy(e.name));
  }
  for (const vfs::PakEntry& e : l.pak) {
    if (bad.size() >= kMostBad) break;
    std::array<uint8_t, 4> head{};
    if (e.size < head.size()) continue;
    const std::string path = tidy(e.path);
    if (!at(e.offset, head) || !begins_right(path, head)) bad.push_back(path);
  }
  return bad;
}

// The maps (and the sign files) a pack lists, kept to tell which a game lacks.
std::vector<std::string> held_names(const std::vector<std::string>& files) {
  std::vector<std::string> out;
  for (const std::string& f : files) {
    if ((f.starts_with("maps/") && f.ends_with(".bsp")) ||
        std::ranges::any_of(data_parts(), [&](const DataPart& p) { return p.sign == f; }))
      out.push_back(f);
  }
  return out;
}

const DataPart* part_of_known(const KnownPack& k) {
  for (const DataPart& p : data_parts())
    if (p.game == k.game && p.folder == k.folder && p.name == k.name &&
        (p.use == PartUse::demo) == (k.release == "the demo"))
      return &p;
  return nullptr;
}

bool usable(const DataFile& f) { return f.state != PackState::damaged; }

// What a part or a map is called where it is missing: "id1/pak1.pak".
std::string pack_path(const DataPart& p) {
  return std::string(p.folder) + "/" + std::string(p.name);
}

}  // namespace

std::shared_ptr<Tree> Sources::open(const std::string& source, std::string* error) {
  if (tree_ != nullptr && last_ == source) return tree_;
  tree_.reset();  // the one before goes first: two archives are never held at once
  auto t = std::make_shared<Tree>();
  if (!open_tree(source, t.get(), error)) return nullptr;
  last_ = source;
  tree_ = t;
  return t;
}

vfs::BytesAt Sources::bytes(const DataFile& f, std::string* error) {
  if (f.inside.empty()) return file_bytes(f.source, error);
  const std::shared_ptr<Tree> t = open(f.source, error);
  if (t == nullptr) return {};
  for (const TreeFile& e : t->files) {
    if (e.path != f.inside) continue;
    auto held = std::make_shared<std::vector<uint8_t>>();
    if (!e.read(held.get(), error)) return {};
    return [held](uint64_t at, std::span<uint8_t> out) {
      if (at > held->size() || out.size() > held->size() - at) return false;
      std::copy_n(held->begin() + static_cast<ptrdiff_t>(at), out.size(), out.begin());
      return true;
    };
  }
  *error = "it is no longer there";
  return {};
}

void identify(RawPack* raw, Sources* sources, bool quick) {
  DataFile& f = raw->file;
  f.known = known_pack_of_size(f.size);
  if (f.known != nullptr)
    if (const DataPart* p = part_of_known(*f.known)) f.parts = {p};
  // Out of an archive a pack is unpacked to be read: not for a quick look.
  if (quick && !f.inside.empty()) {
    raw->reads = f.known != nullptr;
    return;
  }
  const vfs::BytesAt at = sources->bytes(f, &f.problem);
  if (!at) return;
  Listed l;
  if (!list(at, f.size, &l)) {
    f.problem = unread_words(at, f.size);
    return;
  }
  raw->reads = true;
  std::vector<std::string> files;
  files.reserve(l.pak.size() + l.entries.size());
  for (const vfs::PakEntry& e : l.pak) files.push_back(tidy(e.path));
  for (const vfs::ZipEntry& e : l.entries) files.push_back(tidy(e.name));
  if (const Profile* p = archive_game(raw->name); p != nullptr)
    f.archive = archive_by_maps(*p, archive_of(*p, raw->name), l.lumps);
  f.maps = held_names(files);
  if (f.known == nullptr) f.parts = parts_of(files);
}

void check_pack(DataFile* f, Sources* sources) {
  std::string why;
  const vfs::BytesAt at = sources->bytes(*f, &why);
  f->state = PackState::damaged;
  if (!at) {
    f->problem = why;
    return;
  }
  assets::Sha256 sum;
  if (f->known != nullptr) {
    std::vector<uint8_t> piece(kPiece);
    for (uint64_t done = 0; done < f->size;) {
      const size_t n = static_cast<size_t>(std::min<uint64_t>(kPiece, f->size - done));
      if (!at(done, std::span(piece).first(n))) {
        f->problem = "it cannot be read past byte " + std::to_string(done) +
                     " (the disk or disc may be failing)";
        return;
      }
      sum.update(std::span(piece).first(n));
      done += n;
    }
    if (assets::to_hex(sum.finish()) == f->known->sha256) {
      f->state = PackState::good;
      f->problem.clear();
      return;
    }
  }
  Listed l;
  if (!list(at, f->size, &l)) {
    f->problem = unread_words(at, f->size);
    return;
  }
  f->bad = bad_files(at, f->size, l);
  if (!f->bad.empty()) {
    f->problem = std::to_string(f->bad.size()) + (f->bad.size() == 1 ? " file" : " files") +
                 " in it cannot be read";
    return;
  }
  f->problem.clear();
  f->state = PackState::reads;
  // A pack file keeps no checksums: the right length and the wrong bytes is all it can say.
  if (f->known != nullptr && !l.zip) {
    f->state = PackState::altered;
    f->problem = "its bytes are not the release's: damaged or changed somewhere in it";
  }
}

namespace {

// A game of named archives: the first that reads, in the game's own order, is what is played.
void weigh_archives(FoundGame* g) {
  g->missing.clear();
  g->notes.clear();
  const DataFile* best = nullptr;
  for (const GameArchive& a : g->game->archives)
    for (const DataFile& f : g->files)
      if (best == nullptr && f.archive == &a && usable(f)) best = &f;
  if (best == nullptr) {
    g->edition = Edition::incomplete;
    g->release.clear();
    return;
  }
  g->edition = best->archive->full ? Edition::full : Edition::demo;
  g->release = archive_words(*best->archive, *g->game);
  for (const DataFile& f : g->files) {
    if (&f == best) continue;
    g->notes.push_back(usable(f) ? "it holds " + f.name + " too"
                                 : "it plays without " + f.name + ", which is left out");
  }
}

}  // namespace

void weigh(FoundGame* g, const std::string& re_release) {
  if (!g->game->archives.empty()) return weigh_archives(g);
  const std::string folder(g->pack != nullptr ? g->pack->folder : g->game->base_dir);
  g->missing.clear();
  g->notes.clear();
  std::set<std::string> held;  // the maps and signs its packs list
  const auto has = [&](const DataPart& p) {
    return std::ranges::any_of(g->files, [&](const DataFile& f) {
      return usable(f) && std::ranges::find(f.parts, &p) != f.parts.end();
    });
  };
  const auto whole = [&](const DataPart& p) {  // a released pack: nothing of it to look for
    return std::ranges::any_of(g->files, [&](const DataFile& f) {
      return usable(f) && f.known != nullptr && std::ranges::find(f.parts, &p) != f.parts.end();
    });
  };
  for (const DataFile& f : g->files)
    if (usable(f)) held.insert(f.maps.begin(), f.maps.end());

  bool demo = false, need = true;
  bool single = true, multi = true, halves = false;
  size_t whole_parts = 0, other = 0;  // lacked whole, and lacked in part
  for (const DataPart& p : data_parts()) {
    if (p.game != g->game->id) continue;
    if (p.use == PartUse::demo) {
      demo = demo || (g->pack == nullptr && has(p));
      continue;
    }
    if (p.folder != folder || p.use == PartUse::update) continue;
    bool there = has(p);
    if (!there) {
      whole_parts++;
      // A damaged pack is told of by itself.
      if (std::ranges::none_of(g->files, [&](const DataFile& f) {
            return std::ranges::find(f.parts, &p) != f.parts.end();
          }))
        g->missing.push_back(pack_path(p) + " is missing (" + std::string(p.what) + ")");
    } else if (!whole(p)) {
      std::vector<std::string> lacks;
      for (const std::string_view m : maps_of(p))
        if (const std::string file = "maps/" + std::string(m) + ".bsp"; !held.contains(file))
          lacks.push_back(file);
      if (!p.sign.empty() && !held.contains(std::string(p.sign))) lacks.emplace_back(p.sign);
      if (!lacks.empty()) {
        std::string line = pack_path(p) + " lacks ";
        for (size_t i = 0; i < lacks.size() && i < 8; i++) line += (i > 0 ? ", " : "") + lacks[i];
        if (lacks.size() > 8) line += " and " + std::to_string(lacks.size() - 8) + " more";
        g->missing.push_back(line);
        other++;
        there = false;
      }
    }
    if (p.use == PartUse::need) need = need && there;
    if (p.use == PartUse::single) single = single && there;
    if (p.use == PartUse::multiplayer) multi = multi && there;
    halves = halves || p.use == PartUse::single;
  }
  const DataPart* first = part_named(g->game->id, "id1", "pak0.pak");  // Quake's own shareware
  if (g->pack == nullptr && !need && first != nullptr && has(*first) && whole_parts == 1 &&
      other == 0)
    demo = true;
  if (need && (!halves || (single && multi)))
    g->edition = Edition::full;
  else if (need && halves && (single || multi))
    g->edition = Edition::half;
  else
    g->edition = demo ? Edition::demo : Edition::incomplete;
  if (demo && first == nullptr && g->edition == Edition::demo) g->missing.clear();

  for (const DataFile& f : g->files)
    if (!f.problem.empty() && !g->needs(f))
      g->notes.push_back("it plays without " + f.folder + "/" + f.name + ", which is left out");
  const bool all_good = std::ranges::all_of(
      g->files, [](const DataFile& f) { return f.parts.empty() || f.state == PackState::good; });
  if (!re_release.empty())
    g->release = re_release;
  else if (all_good)
    g->release = "as released";
  else if (std::ranges::any_of(g->files, [](const DataFile& f) {
             return f.known == nullptr && !f.parts.empty() && f.problem.empty();
           }))
    g->release = "a release not known here";
  // A released game without the packs its later updates brought.
  if (g->edition != Edition::full || !re_release.empty() || !all_good) return;
  std::string updates;
  for (const KnownPack& k : known_packs()) {
    if (k.game != g->game->id || k.folder != folder || !k.release.ends_with("update") ||
        k.name == "mp_bin.pk3")
      continue;
    if (std::ranges::none_of(g->files, [&](const DataFile& f) { return f.name == k.name; }))
      updates += (updates.empty() ? "" : ", ") + std::string(k.name);
  }
  if (!updates.empty()) g->notes.push_back("without the later updates' " + updates);
}

}  // namespace ge::classic::content::detail::find
