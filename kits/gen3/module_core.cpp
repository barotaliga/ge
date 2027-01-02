// What every hosted module shares (module_core.hpp): its settings, files, the
// words it was handed, the map's entity text, the date, memory and arithmetic.
//
// ge:summary The answers every hosted module's calls share, by subject
// ge:keywords module-core module-settings module-files entity-token tell-date shared-calls
// ge:skill gen3 quakec
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp

#include "gen3/module_core.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <utility>

#include "console/cvar.hpp"
#include "core/libm/libm.hpp"
#include "gen3/text.hpp"

namespace ge::gen3::hosted {

namespace con = ge::console;
namespace gp = ge::quakec;

namespace {

// A setting's record in the module: its handle, how often it changed, its value as a float, as a
// whole number, and as text.
struct SettingLayout {
  static constexpr int32_t kHandle = 0, kChanges = 4, kFloat = 8, kWhole = 12, kText = 16,
                           kTextSize = 256, kSize = 272;
};

con::Cvars& cvars_of(ModuleCore& m) { return *m.host.cvars; }

void write_setting(ModuleCore& m, int32_t addr, int32_t handle) {
  Setting& s = m.settings[static_cast<size_t>(handle)];
  s.seen = setting_value(m, s.name);
  uint8_t* p = gp::qvm_ptr(m.vm, addr, SettingLayout::kSize, "a setting's record");
  if (p == nullptr) return;
  put<int32_t>(p + SettingLayout::kHandle, handle);
  put<int32_t>(p + SettingLayout::kChanges, s.changes);
  put<float>(p + SettingLayout::kFloat, static_cast<float>(std::strtod(s.seen.c_str(), nullptr)));
  put<int32_t>(p + SettingLayout::kWhole, std::atoi(s.seen.c_str()));
  std::memset(p + SettingLayout::kText, 0, SettingLayout::kTextSize);
  std::copy_n(s.seen.data(), std::min<size_t>(s.seen.size(), SettingLayout::kTextSize - 1),
              p + SettingLayout::kText);
}

bool safe_path(std::string_view path) {
  return !path.empty() && path.front() != '/' && path.front() != '\\' &&
         path.find("..") == std::string_view::npos && path.find(':') == std::string_view::npos;
}

OpenFile* file_of(ModuleCore& m, int32_t handle) {
  if (handle < 1 || handle > static_cast<int32_t>(m.files.size())) return nullptr;
  OpenFile& f = m.files[static_cast<size_t>(handle) - 1];
  return f.used ? &f : nullptr;
}

float arg(const int32_t* a, int i) { return as_float(a[i]); }

}  // namespace

sh::Vec3f vec_at(gp::Qvm& vm, int32_t addr) {
  float v[3] = {};
  if (addr != 0)
    if (const uint8_t* p = gp::qvm_ptr(vm, addr, sizeof v, "a vector")) std::memcpy(v, p, sizeof v);
  return {v[0], v[1], v[2]};
}

void put_vec(uint8_t* p, sh::Vec3f v) {
  const float f[3] = {v.x, v.y, v.z};
  std::memcpy(p, f, sizeof f);
}

std::string text_at(gp::Qvm& vm, int32_t addr) {
  return std::string(gp::qvm_string(vm, addr, "a text"));
}

int32_t hand_text(ModuleCore& m, int32_t to, int32_t size, std::string_view what) {
  gp::qvm_put_string(m.vm, to, size, what, "a text");
  return 0;
}

float as_float(int32_t bits) { return gp::qvm_float(bits); }

// SETTINGS.

std::string setting_value(ModuleCore& m, std::string_view name) {
  const con::Cvars& cvars = cvars_of(m);
  if (const con::Cvar* c = cvars.find(name); c != nullptr) return c->value;
  // A setting of ours the game spells with values or units of its own: read in the game's.
  const con::Synonym* s = cvars.synonym(name);
  return s != nullptr ? cvars.synonym_value(*s) : std::string();
}

bool has_setting(ModuleCore& m, std::string_view name) {
  return cvars_of(m).find(name) != nullptr || cvars_of(m).synonym(name) != nullptr;
}

void make_setting(ModuleCore& m, std::string_view name, std::string_view fallback, int32_t flags) {
  con::Cvars& cvars = cvars_of(m);
  if (!has_setting(m, name)) cvars.set(name, fallback, con::Source::code, true);
  if ((flags & kModuleUserInfo) == 0) return;
  // A setting of our own has its own say on what servers are told.
  con::Cvar* c = cvars.find(name);
  if (c != nullptr && (c->flags & con::kCreated) != 0) c->flags |= con::kUserInfo;
}

int32_t register_setting(ModuleCore& m, int32_t record, std::string name,
                         const std::string& fallback, int32_t flags) {
  make_setting(m, name, fallback, flags);
  int32_t handle = 0;
  while (handle < static_cast<int32_t>(m.settings.size()) &&
         !ge::gen3::same_text(m.settings[static_cast<size_t>(handle)].name, name))
    ++handle;
  if (handle == static_cast<int32_t>(m.settings.size()))
    m.settings.push_back(Setting{std::move(name), {}, 1});
  if (record != 0) write_setting(m, record, handle);
  return 0;
}

int32_t refresh_setting(ModuleCore& m, int32_t record) {
  const uint8_t* p = gp::qvm_ptr(m.vm, record, 8, "a setting's record");
  if (p == nullptr) return 0;
  const int32_t handle = take<int32_t>(p);
  if (handle < 0 || handle >= static_cast<int32_t>(m.settings.size())) return 0;
  Setting& s = m.settings[static_cast<size_t>(handle)];
  if (setting_value(m, s.name) == s.seen) return 0;
  ++s.changes;
  write_setting(m, record, handle);
  return 0;
}

void set_setting(ModuleCore& m, std::string_view name, std::string_view value) {
  cvars_of(m).set(name, value, con::Source::code, true);
}

// FILES.

int32_t open_file(ModuleCore& m, std::string_view path, int32_t handle_at, int32_t mode) {
  const auto give = [&](int32_t handle) {
    if (handle_at != 0) gp::qvm_set_word(m.vm, handle_at, handle);
  };
  give(0);
  if (!safe_path(path)) return -1;
  OpenFile f;
  f.used = true;
  if (mode == 0) {  // read
    if (!m.host.read || !m.host.read(path, f.data)) return -1;
  } else {  // write, append, append and sync
    if (m.host.folder.empty()) return -1;
    f.writes = true;
    f.keep_syncing = mode == 3;
    f.path = std::filesystem::path(m.host.folder) / std::string(path);
    std::error_code ec;
    std::filesystem::create_directories(f.path.parent_path(), ec);
    std::ofstream out(
        f.path, mode == 1 ? std::ios::binary | std::ios::trunc : std::ios::binary | std::ios::app);
    if (!out) return -1;
  }
  size_t slot = 0;
  while (slot < m.files.size() && m.files[slot].used) ++slot;
  if (slot == m.files.size()) m.files.emplace_back();
  const auto length = static_cast<int32_t>(f.data.size());
  m.files[slot] = std::move(f);
  give(static_cast<int32_t>(slot) + 1);
  return mode == 0 ? length : 0;
}

int32_t list_files(ModuleCore& m, std::string_view dir, std::string_view ext, int32_t to,
                   int32_t size) {
  if (!m.host.list || size <= 0) return 0;
  std::string packed;
  int32_t count = 0;
  for (const std::string& name : m.host.list(dir, ext)) {
    if (packed.size() + name.size() + 1 >= static_cast<size_t>(size)) break;
    packed += name;
    packed += '\0';
    ++count;
  }
  if (packed.empty()) return 0;
  uint8_t* p = gp::qvm_ptr(m.vm, to, static_cast<uint32_t>(packed.size()), "a folder's list");
  if (p == nullptr) return 0;
  std::copy_n(packed.data(), packed.size(), p);
  return count;
}

int32_t read_file(ModuleCore& m, int32_t to, int32_t length, int32_t handle) {
  OpenFile* f = file_of(m, handle);
  if (f == nullptr || f->writes || length <= 0) return 0;
  const size_t n = std::min<size_t>(static_cast<size_t>(length), f->data.size() - f->at);
  if (uint8_t* p = gp::qvm_ptr(m.vm, to, static_cast<uint32_t>(n), "a file's bytes")) {
    std::copy_n(f->data.data() + f->at, n, p);
    f->at += n;
  }
  return static_cast<int32_t>(n);
}

int32_t write_file(ModuleCore& m, int32_t from, int32_t length, int32_t handle) {
  OpenFile* f = file_of(m, handle);
  if (f == nullptr || !f->writes || length <= 0) return 0;
  const uint8_t* p = gp::qvm_ptr(m.vm, from, static_cast<uint32_t>(length), "a file's bytes");
  if (p == nullptr) return 0;
  std::ofstream out(f->path, std::ios::binary | std::ios::app);
  out.write(reinterpret_cast<const char*>(p), length);
  if (f->keep_syncing) out.flush();
  return length;
}

int32_t seek_file(ModuleCore& m, int32_t handle, int32_t offset, int32_t from) {
  OpenFile* f = file_of(m, handle);
  if (f == nullptr || f->writes) return -1;
  // From where it is, from the end, from the start.
  const int64_t base = from == 0   ? static_cast<int64_t>(f->at)
                       : from == 1 ? static_cast<int64_t>(f->data.size())
                                   : 0;
  const int64_t to = base + offset;
  if (to < 0 || to > static_cast<int64_t>(f->data.size())) return -1;
  f->at = static_cast<size_t>(to);
  return 0;
}

void close_file(ModuleCore& m, int32_t handle) {
  if (OpenFile* f = file_of(m, handle)) *f = OpenFile{};
}

// WORDS.

std::string word(const ModuleCore& m, int32_t i) {
  return i >= 0 && i < static_cast<int32_t>(m.words.size()) ? m.words[static_cast<size_t>(i)]
                                                            : std::string();
}

std::string words_after_first(const ModuleCore& m) {
  std::string out;
  for (size_t i = 1; i < m.words.size(); ++i) {
    if (i > 1) out += ' ';
    out += m.words[i];
  }
  return out;
}

// THE MAP'S ENTITY TEXT, a token at a time: blanks and comments passed over, a quoted run one
// token.
namespace {

// The token record's kinds and number subkinds, as a module reads them.
constexpr int32_t kTokenText = 1, kTokenLetter = 2, kTokenNumber = 3, kTokenName = 4,
                  kTokenMark = 5;
constexpr int32_t kNumberDecimal = 0x0008, kNumberFloat = 0x0800, kNumberWhole = 0x1000;
constexpr int32_t kTokenChars = 1024;
constexpr int32_t kTokenRecord = 16 + kTokenChars;

ge::gen3::ScriptReader* source_of(ModuleCore& m, int32_t handle) {
  if (handle < 1 || static_cast<size_t>(handle) > m.sources.size()) return nullptr;
  return m.sources[static_cast<size_t>(handle) - 1].get();
}

}  // namespace

int32_t add_global_define(ModuleCore& m, std::string_view line) {
  ge::gen3::ScriptReader check([](const std::string&, std::string&) { return false; });
  if (!check.define(line)) return 0;
  m.global_defines.emplace_back(line);
  return 1;
}

int32_t load_source(ModuleCore& m, const std::string& path) {
  auto reader =
      std::make_shared<ge::gen3::ScriptReader>([&m](const std::string& p, std::string& text) {
        return m.host.read && m.host.read(p, text);
      });
  for (const std::string& d : m.global_defines) reader->define(d);
  if (!reader->start(path)) return 0;
  for (size_t i = 0; i < m.sources.size(); i++)
    if (!m.sources[i]) {
      m.sources[i] = std::move(reader);
      return static_cast<int32_t>(i) + 1;
    }
  m.sources.push_back(std::move(reader));
  return static_cast<int32_t>(m.sources.size());
}

int32_t free_source(ModuleCore& m, int32_t handle) {
  if (source_of(m, handle) == nullptr) return 0;
  m.sources[static_cast<size_t>(handle) - 1].reset();
  return 1;
}

int32_t read_source_token(ModuleCore& m, int32_t handle, int32_t record) {
  uint8_t* p = gp::qvm_ptr(m.vm, record, static_cast<uint32_t>(kTokenRecord), "a script token");
  if (p == nullptr) return 0;
  std::memset(p, 0, kTokenRecord);
  ge::gen3::ScriptReader* r = source_of(m, handle);
  ge::gen3::ScriptToken t;
  if (r == nullptr || !r->next(t)) return 0;
  int32_t kind = kTokenMark, sub = 0, whole = 0;
  float value = 0;
  switch (t.kind) {
    case ge::gen3::ScriptKind::text:
      kind = kTokenText;
      break;
    case ge::gen3::ScriptKind::letter:
      kind = kTokenLetter;
      break;
    case ge::gen3::ScriptKind::name:
      kind = kTokenName;
      break;
    case ge::gen3::ScriptKind::mark:
      kind = kTokenMark;
      break;
    case ge::gen3::ScriptKind::number:
      kind = kTokenNumber;
      sub = kNumberDecimal | (t.fraction ? kNumberFloat : kNumberWhole);
      whole = static_cast<int32_t>(t.whole);
      value = static_cast<float>(t.value);
      break;
  }
  put<int32_t>(p, kind);
  put<int32_t>(p + 4, sub);
  put<int32_t>(p + 8, whole);
  put<float>(p + 12, value);
  const size_t n = std::min(t.text.size(), static_cast<size_t>(kTokenChars - 1));
  std::copy_n(t.text.data(), n, p + 16);  // the record was zeroed: its end is a zero
  return 1;
}

int32_t source_file_and_line(ModuleCore& m, int32_t handle, int32_t name_to, int32_t line_at) {
  ge::gen3::ScriptReader* r = source_of(m, handle);
  if (r == nullptr) return 0;
  hand_text(m, name_to, 128, r->file());
  if (uint8_t* p = gp::qvm_ptr(m.vm, line_at, 4, "a script line")) put<int32_t>(p, r->line());
  return 1;
}

bool next_token(ModuleCore& m, std::string& token) {
  token.clear();
  const std::string& t = m.entities;
  size_t& at = m.entity_at;
  for (;;) {
    while (at < t.size() && static_cast<unsigned char>(t[at]) <= ' ') ++at;
    if (at >= t.size()) return false;
    if (t.compare(at, 2, "//") == 0) {
      at = std::min(t.find('\n', at), t.size());
      continue;
    }
    if (t.compare(at, 2, "/*") == 0) {
      const size_t shut = t.find("*/", at + 2);
      at = shut == std::string::npos ? t.size() : shut + 2;
      continue;
    }
    break;
  }
  if (t[at] == '"') {
    const size_t shut = std::min(t.find('"', at + 1), t.size());
    token.assign(t, at + 1, shut - at - 1);
    at = std::min(shut + 1, t.size());
  } else {
    const size_t from = at;
    while (at < t.size() && static_cast<unsigned char>(t[at]) > ' ') ++at;
    token.assign(t, from, at - from);
  }
  return true;
}

// THE CLOCK: the host's date, broken into the module's record (seconds, minutes, hours, the
// day of the month, the month from 0, the years since 1900, the weekday from Sunday, the day of
// the year, daylight saving 0).
int32_t tell_date(ModuleCore& m, int32_t record) {
  const int64_t secs = m.host.date_seconds;
  int64_t days = secs / 86400;
  const int64_t rest = secs % 86400;
  const int32_t weekday = static_cast<int32_t>((days + 4) % 7);  // 1970-01-01 was a Thursday
  int32_t year = 1970;
  const auto leap = [](int32_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; };
  while (days >= (leap(year) ? 366 : 365)) days -= leap(year++) ? 366 : 365;
  const int32_t yday = static_cast<int32_t>(days);
  static constexpr int32_t kMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int32_t month = 0;
  for (;;) {
    const int32_t length = kMonth[month] + (month == 1 && leap(year) ? 1 : 0);
    if (days < length) break;
    days -= length;
    ++month;
  }
  const int32_t fields[9] = {static_cast<int32_t>(rest % 60),
                             static_cast<int32_t>(rest / 60 % 60),
                             static_cast<int32_t>(rest / 3600),
                             static_cast<int32_t>(days) + 1,
                             month,
                             year - 1900,
                             weekday,
                             yday,
                             0};
  if (record != 0)
    if (uint8_t* p = gp::qvm_ptr(m.vm, record, sizeof fields, "a date"))
      std::memcpy(p, fields, sizeof fields);
  return m.host.date_seconds;
}

// MEMORY AND ARITHMETIC.

int32_t fill_bytes(ModuleCore& m, const int32_t* a) {
  const auto n = static_cast<uint32_t>(a[3]);
  if (uint8_t* p = gp::qvm_ptr(m.vm, a[1], n, "bytes to fill")) std::memset(p, a[2], n);
  return a[1];
}

int32_t copy_bytes(ModuleCore& m, const int32_t* a) {  // the two may overlap
  const auto n = static_cast<uint32_t>(a[3]);
  const uint8_t* from = gp::qvm_ptr(m.vm, a[2], n, "bytes to copy");
  if (uint8_t* to = gp::qvm_ptr(m.vm, a[1], n, "bytes to copy into"); to && from)
    std::memmove(to, from, n);
  return a[1];
}

int32_t copy_text(ModuleCore& m, const int32_t* a) {  // zeros past the text's end
  const auto n = static_cast<uint32_t>(a[3]);
  if (uint8_t* to = gp::qvm_ptr(m.vm, a[1], n, "a text to copy into")) {
    const std::string from = text_at(m.vm, a[2]);
    std::memset(to, 0, n);
    std::copy_n(from.data(), std::min<size_t>(from.size(), n), to);
  }
  return a[1];
}

int32_t sine(ModuleCore&, const int32_t* a) {
  return gp::qvm_bits(static_cast<float>(ge::core::libm::sin(arg(a, 1))));
}
int32_t cosine(ModuleCore&, const int32_t* a) {
  return gp::qvm_bits(static_cast<float>(ge::core::libm::cos(arg(a, 1))));
}
int32_t arc_tangent2(ModuleCore&, const int32_t* a) {
  return gp::qvm_bits(static_cast<float>(ge::core::libm::atan2(arg(a, 1), arg(a, 2))));
}
int32_t arc_cosine(ModuleCore&, const int32_t* a) {
  return gp::qvm_bits(static_cast<float>(ge::core::libm::acos(std::clamp(arg(a, 1), -1.0f, 1.0f))));
}
int32_t square_root(ModuleCore&, const int32_t* a) { return gp::qvm_bits(std::sqrt(arg(a, 1))); }
int32_t round_down(ModuleCore&, const int32_t* a) { return gp::qvm_bits(std::floor(arg(a, 1))); }
int32_t round_up(ModuleCore&, const int32_t* a) { return gp::qvm_bits(std::ceil(arg(a, 1))); }

}  // namespace ge::gen3::hosted
