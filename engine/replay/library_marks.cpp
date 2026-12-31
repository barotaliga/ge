// The marks kept by file name, and their file: a line each, read leniently and written whole.
//
// ge:summary Recordings' marks found by name, map and start; their file of JSON lines
// ge:keywords recordings marks json-lines file merge stem packing damaged-line unknown-members
// ge:skill replay
// ge:test tests/replay_library_marks_test.cpp
#include "replay/library_marks.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <system_error>
#include <unordered_map>
#include <utility>

#include "core/json_read.hpp"
#include "core/json_write.hpp"
#include "core/read_file.hpp"
#include "core/replace_file.hpp"
#include "vfs/browse.hpp"

namespace ge::replay {

namespace {

struct Kept {
  std::string file, map;  // the file's name with no packing
  int64_t start_s = 0;
  RecordingMark mark;
  // Members of a later version, as they stood: name and JSON.
  std::vector<std::pair<std::string, std::string>> others;

  bool empty() const {
    const RecordingMark& m = mark;
    return !m.favourite && m.tags.empty() && m.note.empty() && m.watched_ms == 0 && m.seen_s == 0 &&
           !m.finished && others.empty();
  }
};

std::string stem_of(std::string_view name) {
  while (true) {
    const size_t dot = name.rfind('.');
    if (dot == std::string_view::npos || dot == 0 || !vfs::wrapper_extension(name.substr(dot)))
      return std::string(name);
    name = name.substr(0, dot);
  }
}

void make_plain(RecordingMark& m) {
  m.plain_tags.clear();
  for (const std::string& t : m.tags) m.plain_tags += plain_letters(t) + '\n';
  m.plain_note = plain_letters(m.note);
}

// The members of a JSON object known to be whole, each value's own text.
std::vector<std::pair<std::string, std::string>> members(std::string_view line) {
  std::vector<std::pair<std::string, std::string>> out;
  size_t i = line.find('{') + 1;
  const auto string_end = [&](size_t at) {  // past the quote that closes the one at `at`
    for (at++; at < line.size() && line[at] != '"'; at++)
      if (line[at] == '\\') at++;
    return std::min(at + 1, line.size());
  };
  while ((i = line.find('"', i)) != std::string_view::npos) {
    const size_t name_end = string_end(i);
    std::string name(line.substr(i + 1, name_end - i - 2));
    size_t at = line.find(':', name_end);
    if (at == std::string_view::npos) break;
    const size_t from = line.find_first_not_of(" \t", at + 1);
    if (from == std::string_view::npos) break;
    int deep = 0;
    for (at = from; at < line.size(); at++) {
      const char c = line[at];
      if (c == '"') {
        at = string_end(at) - 1;
      } else if (c == '{' || c == '[') {
        deep++;
      } else if (deep == 0 && (c == ',' || c == '}')) {
        break;
      } else if (c == '}' || c == ']') {
        deep--;
      }
    }
    out.emplace_back(std::move(name), line.substr(from, at - from));
    i = at;
  }
  return out;
}

std::optional<Kept> read_line(std::string_view line) {
  core::FlatJson all;
  std::string error;
  if (!core::read_flat(line, all, error, true)) return std::nullopt;
  using Kind = core::JsonValue::Kind;
  const auto of = [&](const std::string& name, Kind kind) -> const core::JsonValue* {
    const auto it = all.find(name);
    return it != all.end() && it->second.kind == kind ? &it->second : nullptr;
  };
  const auto text = [&](const char* name) {
    const core::JsonValue* v = of(name, Kind::string);
    return v != nullptr ? v->text : std::string();
  };
  const auto whole = [&](const char* name) {
    const core::JsonValue* v = of(name, Kind::number);
    return v != nullptr && v->number > 0 && v->number < 9e15 ? static_cast<int64_t>(v->number) : 0;
  };
  const auto yes = [&](const char* name) {
    const core::JsonValue* v = of(name, Kind::boolean);
    return v != nullptr && v->boolean;
  };
  Kept k;
  k.file = text("file");
  if (k.file.empty()) return std::nullopt;
  k.map = text("map");
  k.start_s = whole("start");
  k.mark.favourite = yes("favourite");
  for (size_t i = 0;; i++) {
    const core::JsonValue* v = of("tags." + std::to_string(i), Kind::string);
    if (v == nullptr) break;
    k.mark.tags.push_back(v->text);
  }
  k.mark.note = text("note");
  k.mark.watched_ms = whole("watched_ms");
  k.mark.seen_s = whole("seen");
  k.mark.finished = yes("finished");
  constexpr std::string_view kOurs[] = {"file", "map",        "start", "favourite", "tags",
                                        "note", "watched_ms", "seen",  "finished"};
  for (auto& m : members(line))
    if (std::find(std::begin(kOurs), std::end(kOurs), m.first) == std::end(kOurs))
      k.others.push_back(std::move(m));
  make_plain(k.mark);
  return k;
}

std::string line_of(const Kept& k) {
  std::string out = "{\"file\":" + core::json_str(k.file);
  const auto put = [&](std::string_view name, const std::string& value) {
    out.append(",\"").append(name).append("\":").append(value);
  };
  const RecordingMark& m = k.mark;
  if (!k.map.empty()) put("map", core::json_str(k.map));
  if (k.start_s != 0) put("start", core::json_num(k.start_s));
  if (m.favourite) put("favourite", "true");
  if (!m.tags.empty()) put("tags", core::json_strs(m.tags));
  if (!m.note.empty()) put("note", core::json_str(m.note));
  if (m.watched_ms != 0) put("watched_ms", core::json_num(m.watched_ms));
  if (m.seen_s != 0) put("seen", core::json_num(m.seen_s));
  if (m.finished) put("finished", "true");
  for (const auto& [name, value] : k.others) put(name, value);
  return out + "}\n";
}

}  // namespace

struct RecordingMarks::State {
  std::filesystem::path file;
  std::multimap<std::string, Kept, std::less<>> marks;  // by the file's name
  std::string damaged;                                  // lines kept as they stand
  std::string trouble;
  uint64_t number = 0;
  // The file as last read or written: another program's write shows as a difference.
  std::filesystem::file_time_type stamp{};
  uintmax_t bytes = 0;
  // `over`'s last answer, and what it was worked out from.
  std::vector<const RecordingMark*> laid;
  std::vector<std::unique_ptr<RecordingMark>> shared;  // those of matches with copies
  const RecordingRows* laid_over = nullptr;
  uint64_t laid_list = 0, laid_number = 0;

