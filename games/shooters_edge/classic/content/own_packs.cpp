// A pack someone made, checked, installed and removed (own_packs.hpp).
//
// ge:summary Where each file of a downloaded pack goes, the archives written, the list of them
// ge:keywords check_pack install_pack remove_pack added_packs files-added unsafe-names zip-writer
// ge:skill classic vfs
// ge:test tests/classic_content_own_packs_test.cpp
#include "shooters_edge/classic/content/own_packs.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <map>
#include <span>
#include <system_error>
#include <utility>

#include "audio/flac.hpp"
#include "audio/wav.hpp"
#include "core/read_file.hpp"
#include "shooters_edge/classic/content/asset_kinds.hpp"
#include "shooters_edge/classic/content/own_pictures.hpp"
#include "shooters_edge/classic/content/put_file.hpp"
#include "shooters_edge/classic/content/soundtrack.hpp"
#include "vfs/zip.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

namespace {

constexpr uint64_t kLargestFile = uint64_t(256) << 20;
constexpr uint64_t kLargestPack = uint64_t(3800) << 20;  // a zip's offsets are 32 bits
constexpr size_t kMostFiles = 65000;
constexpr int kWidestPicture = 16384;
constexpr const char* kList = "files-added.txt";

using Bytes = std::span<const uint8_t>;

bool one_of(std::string_view word, std::initializer_list<std::string_view> words) {
  return std::find(words.begin(), words.end(), word) != words.end();
}

std::string_view file_of(std::string_view path) {
  const size_t cut = path.rfind('/');
  return cut == std::string_view::npos ? path : path.substr(cut + 1);
}
std::string_view ending_of(std::string_view path) {
  const std::string_view file = file_of(path);
  const size_t dot = file.rfind('.');
  return dot == std::string_view::npos ? std::string_view{} : file.substr(dot);
}
std::string_view stem_of(std::string_view path) {
  return path.substr(0, path.size() - ending_of(path).size());
}

// A name that stays in the folder it is unpacked in, whatever the system.
bool safe_name(std::string_view name) {
  if (name.empty() || name.size() > 200 || name.front() == '/') return false;
  for (const char c : name)
    if (static_cast<unsigned char>(c) < ' ' || c == ':' || c == '\\') return false;
  for (size_t at = 0; at <= name.size();) {
    const size_t cut = std::min(name.find('/', at), name.size());
    const std::string_view part = name.substr(at, cut - at);
    if (part.empty() || part == "." || part == "..") return false;
    at = cut + 1;
  }
  return true;
}

int be16(Bytes b, size_t at) { return at + 2 <= b.size() ? b[at] << 8 | b[at + 1] : 0; }
int le16(Bytes b, size_t at) { return at + 2 <= b.size() ? b[at] | b[at + 1] << 8 : 0; }

}  // namespace

bool picture_size(Bytes b, std::string_view ending, int* w, int* h) {
  if (ending == ".png") {
    constexpr std::array<uint8_t, 8> kSign = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    if (b.size() < 33 || !std::equal(kSign.begin(), kSign.end(), b.begin())) return false;
    if (be16(b, 16) != 0 || be16(b, 20) != 0) return false;  // past 65535
    *w = be16(b, 18);
    *h = be16(b, 22);
  } else if (ending == ".tga") {
    if (b.size() < 18) return false;
    *w = le16(b, 12);
    *h = le16(b, 14);
  } else {
    if (b.size() < 4 || b[0] != 0xff || b[1] != 0xd8) return false;
    for (size_t at = 2; at + 9 < b.size() && b[at] == 0xff;) {
      const uint8_t kind = b[at + 1];
      if (kind >= 0xc0 && kind <= 0xcf && kind != 0xc4 && kind != 0xc8 && kind != 0xcc) {
        *h = be16(b, at + 5);
        *w = be16(b, at + 7);
        break;
      }
      at += 2 + size_t(be16(b, at + 2));
    }
  }
  return *w > 0 && *h > 0;
}

