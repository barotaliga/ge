// A film's files beside it or in its pack (pack.hpp).
//
// ge:summary The .ges and .gesz opened, a file found in either, the named files packed
// ge:keywords movie gesz pack_film files_of film-files zip reload
// ge:skill movie vfs
// ge:test tests/movie_pack_test.cpp
#include "movie/pack.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <utility>

#include "assets/sha256.hpp"
#include "audio/sound_file.hpp"
#include "core/safe_path.hpp"

namespace ge::movie {
namespace {

namespace fs = std::filesystem;

constexpr uint64_t kMostBytes = uint64_t{4} << 30;  // a zip's own limit

fs::path path_of(std::string_view s) { return {std::u8string(s.begin(), s.end())}; }
std::string words_of(const fs::path& p) {
  const auto s = p.generic_u8string();
  return {s.begin(), s.end()};
}

bool slurp(const fs::path& p, std::vector<uint8_t>& out) {
  std::error_code ec;
  if (!fs::is_regular_file(p, ec)) return false;
  std::ifstream in(p, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), {});
  return !in.bad();
}

bool ends(std::string_view name, std::string_view with) {
  return name.size() > with.size() && vfs::same_name(name.substr(name.size() - with.size()), with);
}

void files_in(const std::vector<Direction>& lines, const auto& add) {
  for (const Direction& d : lines) {
    if (d.verb == Verb::music || d.verb == Verb::sound || d.verb == Verb::act) add(d.text);
    add(d.voice);
    add(d.block.picture);
    files_in(d.inside, add);
  }
}

}  // namespace

bool FilmFiles::open(const fs::path& file, std::string& error) {
  *this = {};
  file_ = file;
  folder_ = file.parent_path();
  name_ = words_of(file.stem());
  std::error_code ec;
  saved_ = fs::last_write_time(file, ec);
  std::vector<uint8_t> bytes;
  if (!slurp(file, bytes)) {
    error = "cannot read " + words_of(file);
    return false;
  }
  if (!ends(words_of(file.filename()), kPackEnding)) {
    text_.assign(bytes.begin(), bytes.end());
    return true;
  }
  return open(name_, std::move(bytes), error);
}

bool FilmFiles::open(std::string name, std::vector<uint8_t> pack, std::string& error) {
  *this = {};
  name_ = std::move(name);
  bytes_ = std::move(pack);
  if (!vfs::read_zip(bytes_, &zip_, &error)) return false;
  std::vector<uint8_t> bytes;
  for (const vfs::ZipEntry& e : zip_.entries) {
    if (!ends(e.name, kScriptEnding) || e.name.find_first_of("/\\") != std::string::npos) continue;
    if (!vfs::zip_unpack(bytes_, e, &bytes, &error)) return false;
    text_.assign(bytes.begin(), bytes.end());
    return true;
  }
  error = "no .ges at the root of the pack " + name_;
  return false;
}

bool FilmFiles::holds(std::string_view file) const {
  if (file.empty() || !core::stays_inside(file)) return false;
  if (packed()) return vfs::zip_find(zip_, file) != nullptr;
  std::error_code ec;
  return fs::is_regular_file(folder_ / path_of(file), ec);
}

std::string FilmFiles::kept_as(std::string_view file) const {
  for (std::string& name : audio::sound_names(file))
    if (holds(name)) return std::move(name);
  return {};
}

bool FilmFiles::read(const std::string& file, std::vector<uint8_t>& out) const {
  const std::string name = kept_as(file);
  if (name.empty()) return false;
  if (!packed()) return slurp(folder_ / path_of(name), out);
  const vfs::ZipEntry* e = vfs::zip_find(zip_, name);
  std::string error;
  return e && vfs::zip_unpack(bytes_, *e, &out, &error);
}

fs::path FilmFiles::path(std::string_view file) const {
  const std::string name = packed() ? std::string{} : kept_as(file);
  return name.empty() ? fs::path{} : folder_ / path_of(name);
}

