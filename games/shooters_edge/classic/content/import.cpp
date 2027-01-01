// A classic game taken into the data folder (import.hpp): its packs, music and words copied from
// what was opened, what was taken before remembered, nothing taken twice.
//
// ge:summary A classic game imported: packs, music and words copied into the data folder, once
// ge:keywords import import_game taken-before taken-file music packs data-folder
// ge:skill classic vfs shooter
// ge:test tests/classic_content_import_test.cpp
#include "shooters_edge/classic/content/import.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <span>
#include <string>

#include "assets/sha256.hpp"
#include "shooters_edge/classic/content/import_internal.hpp"
#include "shooters_edge/classic/content/put_file.hpp"
#include "vfs/disc.hpp"
#include "vfs/lha.hpp"
#include "vfs/pak.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

using namespace detail::content_import;

namespace detail::content_import {

std::string lower(std::string_view s) {
  std::string o(s);
  for (char& c : o) c = char(std::tolower(static_cast<unsigned char>(c)));
  return o;
}

bool read_whole(const fs::path& p, std::vector<uint8_t>* out, std::string* error,
                const BytesTold& told) {
  std::ifstream in(p, std::ios::binary);
  if (!in) {
    *error = "could not read " + p.string() + "; check that it is there and can be read";
    return false;
  }
  in.seekg(0, std::ios::end);
  out->resize(size_t(in.tellg()));
  in.seekg(0);
  for (size_t at = 0; at < out->size() && in;) {
    const size_t piece = std::min<size_t>(kToldEvery, out->size() - at);
    in.read(reinterpret_cast<char*>(out->data() + at), std::streamsize(piece));
    at += piece;
    if (told && at < out->size()) told(at);
  }
  if (!in) {
    *error = "could not read all of " + p.string() + "; the disc or drive may be failing";
    return false;
  }
  return true;
}

constexpr auto kLeftBehind = std::chrono::hours(1);  // no write of a pack takes this long

// The temporary files an earlier program left beside `to` when it was stopped halfway.
void clear_left_behind(const fs::path& to) {
  const std::string head = to.filename().string() + ".part";
  const auto now = fs::file_time_type::clock::now();
  std::error_code ec;
  for (fs::directory_iterator it(to.parent_path(), ec), end; !ec && it != end; it.increment(ec)) {
    if (!it->path().filename().string().starts_with(head)) continue;
    std::error_code one;
    const fs::file_time_type at = fs::last_write_time(it->path(), one);
    if (!one && now - at > kLeftBehind) fs::remove(it->path(), one);
  }
}

bool write_whole(const fs::path& p, std::span<const uint8_t> bytes, std::string* error,
                 const BytesTold& told) {
  clear_left_behind(p);
  const std::error_code ec = put_file(p, bytes, told);
  if (!ec) return true;
  *error = "could not write " + p.string() + " (" + ec.message() +
           "); check that the game's data folder can be written and the disk has room";
  return false;
}

std::string parent_of(std::string_view p) {
  const size_t s = p.rfind('/');
  return s == std::string_view::npos ? "" : std::string(p.substr(0, s));
}

std::string last_part(std::string_view p) {
  const size_t s = p.rfind('/');
  return std::string(s == std::string_view::npos ? p : p.substr(s + 1));
}

std::string ext_of(std::string_view p) {
  return lower(fs::path(std::string(p)).extension().string());
}

bool base_like(std::string_view folder) {
  for (const classic::content::Profile& p : classic::content::kProfiles)
    if (folder == lower(p.base_dir) ||
        (!p.multiplayer_dir.empty() && folder == lower(p.multiplayer_dir)))
      return true;
  return false;
}

}  // namespace detail::content_import