namespace {

// The place of a file that is no picture: from the folder the game keeps its kind in, where its
// path has one; else that folder itself for a kind that has only one. "" when neither says.
std::string place_of_file(std::string_view key) {
  for (const std::string_view folder :
       {"sound/", "models/", "progs/", "maps/", "music/", "env/", "players/", "sprites/",
        "scripts/", "locs/", "lits/", "video/", "textures/", "gfx/"}) {
    size_t at = key.find(folder);
    while (at != std::string_view::npos && at > 0 && key[at - 1] != '/')
      at = key.find(folder, at + 1);
    if (at != std::string_view::npos) return std::string(key.substr(at));
  }
  const std::string_view ending = ending_of(key);
  const std::string file(file_of(key));
  if (one_of(ending, {".bsp", ".lit", ".ent", ".aas"})) return "maps/" + file;
  if (ending == ".loc") return "locs/" + file;
  if (ending == ".shader" || ending == ".arena") return "scripts/" + file;
  if (ending == ".cin" || ending == ".roq") return "video/" + file;
  if (one_of(ending, {".mdl", ".spr"})) return "progs/" + file;
  return {};
}

// A picture the game reads only as a file of its own folders: its texture packs are not asked.
bool beside_the_packs(std::string_view to) {
  return to.starts_with("env/") || to.starts_with("gfx/env/") || to.starts_with("crosshairs/");
}

// What is a program, a game's code or something a system runs.
bool is_program(std::string_view ending) {
  return one_of(ending, {".exe", ".dll", ".so",  ".dylib", ".bat", ".cmd",    ".com",
                         ".sh",  ".ps1", ".vbs", ".js",    ".scr", ".msi",    ".lnk",
                         ".app", ".jar", ".py",  ".qvm",   ".dat", ".command"});
}
bool is_mod_file(std::string_view file) {
  return one_of(file, {"progs.dat", "qwprogs.dat", "csprogs.dat", "qagame.qvm", "cgame.qvm",
                       "gamex86.dll", "gamex64.dll", "gamex86_64.dll", "game.dll", "game.so",
                       "gamei386.so", "gamex86_64.so", "gamex86.so"});
}

bool open_source(const PackAsk& ask, vfs::SearchPath* out, std::string* error) {
  std::error_code ec;
  const fs::path at(ask.source);
  if (fs::is_directory(at, ec)) {
    if (!vfs::add_directory(out, ask.source, "pack", error)) return false;
    // Archives a download was unpacked to.
    const std::vector<std::string> names = out->sources.back().files;
    for (const std::string& n : names)
      if (one_of(ending_of(own_key(n)), {".pk3", ".pak", ".pkz"}) &&
          !vfs::add_archive_file(out, (at / n).string(), "pack", error))
        return false;
    return true;
  }
  if (!fs::is_regular_file(at, ec)) {
    *error = "there is nothing at " + ask.source;
    return false;
  }
  const std::string key = own_key(at.filename().string());
  const std::string_view ending = ending_of(key);
  if (one_of(ending, {".7z", ".rar", ".gz", ".tar", ".xz", ".lzh", ".lha"})) {
    *error = "a " + std::string(ending) +
             " archive is not looked into: unpack it into a new folder "
             "and name that folder";
    return false;
  }
  if (one_of(ending, {".mp3", ".opus", ".m4a", ".wma"})) {
    *error = "the games play .wav, .ogg and .flac, not " + std::string(ending) +
             ": make it one of those first";
    return false;
  }
  if (one_of(ending, {".png", ".tga",  ".jpg",    ".jpeg", ".wav", ".ogg", ".flac", ".loc", ".lit",
                      ".ent", ".mdl",  ".md2",    ".md3",  ".mdc", ".spr", ".sp2",  ".iqm", ".bsp",
                      ".aas", ".skin", ".shader", ".cin",  ".roq", ".lmp", ".pcx",  ".wal"}))
    return vfs::add_file(out, at.has_parent_path() ? at.parent_path().string() : ".",
                         at.filename().string(), "pack", error);
  return vfs::add_archive_file(out, ask.source, "pack", error);
}

// The one folder every picture lies in that says nothing of the game, taken off as often as there
// is one ("My pack/new/").
void take_wrappers_off(const SearchPath& files, const KnownPictures& known, const Profile& content,
                       std::vector<std::string>& names) {
  const auto is_map = [&](const std::string& folder) {
    return vfs::find(files.vfs, "maps/" + folder + ".bsp") != nullptr;
  };
  for (;;) {
    std::string all;
    for (const std::string& n : names) {
      if (n.empty()) continue;
      const size_t cut = n.find('/');
      if (cut == std::string::npos) return;
      if (all.empty()) all = n.substr(0, cut + 1);
      if (!n.starts_with(all)) return;
    }
    if (all.empty() || is_map(all.substr(0, all.size() - 1))) return;
    // A folder the game has is no wrapper: a name placed by it starts there.
    for (const std::string& n : names)
      if (!n.empty() && (place_of(known, content, n) == n || known.contains(stem_of(n)) ||
                         known.contains("textures/" + std::string(stem_of(n)))))
        return;
    for (std::string& n : names)
      if (!n.empty()) n.erase(0, all.size());
  }
}

// The map `textures/<map>/x` is for alone; "" when the game has no map of that name.
std::string map_of(const SearchPath& files, std::string_view to) {
  if (!to.starts_with("textures/")) return {};
  const size_t cut = to.find('/', 9);
  if (cut == std::string_view::npos) return {};
  std::string folder(to.substr(9, cut - 9));
  return vfs::find(files.vfs, "maps/" + folder + ".bsp") != nullptr ? folder : std::string();
}

// Whether the picture `to` stands for one the game has: itself, a map's own copy of it
// (textures/dm3/x), or a map of its surface (x_norm).
bool stands_for(const SearchPath& files, const KnownPictures& known, std::string_view to) {
  const std::string stem(without_map_ending(stem_of(to)));
  if (known.contains(stem)) return true;
  if (!stem.starts_with("textures/")) return false;
  const size_t cut = stem.find('/', 9);
  if (cut == std::string::npos) return false;
  const std::string folder = stem.substr(9, cut - 9);
  const bool of_maps =
      vfs::find(files.vfs, "maps/" + folder + ".bsp") != nullptr ||
      (files.groups && std::any_of(files.groups->maps.begin(), files.groups->maps.end(),
                                   [&](const auto& g) { return own_key(g.name) == folder; }));
  return of_maps && known.contains("textures/" + stem.substr(cut + 1));
}

// The names of an ordinary picture's endings in the game's words: what is not read and why.
std::string not_read(std::string_view ending) {
  if (one_of(ending, {".dds", ".psd", ".xcf", ".gif", ".bmp", ".webp", ".tif", ".tiff", ".ktx"}))
    return "the games read .png, .tga and .jpg pictures, not " + std::string(ending);
  if (one_of(ending, {".mp3", ".opus", ".m4a", ".wma"}))
    return "sounds and music are .wav, .ogg or .flac files, not " + std::string(ending);
  if (is_program(ending)) return "it is a program, and none is ever put in a game";
  return "no kind of file the games read from a pack";
}

// A sound or a track as the games keep it; false with the reason.
bool turned(PackTurn turn, std::string_view from, std::vector<uint8_t>* bytes, std::string* why) {
  MusicSource kind;
  Samples s;
  if (!music_source_of(from, &kind) || !decode_music(*bytes, kind, &s, why)) return false;
  if (turn == PackTurn::flac) {
    *bytes = audio::flac_encode(s.data, s.channels, s.rate, s.bits);
    return true;
  }
  std::vector<float> samples(s.data.size());
  const float full = float(int64_t(1) << (s.bits - 1));
  for (size_t i = 0; i < samples.size(); ++i) samples[i] = float(s.data[i]) / full;
  *bytes = audio::wav_bytes(samples, s.channels, s.rate);
  return true;
}

// "music/track02.flac" for a track of a game whose music was its disc's; "" for anything else.
std::string track_place(const Profile& content, std::string_view name) {
  if (soundtrack_of(content.id) == nullptr) return {};
  const std::string file(file_of(name));
  if (!file.starts_with("track") && name.find("music/") == std::string_view::npos) return {};
  const int n = track_numbers(std::span(&file, 1))[0];
  return n > 1 ? "music/" + track_file(n) : std::string();
}

// One folder's or archive's files turned over, in name order.
class Checker {
 public:
  Checker(const SearchPath& files, const Profile& content, const PackAsk& ask, PackCheck* out)
      : files_(files), content_(content), ask_(ask), out_(out) {}

