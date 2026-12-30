// One demo read by whichever game's reader owns it, and a folder of them on several threads.
//
// ge:summary A demo's metadata by its game's reader, and a folder's index kept, read and sorted
// ge:keywords demo-metadata demo-index walk archive-of-several zip keep-entry hash threads
// ge:skill replay
// ge:test tests/replay_metadata_index_test.cpp
#include "replay/metadata_index.hpp"
#include "replay/metadata_block.hpp"
#include "replay/metadata_own.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"

#include <algorithm>
#include <atomic>
#include <exception>
#include <fstream>
#include <mutex>
#include <optional>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "assets/sha256.hpp"
#include "core/file_time.hpp"
#include "core/side_work.hpp"
#include "vfs/browse.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace ge::replay::metadata {

namespace {

namespace fs = std::filesystem;

std::string utf8(const std::u8string& s) { return {s.begin(), s.end()}; }

bool file_bytes(const fs::path& path, std::vector<uint8_t>& out) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) return false;
  out.resize(static_cast<size_t>(std::max<std::streamoff>(in.tellg(), 0)));
  in.seekg(0);
  in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
  return static_cast<bool>(in);
}

bool ends_in_block(const fs::path& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  const int64_t size = in ? static_cast<int64_t>(in.tellg()) : 0;
  if (size < kBlockEnd) return false;
  std::vector<uint8_t> end(static_cast<size_t>(kBlockEnd));
  in.seekg(size - kBlockEnd);
  in.read(reinterpret_cast<char*>(end.data()), static_cast<std::streamsize>(kBlockEnd));
  return in && find_block(end, size);
}

std::string_view last_part(std::string_view path) {
  const size_t slash = path.rfind('/');
  return slash == path.npos ? path : path.substr(slash + 1);
}

void problem(Demo& d, std::string line) {
  if (!d.problems) d.problems.emplace();
  d.problems->push_back(std::move(line));
}

bool describes_itself(std::span<const uint8_t> file) {
  Demo d;
  std::string why;
  if (!is_stream(file)) return take_block(file, d, why);
  const std::optional<Trailer> end = read_trailer(file);
  return end && take_own(end->meta, d);
}

// What follows from the matches, where a reader did not say it.
void complete(Demo& d) {
  if (d.maps || !d.matches || d.matches->empty()) return;
  d.maps.emplace();
  for (const Match& m : *d.matches)
    if (std::find(d.maps->begin(), d.maps->end(), m.map) == d.maps->end()) d.maps->push_back(m.map);
}

struct File {
  fs::path path;
  std::string name;  // below the folder
  int64_t size = 0;
  std::string modified;
};

// A name ends in ".zip" with no demo's ending before it, or with one: both may hold several.
bool may_hold_several(std::string_view name) {
  static const std::vector<std::string> zip = {".zip"};
  return vfs::named_as(name, zip);
}

struct Indexer {
  const IndexAsk& ask;
  std::vector<std::string> endings;
  // The entries before, by their file's name (an archive's have several).
  std::unordered_map<std::string, std::vector<const Demo*>> had;
  int64_t made_s = 0;  // when the index before was
  std::mutex m;
  Metadata* out = nullptr;
  IndexTally* tally = nullptr;

  static std::string file_of(std::string_view entry) {
    return std::string(entry.substr(0, entry.find("!/")));
  }
  bool same_program(const std::optional<Generator>& g) const {
    return g && g->name == ask.program.name && g->version == ask.program.version;
  }

  void add(Demo d, size_t IndexTally::*why) {
    if (ask.summary) drop_stats(d);
    const std::lock_guard lock(m);
    (tally->*why)++;
    if (d.problems && !d.problems->empty()) tally->problems++;
    out->demos.push_back(std::move(d));
  }