PackCheck FilmFiles::check() const {
  PackCheck out;
  const vfs::ZipEntry* e = packed() ? vfs::zip_find(zip_, kPackList) : nullptr;
  if (!e) return out;
  out.listed = true;
  std::vector<uint8_t> bytes;
  std::string error;
  PackList list;
  if (!vfs::zip_unpack(bytes_, *e, &bytes, &error) ||
      !read_pack_list({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, list)) {
    out.damaged.emplace_back(kPackList);
    return out;
  }
  for (const PackList::File& f : list.files)
    if (!holds(f.name))
      out.missing.push_back(f.name);
    else if (!read(f.name, bytes) || assets::sha256_hex(bytes) != f.sha)
      out.damaged.push_back(f.name);
  return out;
}

std::vector<std::string> FilmFiles::differing(const ReadFile& game) const {
  std::vector<std::string> out;
  std::vector<uint8_t> bytes;
  PackList list;
  if (!packed() || !game || !read(std::string(kPackList), bytes) ||
      !read_pack_list({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, list))
    return out;
  for (const PackList::File& f : list.own)
    if (game(f.name, bytes) && assets::sha256_hex(bytes) != f.sha) out.push_back(f.name);
  return out;
}

bool FilmFiles::changed() {
  if (packed()) return false;
  std::error_code ec;
  const auto now = fs::last_write_time(file_, ec);
  if (ec || now == saved_) return false;
  std::vector<uint8_t> bytes;
  // An editor may empty the file before it writes it: that is not the film yet.
  if (!slurp(file_, bytes) || bytes.empty()) return false;
  saved_ = now;
  std::string text(bytes.begin(), bytes.end());
  if (text == text_) return false;
  text_ = std::move(text);
  return true;
}

std::vector<std::string> files_of(const Script& script) {
  std::vector<std::string> out;
  const auto add = [&](const std::string& f) {
    if (!f.empty() && std::ranges::find(out, f) == out.end()) out.push_back(f);
  };
  for (const LookLine& l : script.looks) add(l.config);
  for (const SceneLines& s : script.scenes)
    for (const LookLine& l : s.looks) add(l.config);
  for (const FontLine& f : script.fonts)
    if (f.file != "game") add(f.file);
  for (const SceneLines& s : script.scenes)
    if (s.page) add(s.page->picture);
  for (const DemoLine& d : script.demos) add(d.file);
  for (const ActorLine& a : script.actors) {
    add(a.model);
    if (a.skin.find('.') != std::string::npos) add(a.skin);
  }
  for (const SceneLines& s : script.scenes) files_in(s.directions, add);
  return out;
}

bool pack_film(const fs::path& ges, const fs::path& out, Packed& packed, std::string& error,
               const ReadFile& game, const std::vector<std::string>& also) {
  packed = {};
  FilmFiles film;
  if (!film.open(ges, error)) return false;
  if (film.packed()) {
    error = words_of(ges) + " is a pack already";
    return false;
  }
  Script script;
  std::vector<Problem> problems;
  if (!read_script(film.text(), script, problems)) {
    error = "the film does not read:\n" + problem_text(problems);
    return false;
  }
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
  PackList list;
  const auto add = [&](const std::string& name, std::vector<uint8_t> bytes) {
    if (vfs::same_name(name, kPackList)) return;  // an unpacked film's old one
    if (std::ranges::any_of(files, [&](const auto& f) { return vfs::same_name(f.first, name); }))
      return;
    packed.bytes += bytes.size();
    packed.files.push_back(name);
    list.files.push_back({assets::sha256_hex(bytes), name});
    files.emplace_back(name, std::move(bytes));
  };
  add(film.name() + std::string(kScriptEnding),
      std::vector<uint8_t>(film.text().begin(), film.text().end()));
  const fs::path folder = ges.parent_path();
  std::vector<std::string> named = files_of(script);
  if (script.shaped) {  // what only its upright self names
    Script upright;
    if (!read_script(film.text(), upright, problems, true)) {
      error = "the film does not read upright:\n" + problem_text(problems);
      return false;
    }
    for (std::string& f : files_of(upright))
      if (std::ranges::find(named, f) == named.end()) named.push_back(std::move(f));
  }
  for (size_t i = 0; i < named.size(); i++) {
    const std::string f = named[i];
    std::vector<uint8_t> bytes;
    if (!film.read(f, bytes)) {
      packed.own_files.push_back(f);
      continue;
    }
    if (ends(f, ".cfg"))
      for (std::string& c : configs_in({reinterpret_cast<const char*>(bytes.data()), bytes.size()}))
        if (std::ranges::find(named, c) == named.end()) named.push_back(std::move(c));
    std::string name = film.kept_as(f);
    if (std::vector<uint8_t> flac = audio::wav_as_flac(bytes);
        !flac.empty() && ends(name, ".wav")) {
      name.replace(name.size() - 4, 4, ".flac");
      bytes = std::move(flac);
    }
    add(name, std::move(bytes));
    const bool model =
        std::ranges::any_of(script.actors, [&](const auto& a) { return a.model == f; });
    const fs::path beside = path_of(f).parent_path();
    if (!model || beside.empty()) continue;
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(folder / beside, ec))
      if (e.is_regular_file(ec)) names.push_back(words_of(beside / e.path().filename()));
    std::ranges::sort(names);  // a folder lists in no order: the pack is the same every time
    for (const std::string& n : names)
      if (film.read(n, bytes)) add(n, std::move(bytes));
  }
  if (packed.bytes >= kMostBytes) {
    error = "the film's files are over 4 GB, more than one pack holds";
    return false;
  }
  std::vector<std::string> own = packed.own_files;
  for (const std::string& f : also)
    if (std::ranges::find(own, f) == own.end() && !film.has(f)) own.push_back(f);
  std::vector<uint8_t> theirs;
  for (const std::string& f : own)
    if (game && game(f, theirs)) list.own.push_back({assets::sha256_hex(theirs), f});
  const std::string text = write_pack_list(list);
  files.emplace(files.begin(), kPackList, std::vector<uint8_t>(text.begin(), text.end()));
  const std::vector<uint8_t> zip = vfs::write_stored_zip(files);
  std::ofstream to(out, std::ios::binary | std::ios::trunc);
  to.write(reinterpret_cast<const char*>(zip.data()), static_cast<std::streamsize>(zip.size()));
  to.close();
  if (!to) error = "cannot write " + words_of(out);
  return bool(to);
}

}  // namespace ge::movie