  bool run(std::string* error) {
    known_ = known_pictures(files_, content_);
    std::vector<vfs::Listed> all = vfs::list(out_->source);
    const std::string from = ask_.from.empty() ? "" : own_key(ask_.from) + "/";
    std::vector<std::string> names;
    std::vector<vfs::Listed> listed;
    for (const vfs::Listed& l : all) {
      const std::string_view file = file_of(l.name);
      if (l.name.ends_with('/') || file.empty()) continue;
      if (!from.empty() && !l.name.starts_with(from) &&
          l.name.find("/" + from) == std::string_view::npos)
        continue;
      if (is_mod_file(file)) {
        *error = "it is a mod, not a pack of pictures: it carries the game's programs (" +
                 std::string(l.name) + "). Put its folder beside " +
                 std::string(content_.base_dir) + " and play it as a mod";
        return false;
      }
      if (l.name.starts_with("__macosx/") || file == ".ds_store" || file == "thumbs.db") continue;
      listed.push_back(l);
    }
    if (listed.empty()) {
      *error = ask_.from.empty() ? "there are no files in it"
                                 : "there is no folder " + ask_.from + " in it";
      return false;
    }
    if (listed.size() > kMostFiles) {
      *error = "it holds " + std::to_string(listed.size()) + " files, more than a pack may";
      return false;
    }
    names.reserve(listed.size());
    for (const vfs::Listed& l : listed)
      names.push_back(is_picture(l.name) && safe_name(l.name) ? std::string(l.name) : "");
    take_wrappers_off(files_, known_, content_, names);
    for (size_t i = 0; i < listed.size(); ++i) one(listed[i], names[i]);
    skies();
    if (!letters(error)) return false;
    if (!ask_.as.empty() && !placed(error)) return false;
    settle();
    if (out_->take.empty()) {
      *error = "nothing in it can be used";
      if (!out_->left.empty()) *error += ": " + out_->left[0].from + ": " + out_->left[0].why;
      return false;
    }
    if (out_->bytes > kLargestPack) {
      *error = "it holds more than 3.8 GB; take it a folder at a time";
      return false;
    }
    return true;
  }