  // An entry that came from the file beside the demo names who made it; the file must be there
  // still, and none written since the index was.
  bool beside_as_it_was(const File& f, const Demo& d) const {
    if (!ask.own_files) return !d.generator;
    std::error_code none;
    const auto t = fs::last_write_time(metadata_beside(f.path), none);
    if (none) return !d.generator;
    return core::unix_seconds(t) < made_s;
  }

  bool keep(const File& f) {
    const auto it = had.find(f.name);
    if (ask.again || it == had.end()) return false;
    for (const Demo* d : it->second)
      if (d->size != f.size || d->modified != f.modified || !beside_as_it_was(f, *d)) return false;
    for (const Demo* d : it->second) add(*d, &IndexTally::kept);
    return true;
  }

  static void about(Demo& d, const File& f, const std::string& sha) {
    d.size = f.size;
    d.modified = f.modified;
    d.sha256 = sha;
  }

  // The metadata file beside it, when it speaks of these bytes.
  bool beside(const File& f, const std::string& sha) {
    std::vector<uint8_t> text;
    if (!ask.own_files || !file_bytes(metadata_beside(f.path), text)) return false;
    Metadata own;
    std::string error;
    if (!read_metadata({reinterpret_cast<const char*>(text.data()), text.size()}, own, error) ||
        own.index || own.demos.front().sha256 != sha)
      return false;
    Demo& d = own.demos.front();
    if (d.generator && d.generator->name == ask.program.name && !same_program(d.generator))
      return false;  // this program's own from another version: it reads more now, or less wrongly
    d.filename = f.name;
    about(d, f, sha);
    add(std::move(d), &IndexTally::beside);
    return true;
  }

  void one(const File& f) {
    if (keep(f)) return;
    if (Demo d; ask.quick && own_of_file(f.path, d)) {
      d.filename = f.name;
      d.generator.reset();
      d.generated.reset();
      complete(d);
      add(std::move(d), &IndexTally::read);
      return;
    }
    std::vector<uint8_t> bytes;
    if (!file_bytes(f.path, bytes)) {
      Demo d;
      d.filename = f.name;
      d.size = f.size;
      d.modified = f.modified;
      problem(d, "the file could not be opened");
      add(std::move(d), &IndexTally::read);
      return;
    }
    const std::string sha = assets::sha256_hex(bytes);
    // A recording that describes itself is believed over a file beside it.
    if (!describes_itself(bytes) && beside(f, sha)) return;
    if (is_series(bytes)) return series(f, bytes, sha);
    if (may_hold_several(f.name) && several(f, bytes, sha)) return;
    Demo d;
    const Told how = read_demo(std::move(bytes), last_part(f.name), ask.readers, d);
    if (how == Told::unknown) {
      const std::lock_guard lock(m);
      tally->passed_over++;
      return;
    }
    d.filename = f.name;
    about(d, f, sha);
    add(std::move(d), &IndexTally::read);
  }

  // An archive of more than one demo: an entry each.
  bool several(const File& f, std::span<const uint8_t> bytes, const std::string& sha) {
    vfs::Zip zip;
    std::string error;
    if (!vfs::read_zip(bytes, &zip, &error)) return false;
    std::vector<const vfs::ZipEntry*> demos;
    for (const vfs::ZipEntry& e : zip.entries)
      if (vfs::named_as(e.name, endings)) demos.push_back(&e);
    if (demos.size() < 2) return false;
    for (const vfs::ZipEntry* e : demos) {
      std::string inner = e->name;
      std::replace(inner.begin(), inner.end(), '\\', '/');
      const std::string name = f.name + "!/" + inner;
      if (!filename_ok(name)) continue;
      std::vector<uint8_t> file;
      if (!vfs::zip_unpack(bytes, *e, &file, &error)) {
        Demo d;
        problem(d, "its packing is damaged: " + error);
        d.filename = name;
        about(d, f, sha);
        add(std::move(d), &IndexTally::read);
        continue;
      }
      inside(f, name, std::move(file), sha, {});
    }
    return true;
  }

