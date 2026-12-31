// The compiled module's system calls for its bots, files and strings (qvm_server.hpp): the
// module's own bots, the files it opens, reads, writes and lists, and the bounded string and
// time calls.
//
// ge:summary The compiled module's calls: its bots, its files and the string and time calls
// ge:keywords qvm syscall add-bot fs-open fs-filelist strlcpy strftime
// ge:skill quakec shooter
// ge:test tests/shooters_edge_qvm_server_test.cpp
#include "shooters_edge/games/q1/server/qvm_calls_internal.hpp"

namespace shooters_edge::server {

using namespace detail::qvm_calls;

namespace detail::qvm_calls {

// ---- the module's own bots ----

int bot_slot(QvmServer& s, int32_t n, const char* what) {
  const int slot = client_slot(s, n);
  if (slot < 0 || !s.clients[slot].own_bot) {
    qvm_print(s, std::string(what) + ": not a bot");
    return -1;
  }
  return slot;
}

int32_t add_bot(QvmServer& s, int32_t name_at, int32_t bottom, int32_t top, int32_t skin_at) {
  const std::string name = text(s, name_at, "add_bot");
  const std::string skin = text(s, skin_at, "add_bot");
  if (!vm_of(s).fault.empty()) return 0;
  sim::qvm_flush(s.q);
  const Kept k = keep(s);
  const int slot = qvm_add_bot(s, name, bottom, top, skin);
  restore(s, k);
  sim::qvm_refresh(s.q);
  return slot < 0 ? 0 : slot + 1;
}

void remove_bot(QvmServer& s, int32_t n) {
  const int slot = bot_slot(s, n, "remove_bot");
  if (slot < 0) return;
  sim::qvm_flush(s.q);
  const Kept k = keep(s);
  qvm_remove_bot(s, slot);
  restore(s, k);
  sim::qvm_refresh(s.q);
}

void set_bot_userinfo(QvmServer& s, int32_t n, int32_t key_at, int32_t value_at) {
  const std::string key = text(s, key_at, "set_bot_userinfo");
  const std::string value = text(s, value_at, "set_bot_userinfo");
  if (!vm_of(s).fault.empty()) return;
  if (key.find("&c") != std::string::npos || key.find("&r") != std::string::npos ||
      value.find("&c") != std::string::npos || value.find("&r") != std::string::npos)
    return;
  const int slot = bot_slot(s, n, "set_bot_userinfo");
  if (slot >= 0) qvm_set_bot_info(s, slot, key.substr(0, 64), value.substr(0, 64));
}

// The bot's command for its next bot frame; a forced view (`fixangle`) turns the command to the
// entity's angles (the pitch times -3) and clears.
void set_bot_cmd(QvmServer& s, const int32_t* a) {
  const int slot = bot_slot(s, a[1], "set_bot_cmd");
  if (slot < 0) return;
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(std::clamp(a[2], 0, 255));
  cmd.angles = {fa(a, 3), fa(a, 4), fa(a, 5)};
  cmd.forward = static_cast<int16_t>(a[6]);
  cmd.side = static_cast<int16_t>(a[7]);
  cmd.up = static_cast<int16_t>(a[8]);
  cmd.buttons = static_cast<uint8_t>(a[9]);
  cmd.impulse = static_cast<uint8_t>(a[10]);
  const int e = slot + 1;
  if (sim::field_f(s.q, e, F.fixangle) != 0) {
    const sh::Vec3f ang = sim::field_v(s.q, e, F.angles);
    cmd.angles = {ang.x * -3.0f, ang.y, ang.z};
    sim::set_field_f(s.q, e, F.fixangle, 0);
  }
  qvm_set_bot_cmd(s, slot, cmd);
}

// ---- files ----

bool refused_name(const std::string& n) {
  return n.empty() || n[0] == '/' || n[0] == '\\' || (n.size() > 1 && n[1] == ':') ||
         n.find("..") != std::string::npos;
}

void close_file(QvmFile& f) {
  if (f.open && f.write && !f.path.empty()) {
    if (std::FILE* fp = std::fopen(f.path.c_str(), "ab")) {
      std::fwrite(f.bytes.data(), 1, f.bytes.size(), fp);
      std::fclose(fp);
    }
  }
  f = QvmFile{};
}

int32_t fs_open(QvmServer& s, int32_t name_at, int32_t handle_at, int32_t mode) {
  uint8_t* h = pg::qvm_ptr(vm_of(s), handle_at, 4, "fs_open");
  if (h == nullptr) return 0;
  std::memset(h, 0, 4);
  const std::string name = text(s, name_at, "fs_open");
  if (!vm_of(s).fault.empty() || refused_name(name) || mode < 0 || mode > 5) return -1;
  int slot = -1;
  for (int i = 0; i < kQvmMaxFiles && slot < 0; i++)
    if (!s.files[i].open) slot = i;
  if (slot < 0) return -1;
  QvmFile& f = s.files[slot];
  int32_t result = 0;
  if (mode <= 1) {
    if (s.opt.read_file == nullptr || !s.opt.read_file(s.opt.files_ctx, name, f.bytes)) return -1;
    result = static_cast<int32_t>(f.bytes.size());
  } else {
    if (s.opt.write_dir.empty()) return -1;
    const std::filesystem::path p = std::filesystem::path(s.opt.write_dir) / name;
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    const bool append = mode >= 4;
    if (!append) {
      std::FILE* fp = std::fopen(p.string().c_str(), "wb");
      if (fp == nullptr) return -1;
      std::fclose(fp);
    } else {
      result = static_cast<int32_t>(
          std::filesystem::exists(p, ec) ? std::filesystem::file_size(p, ec) : 0);
    }
    f.write = true;
    f.path = p.string();
  }
  f.open = true;
  const int32_t handle = slot + 1;
  std::memcpy(h, &handle, 4);
  return result;
}

QvmFile* file_of(QvmServer& s, int32_t handle) {
  if (handle < 1 || handle > kQvmMaxFiles || !s.files[handle - 1].open) return nullptr;
  return &s.files[handle - 1];
}

int32_t fs_read(QvmServer& s, int32_t buf, int32_t count, int32_t handle) {
  if (count < 0) return fail(s, "fs_read: a negative count");
  uint8_t* p = pg::qvm_ptr(vm_of(s), buf, static_cast<uint32_t>(count), "fs_read");
  QvmFile* f = file_of(s, handle);
  if (p == nullptr || f == nullptr || f->write) return 0;
  const size_t n = std::min(static_cast<size_t>(count), f->bytes.size() - f->pos);
  std::memcpy(p, f->bytes.data() + f->pos, n);
  f->pos += n;
  return static_cast<int32_t>(n);
}

int32_t fs_write(QvmServer& s, int32_t buf, int32_t count, int32_t handle) {
  if (count < 0) return fail(s, "fs_write: a negative count");
  const uint8_t* p = pg::qvm_ptr(vm_of(s), buf, static_cast<uint32_t>(count), "fs_write");
  QvmFile* f = file_of(s, handle);
  if (p == nullptr || f == nullptr || !f->write) return 0;
  f->bytes.insert(f->bytes.end(), p, p + count);
  return count;
}

int32_t fs_seek(QvmServer& s, int32_t handle, int32_t offset, int32_t origin) {
  QvmFile* f = file_of(s, handle);
  if (f == nullptr || f->write) return 0;
  const auto size = static_cast<int64_t>(f->bytes.size());
  int64_t to = origin == 0   ? static_cast<int64_t>(f->pos) + offset
               : origin == 1 ? size + offset
               : origin == 2 ? offset
                             : -1;
  if (to < 0) return 0;
  f->pos = static_cast<size_t>(std::min(to, size));
  return 0;
}

bool ends_with_ci(const std::string& s, const std::string& tail) {
  if (s.size() < tail.size()) return false;
  for (size_t i = 0; i < tail.size(); i++) {
    const char a = s[s.size() - tail.size() + i], b = tail[i];
    if ((a | 0x20) != (b | 0x20)) return false;
  }
  return true;
}

int32_t fs_filelist(QvmServer& s, int32_t path_at, int32_t pattern_at, int32_t buf, int32_t size,
                    int32_t flags) {
  const std::string path = text(s, path_at, "fs_filelist");
  const std::string pattern = text(s, pattern_at, "fs_filelist");
  if (!vm_of(s).fault.empty()) return 0;
  if (size < 0) return fail(s, "fs_filelist: a negative size");
  uint8_t* out = pg::qvm_ptr(vm_of(s), buf, static_cast<uint32_t>(size), "fs_filelist");
  if (out == nullptr) return 0;
  if (path.find("..") != std::string::npos || path.find("::") != std::string::npos) return 0;
  std::string ext;  // "\.bsp$" → ".bsp"; ".*" → everything
  if (pattern != ".*") {
    if (pattern.size() < 4 || pattern.compare(0, 2, "\\.") != 0 || pattern.back() != '$') {
      qvm_print(s, "fs_filelist: the pattern " + pattern +
                       " is not one this server lists (.* or \\.<ext>$)");
      return 0;
    }
    ext = "." + pattern.substr(2, pattern.size() - 3);
  }
  std::vector<std::string> names;
  const size_t dirs =
      (flags & 1) != 0 ? std::min<size_t>(1, s.opt.list_dirs.size()) : s.opt.list_dirs.size();
  for (size_t d = 0; d < dirs && names.size() < 4096; d++) {
    std::error_code ec;
    const std::filesystem::path base = std::filesystem::path(s.opt.list_dirs[d]) / path;
    for (const auto& it : std::filesystem::directory_iterator(base, ec)) {
      std::string n = it.path().filename().string();
      if (!ext.empty() && !ends_with_ci(n, ext)) continue;
      if ((flags & 4) == 0) {
        const size_t dot = n.rfind('.');
        if (dot != std::string::npos && dot > 0) n.erase(dot);
      }
      if ((flags & 2) != 0) n.insert(0, s.opt.list_dirs[d] + "/");
      names.push_back(n);
      if (names.size() >= 4096) break;
    }
  }
  std::sort(names.begin(), names.end());
  int32_t count = 0;
  size_t at = 0;
  for (size_t i = 0; i < names.size(); i++) {
    const std::string& n = names[i];
    if (n.empty() || (i > 0 && n == names[i - 1])) continue;
    if (at + n.size() + 1 > static_cast<size_t>(size)) break;
    std::memcpy(out + at, n.c_str(), n.size() + 1);
    at += n.size() + 1;
    count++;
  }
  return count;
}

// ---- the C library ----

// The length of the text at `addr` but at most `cap`, the bytes checked; -1 after a fault.
int64_t bounded_len(QvmServer& s, int32_t addr, int64_t cap, const char* what) {
  const auto a = static_cast<uint32_t>(addr);
  const auto mem = static_cast<int64_t>(vm_of(s).mem.size());
  if (a >= vm_of(s).mem.size()) {
    fail(s, std::string(what) + ": address " + std::to_string(addr) + " is outside the memory");
    return -1;
  }
  const int64_t room = std::min(cap, mem - a);
  const void* z = std::memchr(vm_of(s).mem.data() + a, 0, static_cast<size_t>(room));
  if (z == nullptr) {
    if (room < cap) {
      fail(s, std::string(what) + ": the text runs off the module's memory");
      return -1;
    }
    return cap;
  }
  return static_cast<const uint8_t*>(z) - (vm_of(s).mem.data() + a);
}

int32_t strlcpy_(QvmServer& s, int32_t dst, int32_t src, int32_t size) {
  const std::string t = text(s, src, "strlcpy");
  if (!vm_of(s).fault.empty()) return 0;
  if (size > 0) put(s, dst, size, t, "strlcpy");
  return static_cast<int32_t>(t.size());
}

int32_t strlcat_(QvmServer& s, int32_t dst, int32_t src, int32_t size) {
  const std::string t = text(s, src, "strlcat");
  if (!vm_of(s).fault.empty() || size < 0) return 0;
  uint8_t* d = pg::qvm_ptr(vm_of(s), dst, static_cast<uint32_t>(size), "strlcat");
  if (d == nullptr) return 0;
  const size_t have = strnlen(reinterpret_cast<const char*>(d), static_cast<size_t>(size));
  if (have == static_cast<size_t>(size)) return static_cast<int32_t>(have + t.size());
  const size_t room = static_cast<size_t>(size) - have - 1;
  const size_t n = std::min(room, t.size());
  std::memcpy(d + have, t.data(), n);
  d[have + n] = 0;
  return static_cast<int32_t>(have + t.size());
}

int32_t compare(QvmServer& s, int32_t a_at, int32_t b_at, int64_t n, bool fold, const char* what) {
  const int64_t la = bounded_len(s, a_at, n, what), lb = bounded_len(s, b_at, n, what);
  if (la < 0 || lb < 0) return 0;
  const uint8_t* a = vm_of(s).mem.data() + static_cast<uint32_t>(a_at);
  const uint8_t* b = vm_of(s).mem.data() + static_cast<uint32_t>(b_at);
  for (int64_t i = 0; i < n; i++) {
    int x = i < la ? a[i] : 0, y = i < lb ? b[i] : 0;
    if (fold) {
      if (x >= 'A' && x <= 'Z') x += 32;
      if (y >= 'A' && y <= 'Z') y += 32;
    }
    if (x != y) return x < y ? -1 : 1;
    if (x == 0) return 0;
  }
  return 0;
}

int day_of_year(const DateTime& d) {
  static constexpr int kBefore[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  const bool leap = (d.year % 4 == 0 && d.year % 100 != 0) || d.year % 400 == 0;
  const int m = d.month >= 1 && d.month <= 12 ? d.month - 1 : 0;
  return kBefore[m] + d.day + (leap && m >= 2 ? 1 : 0);
}

int32_t strftime_(QvmServer& s, int32_t buf, int32_t size, int32_t format_at, int32_t offset) {
  const std::string format = text(s, format_at, "strftime");
  if (!vm_of(s).fault.empty()) return 0;
  if (size <= 0) return 0;
  const DateTime d = s.opt.clock(s.opt.clock_ctx, s.sv.time + offset);
  const std::string full = date_text(d);  // "Mon Jan 02, 15:04:05 2006"
  static constexpr const char* kDays[7] = {"Sunday",   "Monday", "Tuesday", "Wednesday",
                                           "Thursday", "Friday", "Saturday"};
  static constexpr const char* kMonths[12] = {"January",   "February", "March",    "April",
                                              "May",       "June",     "July",     "August",
                                              "September", "October",  "November", "December"};
  const std::string wday = full.substr(0, 3);
  int weekday = 0;
  for (int i = 0; i < 7; i++)
    if (std::string_view(kDays[i]).substr(0, 3) == wday) weekday = i;
  const int month = d.month >= 1 && d.month <= 12 ? d.month - 1 : 0;
  auto two = [](int v) {
    char b[8];
    std::snprintf(b, sizeof b, "%02d", v);
    return std::string(b);
  };
  std::string out;
  for (size_t i = 0; i < format.size(); i++) {
    if (format[i] != '%' || i + 1 >= format.size()) {
      out += format[i];
      continue;
    }
    const char c = format[++i];
    switch (c) {
      case 'Y':
        out += std::to_string(d.year);
        break;
      case 'y':
        out += two(d.year % 100);
        break;
      case 'm':
        out += two(d.month);
        break;
      case 'd':
        out += two(d.day);
        break;
      case 'e':
        out += (d.day < 10 ? " " : "") + std::to_string(d.day);
        break;
      case 'H':
        out += two(d.hour);
        break;
      case 'I':
        out += two(d.hour % 12 == 0 ? 12 : d.hour % 12);
        break;
      case 'p':
        out += d.hour < 12 ? "AM" : "PM";
        break;
      case 'M':
        out += two(d.minute);
        break;
      case 'S':
        out += two(d.second);
        break;
      case 'a':
        out += std::string(kDays[weekday]).substr(0, 3);
        break;
      case 'A':
        out += kDays[weekday];
        break;
      case 'b':
        out += std::string(kMonths[month]).substr(0, 3);
        break;
      case 'B':
        out += kMonths[month];
        break;
      case 'j': {
        char b[8];
        std::snprintf(b, sizeof b, "%03d", day_of_year(d));
        out += b;
        break;
      }
      case 'Z':
        out += "UTC";
        break;
      case '%':
        out += '%';
        break;
      default:
        out += '%';
        out += c;
        break;
    }
  }
  if (out.size() + 1 > static_cast<size_t>(size)) {
    put(s, buf, size, "", "strftime");
    return 0;
  }
  put(s, buf, size, out, "strftime");
  return static_cast<int32_t>(out.size());
}

}  // namespace detail::qvm_calls

}  // namespace shooters_edge::server