 private:
  static bool is_picture(std::string_view name) {
    return one_of(ending_of(name), {".png", ".tga", ".jpg", ".jpeg", ".link"});
  }

  void leave(const vfs::Listed& l, std::string why) {
    out_->left.push_back({std::string(l.name), std::move(why)});
  }

  void one(const vfs::Listed& l, const std::string& unwrapped) {
    const std::string name(l.name);
    const std::string_view ending = ending_of(name), file = file_of(name);
    if (!safe_name(name)) return leave(l, "its name leads out of the folder it belongs in");
    if (one_of(ending, {".txt", ".md", ".nfo", ".html", ".htm", ".pdf", ".rtf", ".diz"}) ||
        file.starts_with("readme") || file.starts_with("licen") || file.starts_with("copying")) {
      out_->read_first.push_back(name);
      return;
    }
    if (ending == ".cfg" && name.find("models/players/") == std::string::npos) {
      out_->configs.push_back(name);
      return;
    }
    PackEntry e;
    e.from = name;
    e.file = l.ref;
    if (is_picture(name)) {
      e.to = place_of(known_, content_, unwrapped);
      if (ending == ".jpeg") e.to.replace(e.to.size() - 5, 5, ".jpg");
      e.picture = !beside_the_packs(e.to);
    } else if (one_of(ending,
                      {".wav",  ".mdl", ".md2",    ".md3", ".mdc",  ".mds", ".spr", ".sp2",  ".iqm",
                       ".skin", ".cfg", ".shader", ".lit", ".bsp",  ".ent", ".loc", ".aas",  ".lmp",
                       ".pcx",  ".wal", ".anm",    ".ogg", ".flac", ".cin", ".roq", ".arena"})) {
      std::string as = name;
      if (one_of(ending, {".wav", ".ogg", ".flac"})) {
        e.to = track_place(content_, name);
        e.music = !e.to.empty();
        if (e.music && ending != ".flac") e.turn = PackTurn::flac;
        if (!e.music && ending != ".wav") {
          e.turn = PackTurn::wav;
          as = std::string(stem_of(name)) + ".wav";
        }
      }
      if (!e.music) e.to = place_of_file(as);
      if (e.to.empty() && ask_.as.empty()) {
        // No folder says it: the one place a file of that name has in the game.
        const std::vector<std::string> named = places_named(files_, file_of(as));
        if (named.size() != 1) {
          std::string why = "nothing says where it goes: its folder is missing";
          for (size_t i = 0; i < named.size() && i < 3; ++i)
            why += (i == 0 ? ", and the game has more than one of that name: " : ", ") + named[i];
          return leave(l, why);
        }
        e.to = named[0];
      }
    } else if (std::ranges::any_of(out_->source.sources, [&](const vfs::Source& s) {
                 return own_key(s.path).ends_with(name);
               })) {
      return;  // an archive in the archive, looked into: its files stand in the list themselves
    } else {
      return leave(l, not_read(ending));
    }
    if (l.ref.size == 0) return leave(l, "it is empty");
    if (l.ref.size > kLargestFile) return leave(l, "it is larger than a game's file may be");
    std::vector<uint8_t> bytes;
    std::string why;
    if (!vfs::read(out_->source, l.ref, &bytes, &why)) return leave(l, "it does not read: " + why);
    if (is_picture(name) && ending != ".link") {
      if (!picture_size(bytes, ending, &e.width, &e.height))
        return leave(l, "it is not the picture its name says");
      if (std::max(e.width, e.height) > kWidestPicture)
        return leave(l, "it is wider or taller than 16384");
    }
    if (e.turn != PackTurn::as_it_is && !turned(e.turn, name, &bytes, &why))
      return leave(l, "it does not play: " + why);
    if (!e.music && ask_.as.empty() && !fits(l, e.to, bytes)) return;
    out_->take.push_back(std::move(e));
  }