  bool same_file() const {
    std::error_code none;
    const auto size = std::filesystem::file_size(file, none);
    if (none) return bytes == 0;
    return size == bytes && std::filesystem::last_write_time(file, none) == stamp;
  }
  void note_file() {
    std::error_code none;
    bytes = std::filesystem::file_size(file, none);
    if (none) bytes = 0;
    stamp = std::filesystem::last_write_time(file, none);
  }

  void read() {
    marks.clear();
    damaged.clear();
    trouble.clear();
    std::vector<uint8_t> all;
    note_file();
    if (bytes == 0) return;
    if (!core::read_file(file, all)) {
      trouble = "Your marks on demos could not be read: " + file.string();
      return;
    }
    const std::string_view text(reinterpret_cast<const char*>(all.data()), all.size());
    size_t number_of_line = 0, bad = 0, first_bad = 0;
    for (size_t at = 0; at < text.size();) {
      const size_t end = std::min(text.find('\n', at), text.size());
      std::string_view line = text.substr(at, end - at);
      at = end + 1;
      number_of_line++;
      if (line.ends_with('\r')) line.remove_suffix(1);
      if (line.find_first_not_of(" \t") == std::string_view::npos) continue;
      if (auto kept = read_line(line)) {
        std::string name = kept->file;
        marks.emplace(std::move(name), std::move(*kept));
        continue;
      }
      damaged.append(line).append("\n");
      if (bad++ == 0) first_bad = number_of_line;
    }
    if (bad > 0)
      trouble = "Line " + std::to_string(first_bad) +
                (bad > 1 ? " and " + std::to_string(bad - 1) + " more" : std::string()) + " of " +
                file.string() + " could not be read and is left out.";
  }

  bool write() {
    if (file.empty()) return true;
    std::string all;
    for (const auto& [name, k] : marks) all += line_of(k);
    all += damaged;
    std::error_code none;
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(), none);
    std::string why;
    const bool done = core::replace_file(file, all, &why);
    trouble = done ? "" : "Your marks on demos could not be saved: " + why;
    if (done) note_file();
    return done;
  }