namespace {

// The release's words by key, as the game reads them (files.cpp `localized_text`).
constexpr std::string_view kWordsFile = "localization/loc_english.txt";

// The folders a game's own release keeps loose beside its packs: Quake II's movies and players'
// models, the multiplayer client's skins and a release's words by key. Anything else loose in an
// install (maps, textures, sounds a player or a client added) is not the game's and stays behind.
bool content_folder(std::string_view first) {
  static const char* kFolders[] = {"video", "players", "skins", "localization"};
  const std::string f = lower(first);
  return std::any_of(std::begin(kFolders), std::end(kFolders),
                     [&](const char* k) { return f == k; });
}

// Whether `name` is one of the game's numbered packs ("pak0.pak", "PAK1.PAK"; Quake III's
// "pak8.pk3"; one of its programs' own, "sp_pak1.pk3") or the content zip standing in for one
// ("pak0.pk3"): the only archives taken. Any other archive (a client's, a mod's, a player's own
// maps) is not the game's.
bool numbered_pack(const classic::content::Profile& game, std::string_view name) {
  const std::string l = lower(name);
  const size_t dot = l.rfind('.');
  if (dot == std::string::npos) return false;
  const std::string ext = l.substr(dot);
  if (ext != lower(game.pack_ext) && ext != lower(game.zip_ext)) return false;
  const auto numbered = [&](std::string_view stem) {
    if (!l.starts_with(stem) || dot <= stem.size()) return false;
    return std::all_of(l.begin() + ptrdiff_t(stem.size()), l.begin() + ptrdiff_t(dot),
                       [](char c) { return c >= '0' && c <= '9'; });
  };
  return numbered(game.pack_stem) ||
         std::any_of(game.more_stems.begin(), game.more_stems.end(), numbered);
}

// The taken file's line of the other stems this program takes packs by ("" none).
std::string stems_line(const classic::content::Profile& game) {
  std::string line;
  for (const std::string_view stem : game.more_stems) line += " " + std::string(stem);
  return line.empty() ? line : "stems" + line;
}

bool music_folder(std::string_view name) {
  const std::string f = lower(name);
  return f == "music" || f == "cdtracks" || f == "soundtrack";
}

bool same_file(const fs::path& p, std::span<const uint8_t> bytes) {
  std::error_code ec;
  if (!fs::exists(p, ec) || fs::file_size(p, ec) != bytes.size()) return false;
  std::vector<uint8_t> have;
  std::string error;
  return read_whole(p, &have, &error) && assets::sha256(have) == assets::sha256(bytes);
}

// The source's fingerprint: where it is and every file's path, size and last write time (a disc
// image's own size and time), as the SHA-256 of that list in path order.
std::string fingerprint(const Tree& tree) {
  std::error_code ec;
  std::vector<std::string> lines;
  lines.reserve(tree.files.size());
  for (const TreeFile& f : tree.files)
    lines.push_back(f.path + "\t" + std::to_string(f.size) + "\t" + std::to_string(f.stamp));
  std::sort(lines.begin(), lines.end());
  std::string all =
      fs::weakly_canonical(tree.source, ec).generic_string() + "\n" + tree.image_stamp + "\n";
  for (const std::string& l : lines) all += l + "\n";
  return assets::sha256_hex(std::span(reinterpret_cast<const uint8_t*>(all.data()), all.size()));
}

// The taken file of a take-in: `taken.txt` when the source held the base game, else
// `taken-<pack folders>.txt`, so taking a pack in alone never sets the base game's claim aside.
std::string taken_name(const std::vector<const classic::content::MissionPack*>& packs, bool base) {
  if (base || packs.empty()) return kTakenFile;
  std::string n = "taken";
  for (const classic::content::MissionPack* m : packs) n += "-" + std::string(m->folder);
  return n + ".txt";
}

// Whether a taken file in `dir` says this source (`print`) was taken in whole (with its music when
// `music`) and every file it put in place is still there at its size; with the profile `game`,
// the packs it took in (`*packs`) and whether it held the base game (`*base`).
bool taken_before(const fs::path& dir, const std::string& print, bool music,
                  const classic::content::Profile& game,
                  std::vector<const classic::content::MissionPack*>* packs, bool* base) {
  std::error_code ec;
  for (auto it = fs::directory_iterator(dir, ec); !ec && it != fs::directory_iterator();
       it.increment(ec)) {
    const std::string n = it->path().filename().string();
    if (!n.starts_with("taken") || !n.ends_with(".txt")) continue;
    std::ifstream in(it->path());
    std::string line;
    if (!in || !std::getline(in, line) || line != "taken 3") continue;
    bool print_ok = false, music_ok = !music, any = false, files_ok = true;
    bool stems_ok = game.more_stems.empty();
    bool loose_ok = game.loose_files.empty();
    std::vector<const classic::content::MissionPack*> found;
    bool held_base = true;
    while (files_ok && std::getline(in, line)) {
      if (line.starts_with("fingerprint ")) {
        print_ok = line.substr(12) == print;
      } else if (line.starts_with("music ")) {
        music_ok = music_ok || line.substr(6) == "1";
      } else if (line.starts_with("stems ")) {
        stems_ok = line == stems_line(game);
      } else if (line.starts_with("loose ")) {
        loose_ok = line == loose_line(game);
      } else if (line.starts_with("base ")) {
        held_base = line.substr(5) == "1";
      } else if (line.starts_with("pack ")) {
        if (const auto* m = classic::content::find_pack(game, line.substr(5))) found.push_back(m);
      } else if (line.starts_with("file ")) {
        const size_t sp = line.find(' ', 5);
        if (sp == std::string::npos) {
          files_ok = false;
          break;
        }
        const uint64_t size = std::strtoull(line.c_str() + 5, nullptr, 10);
        const fs::path f = dir / line.substr(sp + 1);
        files_ok = fs::is_regular_file(f, ec) && fs::file_size(f, ec) == size;
        any = true;
      }
    }
    // A take-in of packs alone holds none of the base game's loose files.
    if (print_ok && music_ok && stems_ok && (loose_ok || !held_base) && any && files_ok) {
      *packs = found;
      *base = held_base;
      return true;
    }
  }
  return false;
}

// The taken file written for a finished take-in (import.hpp § Taken in once); a failure only
// means the next launch takes the game in again.
void write_taken(const fs::path& dir, const std::string& from, const std::string& print, bool music,
                 const ImportReport& r) {
  std::error_code ec;
  std::string text = "taken 3\nsource " + fs::weakly_canonical(from, ec).generic_string() +
                     "\nfingerprint " + print + "\nmusic " + (music ? "1" : "0") + "\nbase " +
                     (r.base ? "1" : "0") + "\n";
  if (const std::string stems = stems_line(*r.game); !stems.empty()) text += stems + "\n";
  if (const std::string loose = loose_line(*r.game); r.base && !loose.empty()) text += loose + "\n";
  for (const classic::content::MissionPack* m : r.packs)
    text += "pack " + std::string(m->folder) + "\n";
  std::vector<std::string> files = r.copied;
  files.insert(files.end(), r.same.begin(), r.same.end());
  for (const StoredTrack& t : r.tracks)
    files.push_back((r.music_folder.empty() ? "" : r.music_folder + "/") + "music/" + t.file);
  for (const std::string& f : files) {
    const uint64_t size = fs::file_size(dir / f, ec);
    if (!ec) text += "file " + std::to_string(size) + " " + f + "\n";
  }
  std::string error;
  write_whole(dir / taken_name(r.packs, r.base),
              std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()), &error);
}