  // Read as the game will read it at `to`; false when it was left out.
  bool fits(const vfs::Listed& l, const std::string& to, Bytes bytes) {
    std::vector<std::string> mind;
    std::string why = unfit(files_, to, bytes, &mind);
    if (!why.empty()) {
      leave(l, std::move(why));
      return false;
    }
    for (std::string& m : mind) {
      // A picture the pack brings itself.
      const auto brought = [&](const vfs::Listed& other) {
        const std::string_view stem = stem_of(other.name);
        return !stem.empty() && m.starts_with("its picture ") &&
               m.find(std::string(file_of(stem)) + ".") != std::string::npos;
      };
      if (!std::ranges::any_of(vfs::list(out_->source), brought))
        out_->minds.push_back({std::string(l.name), std::move(m)});
    }
    return true;
  }

  // Six square sides of one name are a sky, wherever they lay: they go in env/.
  void skies() {
    constexpr std::array<std::string_view, 6> kSides = {"rt", "bk", "lf", "ft", "up", "dn"};
    std::map<std::string, std::map<std::string_view, size_t>> sets;
    for (size_t i = 0; i < out_->take.size(); ++i) {
      const PackEntry& e = out_->take[i];
      const std::string_view stem = stem_of(e.from);
      if (!is_picture(e.from) || e.width != e.height || file_of(stem).size() < 3) continue;
      if (known_.contains(without_map_ending(stem_of(e.to)))) continue;
      const auto side = std::ranges::find(kSides, stem.substr(stem.size() - 2));
      if (side != kSides.end()) sets[std::string(stem.substr(0, stem.size() - 2))][*side] = i;
    }
    for (const auto& [base, sides] : sets) {
      if (sides.size() != kSides.size()) continue;
      std::string name(file_of(base));
      for (const auto& [side, i] : sides) {
        PackEntry& e = out_->take[i];
        e.to = "env/" + name + std::string(side) + std::string(ending_of(e.to));
        e.picture = false;
      }
      if (name.size() > 1 && name.ends_with('_')) name.pop_back();
      out_->skies.push_back(std::move(name));
    }
  }

  // The picture asked for as the letters goes in their place; any other set is named.
  bool letters(std::string* error) {
    const std::string place(letters_place(content_));
    std::vector<size_t> sets;
    for (size_t i = 0; i < out_->take.size(); ++i) {
      const PackEntry& e = out_->take[i];
      if (!e.picture || e.width != e.height || e.width < 128) continue;
      if (!ask_.as.empty()) continue;  // its place is said
      const std::string stem(stem_of(e.to));
      const bool other = stem.starts_with("textures/charsets/") ||
                         (!known_.contains(without_map_ending(stem)) &&
                          (out_->take.size() <= 12 || stem.find("charset") != std::string::npos ||
                           stem.find("font") != std::string::npos));
      if (stem != place && other) sets.push_back(i);
      if (stem == place) sets.insert(sets.begin(), i);
    }
    if (!ask_.letters) {
      for (const size_t i : sets)
        if (stem_of(out_->take[i].to) != place)
          out_->charsets.push_back(std::string(stem_of(file_of(out_->take[i].from))));
      return true;
    }
    const std::string asked = own_key(ask_.charset);
    std::vector<size_t> named;
    for (size_t i = 0; i < out_->take.size(); ++i) {
      const std::string from(stem_of(out_->take[i].from));
      if (out_->take[i].picture && !asked.empty() &&
          (from == stem_of(asked) || file_of(from) == stem_of(asked)))
        named.push_back(i);
    }
    if (asked.empty()) named = sets;
    if (asked.empty() && named.empty() && out_->take.size() == 1) named = {0};
    if (named.size() != 1) {
      std::string names;
      for (const size_t i : sets)
        names += (names.empty() ? "" : ", ") + std::string(stem_of(file_of(out_->take[i].from)));
      *error = named.empty() ? "no picture of letters by that name is in it"
                             : "more than one set of letters is in it, so name one";
      if (!names.empty()) *error += " (" + names + ")";
      return false;
    }
    // Only the letters are taken: the rest of such a pack is other sets of them.
    PackEntry e = std::move(out_->take[named[0]]);
    e.to = place + std::string(ending_of(e.to));
    e.picture = true;
    out_->take.clear();
    out_->take.push_back(std::move(e));
    return true;
  }