  // Of those by the name, the one nothing known speaks against; one that agrees on more first.
  template <class Map>
  static auto look(Map& all, const RecordingFacts& f) -> decltype(&all.begin()->second) {
    decltype(&all.begin()->second) best = nullptr;
    int most = -1;
    const auto [from, to] = all.equal_range(stem_of(f.name));
    for (auto it = from; it != to; ++it) {
      auto& k = it->second;
      const bool maps = !k.map.empty() && !f.map.empty();
      const bool starts = k.start_s != 0 && f.start_s != 0;
      if ((maps && k.map != f.map) || (starts && k.start_s != f.start_s)) continue;
      const int agrees = (maps ? 1 : 0) + (starts ? 2 : 0);
      if (agrees > most) {
        most = agrees;
        best = &k;
      }
    }
    return best;
  }
};

RecordingMarks::RecordingMarks() : st_(std::make_unique<State>()) {}
RecordingMarks::~RecordingMarks() = default;

void RecordingMarks::set_file(const std::filesystem::path& file) {
  st_->file = file;
  st_->marks.clear();
  st_->damaged.clear();
  st_->trouble.clear();
  if (!file.empty()) st_->read();
  st_->number++;
}

const RecordingMark* RecordingMarks::find(const RecordingFacts& facts) const {
  const Kept* k = State::look(std::as_const(st_->marks), facts);
  return k != nullptr ? &k->mark : nullptr;
}

bool RecordingMarks::change(const RecordingFacts& facts,
                            const std::function<void(RecordingMark&)>& how) {
  State& st = *st_;
  if (!st.file.empty() && !st.same_file()) st.read();
  Kept* k = State::look(st.marks, facts);
  if (k == nullptr) {
    std::string name = stem_of(facts.name);
    k = &st.marks.emplace(name, Kept{})->second;
    k->file = std::move(name);
  }
  if (k->map.empty()) k->map = facts.map;
  if (k->start_s == 0) k->start_s = facts.start_s;
  how(k->mark);
  make_plain(k->mark);
  if (k->empty())
    for (auto it = st.marks.begin(); it != st.marks.end(); ++it)
      if (&it->second == k) {
        st.marks.erase(it);
        break;
      }
  st.number++;
  return st.write();
}

std::unique_ptr<RecordingMark> RecordingMarks::of_row(const RecordingRows& rows, size_t row) const {
  const RecordingMark* own = find(rows[row]);
  const int32_t group = rows.groups.copies_of[row];
  auto out = own != nullptr ? std::make_unique<RecordingMark>(*own) : nullptr;
  if (group < 0) return out;
  for (const uint32_t other : rows.groups.all[static_cast<size_t>(group)].rows) {
    const RecordingMark* m = other == row ? nullptr : find(rows[other]);
    if (m == nullptr) continue;
    if (out == nullptr) out = std::make_unique<RecordingMark>();
    out->favourite = out->favourite || m->favourite;
    out->finished = out->finished || m->finished;
    out->seen_s = std::max(out->seen_s, m->seen_s);
    if (out->note.empty()) out->note = m->note;
    change_tags(out->tags, m->tags);
  }
  if (out != nullptr) make_plain(*out);
  return out;
}

std::span<const RecordingMark* const> RecordingMarks::over(const RecordingRows& rows) const {
  State& st = *st_;
  if (st.marks.empty()) return {};
  if (st.laid_over != &rows || st.laid_list != rows.number || st.laid_number != st.number ||
      st.laid.size() != rows.size()) {
    st.laid.clear();
    st.shared.clear();
    st.laid.reserve(rows.size());
    for (size_t i = 0; i < rows.size(); i++) {
      if (rows.groups.copies_of[i] < 0) {
        st.laid.push_back(find(rows[i]));
        continue;
      }
      st.shared.push_back(of_row(rows, i));
      st.laid.push_back(st.shared.back().get());
    }
    st.laid_over = &rows;
    st.laid_list = rows.number;
    st.laid_number = st.number;
  }
  return st.laid;
}

uint64_t RecordingMarks::number() const { return st_->number; }
const std::string& RecordingMarks::trouble() const { return st_->trouble; }

void change_tags(std::vector<std::string>& tags, const std::vector<std::string>& words) {
  for (const std::string& word : words) {
    const bool off = word.size() > 1 && word[0] == '-';
    const std::string tag = off ? word.substr(1) : word;
    const std::string plain = plain_letters(tag);
    if (plain.empty() || tag == "-") continue;
    std::erase_if(tags, [&](const std::string& t) { return off && plain_letters(t) == plain; });
    const bool there = std::any_of(tags.begin(), tags.end(),
                                   [&](const std::string& t) { return plain_letters(t) == plain; });
    if (!off && !there) tags.push_back(tag);
  }
}

}  // namespace ge::replay