  // One demo of several in the file `f`, whose hash is `sha`; `wrong`: a problem to tell with it.
  void inside(const File& f, const std::string& name, std::vector<uint8_t> file,
              const std::string& sha, const std::string& wrong) {
    Demo d;
    const std::string content = assets::sha256_hex(file);
    if (read_demo(std::move(file), last_part(name), ask.readers, d) == Told::unknown) {
      const std::lock_guard lock(m);
      tally->passed_over++;
      return;
    }
    d.content_sha256 = content;
    if (!wrong.empty()) problem(d, wrong);
    d.filename = name;
    about(d, f, sha);
    add(std::move(d), &IndexTally::read);
  }

  // A demo series: an entry each, also when it holds but one.
  void series(const File& f, std::span<const uint8_t> bytes, const std::string& sha) {
    SeriesView v;
    std::string error;
    if (!read_series(bytes, v, error)) v.cut = error;
    for (size_t i = 0; i < v.entries.size(); i++) {
      const SeriesEntry& e = v.entries[i];
      std::string name = f.name + "!/" + e.name + ".ged";
      std::replace(name.begin(), name.end(), '\\', '/');
      if (!filename_ok(name)) name = f.name + "!/" + std::to_string(i + 1) + ".ged";
      inside(f, name, {e.bytes.begin(), e.bytes.end()}, sha,
             i + 1 == v.entries.size() ? v.cut : std::string());
    }
    if (!v.entries.empty()) return;
    Demo d;
    d.filename = f.name;
    problem(d, v.cut.empty() ? "it holds no demo" : v.cut);
    about(d, f, sha);
    add(std::move(d), &IndexTally::read);
  }
};

}  // namespace

Told read_demo(std::vector<uint8_t> bytes, std::string_view name,
               std::span<const DemoReader> readers, Demo& out) {
  const auto own = [&](std::string_view n) {
    for (const DemoReader& r : readers)
      for (const std::string_view e : r.endings) {
        const std::vector<std::string> one = {std::string(e)};
        if (vfs::named_as(n, one)) return true;
      }
    return false;
  };
  vfs::Unpacked plain;
  std::string error;
  if (!vfs::unpack_one(std::move(bytes), plain, error, own)) {
    problem(out, "its packing is damaged: " + error);
    return own(name) ? Told::problem : Told::unknown;
  }
  // What the demo says of itself in a metadata block is believed, whatever its format is; and the
  // game's own reader is given the demo alone, without the block.
  std::string wrong;
  if (Demo told; !is_stream(plain.bytes)) {
    if (take_block(plain.bytes, told, wrong)) {
      told.filename = std::move(out.filename);
      told.size = out.size;
      told.generator.reset();  // who wrote it into the file is not who reads it now
      told.generated.reset();
      out = std::move(told);
      if (!plain.layers.empty()) out.content_sha256 = assets::sha256_hex(plain.bytes);
      complete(out);
      return Told::read;
    }
  }
  const std::string content =
      plain.layers.empty() ? std::string() : assets::sha256_hex(plain.bytes);
  plain.bytes.resize(without_block(plain.bytes).size());
  // The name that tells the format: the one inside the packing, or this one without `.gz`.
  std::string inner(plain.name.empty() ? name : last_part(plain.name));
  if (plain.name.empty())
    for (size_t i = 0; i < plain.layers.size(); i++) {
      const size_t dot = inner.rfind('.');
      if (dot == inner.npos || !vfs::wrapper_extension(std::string_view(inner).substr(dot))) break;
      inner.resize(dot);
    }
  for (const DemoReader& r : readers) {
    if (!r.mine(plain.bytes, inner)) continue;
    bool good = false;
    try {
      good = r.read(plain.bytes, inner, out, error);
    } catch (const std::exception& e) {
      error = e.what();
    }
    if (!content.empty()) out.content_sha256 = content;
    if (!wrong.empty()) problem(out, wrong);
    if (plain.truncated) problem(out, "its packing ends too early");
    if (!good) problem(out, error.empty() ? "it could not be read to its end" : error);
    complete(out);
    return good && !plain.truncated ? Told::read : Told::problem;
  }
  return Told::unknown;
}