  bool placed(std::string* error) {
    const std::string to = own_key(ask_.as);
    if (out_->take.size() != 1) {
      *error =
          "a place can be named for one file, and it holds " + std::to_string(out_->take.size());
      return false;
    }
    if (!safe_name(to)) {
      *error = ask_.as + " is not a place in the game's folder";
      return false;
    }
    PackEntry& e = out_->take[0];
    const std::string track = track_place(content_, to);
    const bool heard = one_of(ending_of(e.from), {".wav", ".ogg", ".flac"});
    if (heard) {
      e.music = !track.empty() && to.starts_with("music/");
      const std::string_view kept = e.music ? ".flac" : ".wav";
      e.turn = ending_of(e.from) == kept ? PackTurn::as_it_is
               : e.music                 ? PackTurn::flac
                                         : PackTurn::wav;
      const bool ended = one_of(ending_of(to), {".wav", ".ogg", ".flac"});
      e.to = e.music ? track : std::string(ended ? stem_of(to) : to) + ".wav";
    } else {
      const std::string ending(ending_of(e.to.empty() ? e.from : e.to));
      e.to = ending_of(to) == ending ? to : to + ending;
    }
    e.picture = is_picture(e.to) && !beside_the_packs(e.to);
    std::vector<uint8_t> bytes;
    if (e.picture || e.music) return true;
    if (!vfs::read(out_->source, e.file, &bytes, error) ||
        (e.turn != PackTurn::as_it_is && !turned(e.turn, e.from, &bytes, error)))
      return false;
    if (fits({e.from, e.file}, e.to, bytes)) return true;
    *error = out_->left.back().why;
    return false;
  }

  // Two files for one place, what the game knows, and the sum.
  void settle() {
    std::map<std::string, size_t> at;
    std::vector<PackEntry> take;
    for (PackEntry& e : out_->take) {
      const auto [it, first] = at.emplace(e.to, take.size());
      if (!first) {
        out_->clashes.push_back({e.from, e.to});
        continue;
      }
      if (const std::string map = map_of(files_, e.to); !map.empty()) ++out_->maps[map];
      e.known = e.picture && e.to.find("levelshots/") == std::string::npos
                    ? stands_for(files_, known_, e.to)
                : e.picture || e.music || beside_the_packs(e.to) || e.to.starts_with("maps/") ||
                        e.to.starts_with("locs/") || new_figure(e.to)
                    ? true
                    : vfs::find(files_.vfs, e.to) != nullptr;
      out_->known += e.known ? 1 : 0;
      out_->bytes += e.file.size;
      take.push_back(std::move(e));
    }
    out_->take = std::move(take);
  }

  // A figure's or a skin's own folder: a new one is no mistake, the menu lists it.
  static bool new_figure(std::string_view to) {
    return to.starts_with("players/") || to.starts_with("models/players/");
  }

  const SearchPath& files_;
  const Profile& content_;
  const PackAsk& ask_;
  PackCheck* out_;
  KnownPictures known_;
};

// A zip of stored files written as they come.
class ZipWriter {
 public:
  explicit ZipWriter(const fs::path& to) : out_(to, std::ios::binary) {}

  void add(const std::string& name, Bytes bytes) {
    const uint32_t crc = vfs::crc32_of(bytes), size = uint32_t(bytes.size()), at = at_;
    std::string head;
    put(head, 0x04034b50, 4);
    common(head, crc, size, name);
    put(head, 0, 2);
    write(head + name);
    write(bytes);
    put(ends_, 0x02014b50, 4);
    put(ends_, 20, 2);
    common(ends_, crc, size, name);
    put(ends_, 0, 2);  // no extra field
    put(ends_, 0, 2);  // no comment
    put(ends_, 0, 2);  // the first disk
    put(ends_, 0, 2);
    put(ends_, 0, 4);
    put(ends_, at, 4);
    ends_ += name;
    ++files_;
  }

