// `vminfo` and `vmprofile` at a served match and in a window (vm_words.hpp says what each prints).
//
// ge:summary vminfo and vmprofile: the lines, the symbol file read
// ge:keywords vminfo vmprofile module-profile symbol-map
// ge:skill gen3 quakec
// ge:test tests/gen3_vm_words_test.cpp
#include "gen3/vm_words.hpp"

#include <cstdio>

#include "gen3/oob.hpp"
#include "quakec/qvm.hpp"

namespace ge::gen3 {

namespace gp = ge::quakec;

namespace {

std::string with_commas(uint64_t n) {
  std::string digits = std::to_string(n), out;
  for (size_t i = 0; i < digits.size(); ++i) {
    if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
    out += digits[i];
  }
  return out;
}

bool hex_word(std::string_view w, int32_t& out) {
  if (w.empty() || w.size() > 8) return false;
  uint32_t v = 0;
  for (const char c : w) {
    const int d = c >= '0' && c <= '9'   ? c - '0'
                  : c >= 'a' && c <= 'f' ? c - 'a' + 10
                  : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                         : -1;
    if (d < 0) return false;
    v = v * 16 + uint32_t(d);
  }
  out = static_cast<int32_t>(v);
  return true;
}

}  // namespace

std::map<int32_t, std::string> vm_symbols(std::string_view text) {
  std::map<int32_t, std::string> out;
  size_t at = 0;
  while (at < text.size()) {
    size_t stop = text.find('\n', at);
    if (stop == std::string_view::npos) stop = text.size();
    std::string_view line = text.substr(at, stop - at);
    at = stop + 1;
    std::vector<std::string_view> words;
    for (size_t i = 0; i < line.size();) {
      while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) ++i;
      const size_t from = i;
      while (i < line.size() && line[i] != ' ' && line[i] != '\t' && line[i] != '\r') ++i;
      if (i > from) words.push_back(line.substr(from, i - from));
    }
    int32_t address = 0;
    if (words.size() != 3 || words[0] != "0" || !hex_word(words[1], address)) continue;
    out.emplace(address, std::string(words[2]));
  }
  return out;
}

std::vector<std::string> vm_info(std::string_view name, const ModuleCore* m) {
  std::vector<std::string> out{"Game modules:"};
  if (m == nullptr) {
    out.push_back(std::string(name) + ": the server's own rules, built in");
    return out;
  }
  const gp::Qvm& vm = m->vm;
  out.push_back(std::string(name) + ": the mod's own, interpreted");
  out.push_back("    code:   " + with_commas(vm.code.size()) + " instructions");
  out.push_back("    data:   " + with_commas(vm.data_len + vm.lit_len) + " bytes, " +
                with_commas(vm.bss_len) + " more cleared");
  out.push_back("    memory: " + with_commas(vm.mem.size()) + " bytes");
  out.push_back("    run:    " + with_commas(vm.instructions) + " instructions so far");
  if (!vm.profile.empty()) out.push_back("    vmprofile is counting: type it again to see it.");
  return out;
}

std::vector<std::string> vm_profile(std::string_view name, ModuleCore* m, size_t most) {
  if (m == nullptr)
    return {
        "The server's own rules play, so there is no game module to profile. A mod's "
        "vm/qagame.qvm can be."};
  gp::Qvm& vm = m->vm;
  if (vm.profile.empty()) {
    gp::qvm_profile(vm, true);
    return {"Profiling " + std::string(name) +
            ": type vmprofile again to see where its time went."};
  }
  const std::vector<gp::QvmProfileRow> rows = gp::qvm_profile_rows(vm);
  gp::qvm_profile(vm, false);
  uint64_t total = 0;
  for (const gp::QvmProfileRow& r : rows) total += r.instructions;
  if (total == 0) return {"The module ran nothing while it was profiled."};
  std::map<int32_t, std::string> names;
  if (std::string text; m->host.read && m->host.read("vm/" + std::string(name) + ".map", text))
    names = vm_symbols(text);
  std::vector<std::string> out{std::string(name) + "'s time by function, " + with_commas(total) +
                               " instructions:"};
  const auto row = [&](double share, uint64_t n, const std::string& who) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%5.1f%% %14s  ", share, with_commas(n).c_str());
    out.push_back(buf + who);
  };
  uint64_t rest = 0;
  size_t rest_count = 0;
  for (size_t i = 0; i < rows.size(); ++i) {
    const gp::QvmProfileRow& r = rows[i];
    if (i >= most) {
      rest += r.instructions;
      ++rest_count;
      continue;
    }
    const auto named = names.find(r.fn);
    row(100.0 * double(r.instructions) / double(total), r.instructions,
        named != names.end() ? named->second : "function at " + std::to_string(r.fn));
  }
  if (rest_count > 0)
    row(100.0 * double(rest) / double(total), rest,
        std::to_string(rest_count) + " other functions");
  return out;
}

bool vm_line(const std::vector<std::string>& words, std::string_view name, ModuleCore* m,
             std::vector<std::string>& said) {
  if (words.empty()) return false;
  const bool info = same_word(words[0], "vminfo");
  if (!info && !same_word(words[0], "vmprofile")) return false;
  for (std::string& row : info ? vm_info(name, m) : vm_profile(name, m))
    said.push_back(std::move(row));
  return true;
}

std::vector<std::string> window_vm_info(const ModuleCore* cgame, const ModuleCore* ui) {
  std::vector<std::string> out{"Modules in this window:"};
  const auto one = [&](std::string_view name, const ModuleCore* m, std::string_view ours) {
    if (m == nullptr) {
      out.push_back(std::string(name) + ": " + std::string(ours) + ", built in");
      return;
    }
    std::vector<std::string> lines = vm_info(name, m);
    out.insert(out.end(), lines.begin() + 1, lines.end());  // without its heading
  };
  one("cgame", cgame, "our own HUD");
  one("ui", ui, "our own menus");
  out.push_back("qagame: runs on the server; vminfo typed on its console lists it.");
  return out;
}

std::vector<std::string> window_vm_profile(std::string_view which, ModuleCore* cgame,
                                           ModuleCore* ui, size_t most) {
  if (which.empty()) which = cgame != nullptr || ui == nullptr ? "cgame" : "ui";
  if (which == "cgame" || which == "ui") {
    ModuleCore* m = which == "cgame" ? cgame : ui;
    if (m != nullptr) return vm_profile(which, m, most);
    return {"Our own " + std::string(which == "cgame" ? "HUD" : "menus") +
            " play here, so there is no module to profile. A mod's vm/" + std::string(which) +
            ".qvm can be."};
  }
  return {
      "vmprofile [cgame|ui]: profiles the mod's client game or its menus. The game module is "
      "profiled on the server's console."};
}

}  // namespace ge::gen3