bool is_archive(std::string_view rel) {
  const std::string ext = ext_of(rel);
  return ext == ".pak" || ext == ".pk3";
}

// Whether the game will open it: a pack or a zip, by what it holds and not by its name.
bool reads_as_archive(std::span<const uint8_t> bytes) {
  std::string why;
  vfs::Pak pak;
  vfs::Zip zip;
  return vfs::read_pak(bytes, &pak, &why) || vfs::read_zip(bytes, &zip, &why);
}

}  // namespace

bool import_game(const std::string& from, const std::string& data_root, ImportReport* out,
                 std::string* error, const ImportOptions& opts) {
  *out = ImportReport();
  Tree tree;
  const fs::path scratch = fs::path(data_root) / ".unpacking";
  struct Cleanup {  // a 7z's image unpacked for the take-in goes with it
    Tree& t;
    ~Cleanup() {
      std::error_code ec;
      if (t.unpacked.empty()) return;
      // The image closed first: its readers hold it open, and an open file is not removed on
      // every platform.
      t.files.clear();
      t.disc.reset();
      fs::remove(t.unpacked, ec);
      fs::remove(fs::path(t.unpacked).parent_path(), ec);  // the scratch folder, when empty
    }
  } cleanup{tree};
  if (!(opts.open ? opts.open(&tree, error) : open_tree(from, &tree, error, scratch.string())))
    return false;
  tree.source = from;
  std::string prefix;
  const classic::content::Profile* game = find_game(tree, &prefix);
  const PackIdentifier identify =
      opts.identify ? opts.identify : PackIdentifier(classic::content::known_pack);
  // Taken in before and unchanged since: nothing to read (import.hpp § Taken in once). Only the
  // base game's folder and the packs' folders named after them are known before the packs are
  // read, so a source of packs alone is checked against every game's taken files.
  if (game != nullptr && opts.takes && !opts.takes(*game)) {
    *error = "it holds " + std::string(game->what) + ", which this version does not play yet";
    return false;
  }
  const auto place_of = [&](const classic::content::Profile& p, std::string* why) {
    return opts.place ? fs::path(opts.place(p, why)) : fs::path(data_root) / std::string(p.id);
  };
  const std::string print = fingerprint(tree);
  for (const classic::content::Profile& p : classic::content::kProfiles) {
    if ((game != nullptr && game != &p) || (opts.takes && !opts.takes(p))) continue;
    std::string out_of_reach;
    const fs::path dir = place_of(p, &out_of_reach);
    if (!dir.empty() && taken_before(dir, print, opts.music, p, &out->packs, &out->base) &&
        out->base == (game != nullptr)) {
      out->game = &p;
      out->game_dir = dir.string();
      out->unchanged = true;
      return true;
    }
  }
  if (opts.taken_only) {
    *error = from + " has not been taken in, or changed since it was";
    return false;
  }
  out->packs.clear();
  const std::vector<FoundPack> packs = find_packs(tree, game, identify);
  if (game == nullptr && packs.empty()) {
    *error = "no game this knows is in " + from + " (looked for " +
             classic::content::first_pack_path(classic::content::q1_profile()) +
             ", the other games' first packs and their mission packs at any depth); point at the "
             "game's own folder, its disc, its disc image or its release archive";
    return false;
  }
  out->base = game != nullptr;
  if (game == nullptr) game = packs[0].game;
  out->game = game;
  for (const FoundPack& f : packs)
    if (f.game == game) out->packs.push_back(f.pack);
  // In the game's own order, whatever order the source's folders were listed in.
  std::sort(out->packs.begin(), out->packs.end(), std::less<>());
  std::string out_of_reach;
  const fs::path dir = place_of(*game, &out_of_reach);
  if (dir.empty()) {
    *error = out_of_reach;
    return false;
  }
  // The game's own folder pointed at: it plays from there, and a copy onto itself would read the
  // files it is writing.
  if (std::error_code same; !opts.open && fs::equivalent(from, dir, same)) {
    out->game_dir = dir.string();
    out->unchanged = true;
    return true;
  }
  out->game_dir = dir.string();
  const auto say = [&](const std::string& s) {
    if (opts.progress) opts.progress(s);
  };
  const std::string lp = lower(prefix);
  // Each folder copied: its place in the tree (lower case, '/' at the end) and its name in the
  // data folder; `archives` takes the archives at its top too, not only its content folders.
  struct Root {
    std::string at, name;
    bool archives;
    bool base = false;  // the base folder: the game's loose files are taken from it
  };
  std::vector<Root> roots;
  if (out->base) {
    roots.push_back({lp + lower(game->base_dir) + "/", std::string(game->base_dir), true, true});
    if (!game->multiplayer_dir.empty())
      roots.push_back(
          {lp + lower(game->multiplayer_dir) + "/", std::string(game->multiplayer_dir), true});
  }
  std::vector<std::pair<std::string, const TreeFile*>> singles;  // a pack under another name
  for (const FoundPack& f : packs) {
    if (f.game != game) continue;
    const std::string folder(f.pack->folder);
    if (f.named) roots.push_back({f.root, folder, true});
    if (!f.loose.empty()) roots.push_back({f.loose, folder, false});
    if (!f.patch.empty()) roots.push_back({f.patch, std::string(game->base_dir), false});
    if (!f.pack_file.empty())
      for (const TreeFile& t : tree.files)
        if (t.path == f.pack_file)
          singles.emplace_back(folder + "/" + classic::content::pack_name(*game, 0), &t);
  }
  const auto put = [&](const std::string& rel, const std::vector<uint8_t>& bytes,
                       const BytesTold& told = {}) {
    say("copying " + rel);
    if (same_file(dir / rel, bytes)) {
      out->same.push_back(rel);
      return true;
    }
    if (out->copied.empty()) {  // a take-in that stops half way leaves no claim behind
      std::error_code ec;
      fs::remove(dir / taken_name(out->packs, out->base), ec);
    }
    if (!write_whole(dir / rel, bytes, error, told)) return false;
    out->copied.push_back(rel);
    return true;
  };
  // Every file to copy and its size first, so the share copied is by bytes.
  struct Pick {
    std::string rel;
    const TreeFile* file;
    bool base_pack;  // a pack of the base folder: its music is read below
  };
  std::vector<Pick> picks;
  for (const TreeFile& f : tree.files) {
    const std::string l = lower(f.path);
    for (const Root& root : roots) {
      if (!l.starts_with(root.at)) continue;
      const std::string rest = l.substr(root.at.size());
      const size_t slash = rest.find('/');
      const bool keep = (slash == std::string::npos ? root.archives && numbered_pack(*game, rest)
                                                    : content_folder(rest.substr(0, slash))) ||
                        (root.base && loose_file(*game, rest));
      if (!keep) continue;
      picks.push_back({root.name + "/" + rest, &f,
                       out->base && root.at == roots[0].at && ext_of(rest) == ".pak"});
      break;
    }
  }
  for (const auto& [rel, f] : singles) picks.push_back({rel, f, false});
  // Copied by name; of two that differ only in case the later in the tree is the one kept.
  std::stable_sort(picks.begin(), picks.end(),
                   [](const Pick& a, const Pick& b) { return a.rel < b.rel; });
  uint64_t total = 0, done = 0;
  for (const Pick& p : picks) total += p.file->size;
  const std::string copying = "Copying " + std::string(game->what);
  const auto share = [&](const std::string& what, double v) {
    if (opts.share) opts.share(what, v);
  };
  share(copying, 0);
  std::vector<std::pair<std::string, std::vector<uint8_t>>> base_packs;  // for music
  for (const Pick& p : picks) {
    // Reading a file is half its share and writing it the other half, told as its bytes go.
    const auto half = [&](uint64_t before) {
      return [&, before](uint64_t bytes) {
        if (total > 0)
          share(copying, (static_cast<double>(done) +
                          static_cast<double>(std::min(before + bytes, 2 * p.file->size)) / 2) /
                             static_cast<double>(total));
      };
    };
    std::vector<uint8_t> bytes;
    if (!p.file->read(&bytes, error, half(0))) return false;
    if (is_archive(p.rel) && !reads_as_archive(bytes)) {  // never over the good one taken before
      *error = p.file->path + " is damaged or cut short, so " + std::string(game->what) +
               " was not copied; copy the game's files again from where you got them";
      return false;
    }
    if (!put(p.rel, bytes, half(p.file->size))) return false;
    done += p.file->size;
    share(copying, total == 0 ? 1.0 : static_cast<double>(done) / static_cast<double>(total));
    if (p.base_pack) base_packs.emplace_back(p.rel, std::move(bytes));
  }
  if (!out->base)
    out->notes.push_back(std::string(game->what) + " itself was not in " + from +
                         "; its mission packs play only over it, so take it in too");
  // A release that prints its words by key (quakec/localized.hpp) keeps their table in its own
  // archives beside the base folder (`*.kpf`): that one file is taken out of the first that has
  // it and kept loose in the base folder, where the game reads it.
  for (const TreeFile& f : tree.files) {
    if (!out->base) break;
    const std::string l = lower(f.path);
    if (!l.starts_with(lp) || l.find('/', lp.size()) != std::string::npos || ext_of(l) != ".kpf")
      continue;
    std::vector<uint8_t> bytes;
    std::string why;
    vfs::Zip zip;
    if (!f.read(&bytes, &why) || !vfs::read_zip(bytes, &zip, &why)) continue;
    const vfs::ZipEntry* e = vfs::zip_find(zip, kWordsFile);
    std::vector<uint8_t> text;
    if (e == nullptr || !vfs::zip_unpack(bytes, *e, &text, &why)) continue;
    if (!put(std::string(game->base_dir) + "/" + std::string(kWordsFile), text)) return false;
    break;
  }
  if (!opts.music) {
    write_taken(dir, from, print, false, *out);
    return true;
  }
  // The music: the base game's into `<data>/<id>/music`; a disc of mission packs alone, its
  // tracks into the pack's folder (`<data>/<id>/<pack>/music`), which the pack plays first. A
  // disc carrying two packs and one set of tracks (Quake's two packs on one disc, whose maps both
  // ask for tracks 2..9) plays those tracks for either pack, as the disc did: each pack keeps them.
  if (!out->base && !out->packs.empty()) out->music_folder = std::string(out->packs[0]->folder);
  const std::string music_dir =
      out->music_folder.empty() ? out->game_dir : (dir / out->music_folder).string();
  const auto keep_track = [&](int n, const Samples& s, MusicSource kind, const std::string& sha,
                              const std::string& what) {
    StoredTrack t;
    std::string why;
    if (!store_track(music_dir, game->id, n, s, kind, sha, &t, &why)) {
      out->notes.push_back(what + ": " + why);
      return;
    }
    out->tracks.push_back(t);
  };
  // Music files: in a music folder at the game's top or beside its base folder, and in its packs.
  struct Found {
    std::string path;
    MusicSource kind;
    std::function<bool(std::vector<uint8_t>*, std::string*)> read;
  };
  std::vector<Found> found;
  const std::string base = lower(game->base_dir);
  for (const TreeFile& f : tree.files) {
    if (!out->base) break;
    MusicSource kind;
    if (!music_source_of(f.path, &kind)) continue;
    const std::string folder = parent_of(f.path);
    if (!music_folder(last_part(folder))) continue;
    const std::string above = lower(parent_of(folder));
    const std::string top = lp.empty() ? "" : lp.substr(0, lp.size() - 1);
    if (above != top && last_part(above) != base) continue;  // another game's or a mod's music
    found.push_back(
        {f.path, kind, [&f](std::vector<uint8_t>* b, std::string* e) { return f.read(b, e); }});
  }
  for (const auto& [name, bytes] : base_packs) {
    vfs::Pak pak;
    std::string why;
    if (!vfs::read_pak(bytes, &pak, &why)) continue;
    for (const vfs::PakEntry& e : pak.entries) {
      MusicSource kind;
      if (!music_source_of(e.path, &kind) || !lower(e.path).starts_with("music/")) continue;
      const std::span<const uint8_t> in = vfs::pak_file(bytes, e);
      std::vector<uint8_t> copy(in.begin(), in.end());
      found.push_back({name + ":" + e.path, kind, [copy](std::vector<uint8_t>* b, std::string*) {
                         *b = copy;
                         return true;
                       }});
    }
  }
  std::stable_sort(found.begin(), found.end(),
                   [](const Found& a, const Found& b) { return a.kind < b.kind; });
  std::vector<std::string> names;
  names.reserve(found.size());
  for (const Found& f : found) names.push_back(last_part(f.path));
  const std::vector<int> numbers = track_numbers(names);
  // The share of the music taken, by its tracks: the disc's audio tracks, then the files.
  const bool from_disc = tree.disc && (out->base || !out->music_folder.empty());
  size_t tracks_total = found.size(), tracks_done = 0;
  if (from_disc)
    for (const vfs::DiscTrack& t : tree.disc->tracks)
      tracks_total += t.kind == vfs::TrackKind::audio ? 1 : 0;
  const std::string music_words = "Taking " + std::string(game->what) + "'s music";
  const auto track_taken = [&] {
    tracks_done++;
    share(music_words, static_cast<double>(tracks_done) / static_cast<double>(tracks_total));
  };
  if (tracks_total > 0) share(music_words, 0);
  // The disc's own audio tracks first: the best source there is.
  if (from_disc) {
    for (const vfs::DiscTrack& t : tree.disc->tracks) {
      if (t.kind != vfs::TrackKind::audio) continue;
      say("taking track " + std::to_string(t.number) + " off the disc");
      std::vector<int16_t> pcm;
      std::string why;
      if (!tree.disc->read_audio(t, &pcm, &why)) {
        out->notes.push_back("disc track " + std::to_string(t.number) + ": " + why);
        track_taken();
        continue;
      }
      Samples s;
      s.data.assign(pcm.begin(), pcm.end());
      keep_track(t.number, s, MusicSource::disc, "", "disc track " + std::to_string(t.number));
      track_taken();
    }
  }
  for (size_t i = 0; i < found.size(); i++) {
    if (numbers[i] == 0) {
      out->notes.push_back(found[i].path + ": its name gives no track number; left out");
      track_taken();
      continue;
    }
    say("taking track " + std::to_string(numbers[i]) + " from " + found[i].path);
    std::vector<uint8_t> bytes;
    Samples s;
    std::string why;
    if (!found[i].read(&bytes, &why) || !decode_music(bytes, found[i].kind, &s, &why)) {
      out->notes.push_back(found[i].path + ": " + why);
      track_taken();
      continue;
    }
    keep_track(numbers[i], s, found[i].kind, assets::sha256_hex(bytes), found[i].path);
    track_taken();
  }
  std::stable_sort(out->tracks.begin(), out->tracks.end(),
                   [](const StoredTrack& a, const StoredTrack& b) { return a.track < b.track; });
  for (size_t i = 1; i < out->packs.size() && !out->base && !out->tracks.empty(); i++) {
    const fs::path to = dir / std::string(out->packs[i]->folder) / "music";
    std::error_code ec;
    fs::create_directories(to, ec);
    fs::copy(fs::path(music_dir) / "music", to,
             fs::copy_options::overwrite_existing | fs::copy_options::recursive, ec);
    if (ec)
      out->notes.push_back(std::string(out->packs[i]->name) + " kept no music: " + ec.message());
  }
  write_taken(dir, from, print, true, *out);
  return true;
}

}  // namespace ge::classic::content