  bool finish() {
    const uint32_t at = at_, size = uint32_t(ends_.size());
    write(ends_);
    std::string end;
    put(end, 0x06054b50, 4);
    put(end, 0, 4);
    put(end, files_, 2);
    put(end, files_, 2);
    put(end, size, 4);
    put(end, at, 4);
    put(end, 0, 2);
    write(end);
    out_.close();
    return !out_.fail();
  }

 private:
  static void put(std::string& to, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) to += char(v >> (8 * i) & 0xff);
  }
  static void common(std::string& to, uint32_t crc, uint32_t size, const std::string& name) {
    put(to, 20, 2);      // the version that reads it
    put(to, 0, 2);       // no flags
    put(to, 0, 2);       // stored
    put(to, 0, 2);       // no time
    put(to, 0x0021, 2);  // 1980-01-01: the same pack gives the same file
    put(to, crc, 4);
    put(to, size, 4);
    put(to, size, 4);
    put(to, uint32_t(name.size()), 2);
  }
  void write(std::string_view s) {
    out_.write(s.data(), std::streamsize(s.size()));
    at_ += uint32_t(s.size());
  }
  void write(Bytes b) {
    write(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()));
  }

  std::ofstream out_;
  std::string ends_;
  uint32_t at_ = 0, files_ = 0;
};

bool write_part(const PackCheck& check, bool pictures, const fs::path& to, uint64_t* size,
                std::string* error) {
  std::error_code ec;
  fs::create_directories(to.parent_path(), ec);
  const fs::path part = to.string() + ".part";
  const auto failed = [&](std::string why) {
    std::error_code no;
    fs::remove(part, no);
    *error = std::move(why);
    return false;
  };
  ZipWriter zip(part);
  for (const PackEntry& e : check.take) {
    if (e.picture != pictures || e.music) continue;
    std::vector<uint8_t> bytes;
    std::string why;
    if (!vfs::read(check.source, e.file, &bytes, &why))
      return failed(e.from + " does not read: " + why);
    if (e.turn != PackTurn::as_it_is && !turned(e.turn, e.from, &bytes, &why))
      return failed(e.from + " does not play: " + why);
    zip.add(e.to, bytes);
  }
  if (!zip.finish()) return failed(to.string() + " could not be written: is the disk full?");
  *size = fs::file_size(part, ec);
  if (fs::exists(to, ec)) return failed(to.string() + " is there already");
  fs::rename(part, to, ec);
  return ec ? failed(to.string() + " could not be written: " + ec.message()) : true;
}

// The list's lines: a pack's `name<TAB>source`, then a `<TAB>size<TAB>path` a file.
bool write_list(const fs::path& keeps, const std::vector<AddedPack>& packs, std::string* error) {
  std::string text =
      "Packs put in this game's folder, and the files of each. Taken out again by name.\n";
  for (const AddedPack& p : packs) {
    text += p.name + "\t" + p.source + "\n";
    for (const AddedPack::File& f : p.files)
      text += "\t" + std::to_string(f.size) + "\t" + f.path + "\n";
  }
  const std::error_code ec = put_file(keeps / kList, text);
  if (ec) *error = (keeps / kList).string() + " could not be written: " + ec.message();
  return !ec;
}

// The two files a pack of this name may have: the list is a text file anyone may change, so
// nothing else it names is ever touched.
std::string pictures_path(const std::string& name) { return "textures/" + name + ".pk3"; }
std::string files_path(const std::string& name) { return "zz-" + name + ".pk3"; }
// ... and a disc's tracks, which are played from files of their own.
bool track_path_of(const std::string& path) {
  int n = 0;
  return std::sscanf(path.c_str(), "music/track%2d.flac", &n) == 1 && n > 1 &&
         path == "music/" + track_file(n);
}

}  // namespace

bool check_pack(const SearchPath& files, const Profile& content, const PackAsk& ask, PackCheck* out,
                std::string* error) {
  *out = {};
  if (!open_source(ask, &out->source, error)) return false;
  return Checker(files, content, ask, out).run(error);
}