fs::path metadata_beside(const fs::path& demo) {
  fs::path p = demo;
  p += ".json";
  return p;
}

bool index_folder(const IndexAsk& ask, const Metadata* before, Metadata& out, IndexTally& tally,
                  std::string& error) {
  // `before` may be `out` itself.
  Metadata made;
  tally = {};
  Indexer work{
      .ask = ask, .endings = {}, .had = {}, .made_s = 0, .m = {}, .out = &made, .tally = &tally};
  for (const DemoReader& r : ask.readers)
    for (const std::string_view e : r.endings) work.endings.emplace_back(e);
  std::vector<std::string> walked = work.endings;
  walked.emplace_back(".zip");
  if (std::find(walked.begin(), walked.end(), ".ged") != walked.end()) walked.emplace_back(".geds");

  std::error_code ec;
  fs::recursive_directory_iterator it(ask.folder, fs::directory_options::skip_permission_denied,
                                      ec);
  if (ec) {
    error = "the folder could not be opened: " + ec.message();
    return false;
  }
  std::vector<File> files;
  for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
    const std::string name = utf8(it->path().filename().u8string());
    std::error_code bad;
    if (name.starts_with('.')) {
      if (it->is_directory(bad)) it.disable_recursion_pending();
      continue;
    }
    if (!it->is_regular_file(bad)) continue;
    // A demo of a format no reader here knows is still one when it says so itself.
    if (!vfs::named_as(name, walked) && !ends_in_block(it->path())) continue;
    File f;
    f.path = it->path();
    f.name = utf8(it->path().lexically_relative(ask.folder).generic_u8string());
    f.size = static_cast<int64_t>(fs::file_size(f.path, bad));
    if (bad) continue;
    f.modified = date_text(core::unix_seconds(fs::last_write_time(f.path, bad)));
    if (bad || !filename_ok(f.name)) continue;
    files.push_back(std::move(f));
  }
  std::sort(files.begin(), files.end(),
            [](const File& a, const File& b) { return a.name < b.name; });

  const std::string_view detail = ask.summary ? "summary" : "full";
  if (before) {
    // What a person added to the index stays theirs.
    made.url = before->url;
    made.more = before->more;
    std::unordered_set<std::string_view> here;
    for (const File& f : files) here.insert(f.name);
    if (before->generated) work.made_s = date_seconds(*before->generated).value_or(0);
    const bool fuller = before->detail == "summary" && !ask.summary;
    for (const Demo& d : before->demos) {
      const std::string file = Indexer::file_of(d.filename);
      if (!here.contains(file)) tally.gone++;
      if (!fuller && work.same_program(before->generator)) work.had[file].push_back(&d);
    }
  }
  std::atomic<size_t> done{0};
  std::atomic<bool> stopped{false};
  std::mutex told;
  core::run_pieces(files.size(), {.beside_a_game = false, .most = ask.threads}, core::Leg(),
                   [&](size_t i) {
                     if (stopped) return;
                     work.one(files[i]);
                     const size_t n = ++done;
                     if (!ask.progress) return;
                     const std::lock_guard lock(told);
                     if (!ask.progress(n, files.size())) stopped = true;
                   });
  if (stopped) {
    error = "ended before all demos were read";
    return false;
  }
  std::sort(made.demos.begin(), made.demos.end(),
            [](const Demo& a, const Demo& b) { return a.filename < b.filename; });
  made.index = true;
  made.version = kVersion;
  made.generator = ask.program;
  made.detail = std::string(detail);
  if (ask.now_s != 0) made.generated = date_text(ask.now_s);
  out = std::move(made);
  return true;
}

}  // namespace ge::replay::metadata