std::string pack_name(std::string_view text) {
  std::string out;
  for (const char c : own_key(text)) {
    const bool letter = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    const bool gap = !out.empty() && (out.back() == '-' || out.back() == '_');
    if (letter)
      out += c;
    else if (gap)
      out.back() = '-';
    else if (!out.empty())
      out += c == '_' ? '_' : '-';
    if (out.size() == 48) break;
  }
  while (!out.empty() && (out.back() == '-' || out.back() == '_')) out.pop_back();
  return out.empty() ? "pack" : out;
}

std::vector<AddedPack> added_packs(const fs::path& keeps) {
  std::vector<AddedPack> out;
  std::ifstream in(keeps / kList);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const size_t tab = line.find('\t');
    if (tab == std::string::npos) continue;
    if (tab > 0) {
      const std::string name = line.substr(0, tab);
      if (pack_name(name) == name) out.push_back({name, line.substr(tab + 1), {}});
      continue;
    }
    const size_t next = line.find('\t', 1);
    if (out.empty() || next == std::string::npos) continue;
    AddedPack::File f{line.substr(next + 1), 0};
    std::from_chars(line.data() + 1, line.data() + next, f.size);
    if (f.path == pictures_path(out.back().name) || f.path == files_path(out.back().name) ||
        track_path_of(f.path))
      out.back().files.push_back(std::move(f));
  }
  return out;
}

bool install_pack(const PackCheck& check, const fs::path& keeps, const std::string& name,
                  const std::string& source, AddedPack* out, std::string* error) {
  *out = {name, source, {}};
  std::replace(out->source.begin(), out->source.end(), '\t', ' ');
  std::vector<AddedPack> packs = added_packs(keeps);
  std::error_code ec;
  const bool taken =
      std::any_of(packs.begin(), packs.end(), [&](const AddedPack& p) { return p.name == name; });
  if (taken || fs::exists(keeps / pictures_path(name), ec) ||
      fs::exists(keeps / files_path(name), ec)) {
    *error = "a pack named " + name + " is there already";
    return false;
  }
  const auto undo = [&] {
    for (const AddedPack::File& f : out->files) fs::remove(keeps / f.path, ec);
    return false;
  };
  for (const bool pictures : {true, false}) {
    if (std::none_of(check.take.begin(), check.take.end(),
                     [&](const PackEntry& e) { return e.picture == pictures && !e.music; }))
      continue;
    AddedPack::File f{pictures ? pictures_path(name) : files_path(name), 0};
    if (!write_part(check, pictures, keeps / f.path, &f.size, error)) return undo();
    out->files.push_back(std::move(f));
  }
  for (const PackEntry& e : check.take) {
    if (!e.music) continue;
    if (fs::exists(keeps / e.to, ec)) {
      *error = (keeps / e.to).string() + " is there already";
      return undo();
    }
    std::vector<uint8_t> bytes;
    if (!vfs::read(check.source, e.file, &bytes, error) ||
        (e.turn != PackTurn::as_it_is && !turned(e.turn, e.from, &bytes, error)))
      return undo();
    fs::create_directories((keeps / e.to).parent_path(), ec);
    if (const std::error_code wrong = put_file(keeps / e.to, bytes); wrong) {
      *error = (keeps / e.to).string() + " could not be written: " + wrong.message();
      return undo();
    }
    out->files.push_back({e.to, uint64_t(bytes.size())});
  }
  packs.push_back(*out);
  return write_list(keeps, packs, error) || undo();
}

bool remove_pack(const fs::path& keeps, const std::string& name, std::vector<std::string>* kept,
                 std::string* error) {
  std::vector<AddedPack> packs = added_packs(keeps);
  const auto it =
      std::find_if(packs.begin(), packs.end(), [&](const AddedPack& p) { return p.name == name; });
  if (it == packs.end()) {
    *error = "no pack named " + name + " was put in";
    return false;
  }
  for (const AddedPack::File& f : it->files) {
    std::error_code ec;
    const fs::path at = keeps / f.path;
    if (!fs::is_regular_file(at, ec)) continue;
    if (fs::file_size(at, ec) != f.size) {
      kept->push_back(at.string());
      continue;
    }
    if (!fs::remove(at, ec)) {
      *error = at.string() + " could not be removed: " + ec.message();
      return false;
    }
  }
  packs.erase(it);
  std::error_code ec;
  for (const char* folder : {"textures", "music"})
    if (const fs::path dir = keeps / folder; fs::is_empty(dir, ec) && !ec) fs::remove(dir, ec);
  if (packs.empty()) {
    fs::remove(keeps / kList, ec);
    return true;
  }
  return write_list(keeps, packs, error);
}

}  // namespace ge::classic::content
