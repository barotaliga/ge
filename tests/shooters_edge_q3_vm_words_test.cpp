// Quake III Arena's `vminfo` and `vmprofile` (q3/server/q3_vm_words.hpp): the symbol file's code
// lines read by instruction index, the module listed with its sizes or the server's own rules
// named, and the profile started by the first word and printed by the next, each function by its
// symbol's name, heaviest first, the rest summed past the row limit.
//
// ge:summary Tests of Quake III Arena's vminfo and vmprofile on a hosted module
// ge:keywords q3 vminfo vmprofile symbol-map module-profile test
// ge:skill progs shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "progs/qvm.hpp"
#include "progs/qvm_asm.hpp"
#include "shooters_edge/q3/server/q3_vm_words.hpp"

using namespace shooters_edge::server;
namespace gp = ge::progs;

namespace {

bool has(const std::vector<std::string>& lines, std::string_view part) {
  for (const std::string& l : lines)
    if (l.find(part) != std::string::npos) return true;
  return false;
}

int32_t ten_times(void*, gp::Qvm&, const int32_t* args) { return args[1] * 10; }

// The sample module (fib, a sum through a system call, a division) hosted with a reader that
// holds its symbol file.
Q3ModuleCore sample(const std::string& map_text) {
  Q3ModuleCore m;
  std::string error;
  CHECK(gp::load_qvm(gp::qvm_sample(), m.vm, error));
  m.vm.syscall = ten_times;
  m.host.read = [map_text](std::string_view path, std::string& bytes) {
    if (path != "vm/qagame.map") return false;
    bytes = map_text;
    return true;
  };
  return m;
}

}  // namespace

TEST(the_symbol_file_names_code_by_instruction) {
  const auto names =
      q3_vm_symbols("0 0 vmMain\r\n0   1a G_RunFrame\n1 10 level\n0 zz bad\n\n0 2\n");
  CHECK(names.size() == 2);
  CHECK(names.at(0) == "vmMain" && names.at(0x1a) == "G_RunFrame");
}

TEST(vminfo_lists_the_module_or_the_servers_own_rules) {
  const auto own = q3_vm_info("qagame", nullptr);
  CHECK(own.size() == 2 && has(own, "the server's own rules"));
  Q3ModuleCore m = sample("");
  CHECK(gp::qvm_call(m.vm, gp::kQvmSampleFib, 10) == 55);
  const auto info = q3_vm_info("qagame", &m);
  CHECK(has(info, "interpreted"));
  CHECK(has(info, std::to_string(m.vm.code.size()) + " instructions"));
  CHECK(has(info, " instructions so far"));
}

TEST(vmprofile_starts_then_prints_each_functions_share) {
  CHECK(has(q3_vm_profile("qagame", nullptr), "no game module"));
  Q3ModuleCore m = sample("0 0 vmMain\n");
  const auto started = q3_vm_profile("qagame", &m);
  CHECK(started.size() == 1 && has(started, "type vmprofile again"));
  CHECK(!m.vm.profile.empty());
  CHECK(gp::qvm_call(m.vm, gp::kQvmSampleFib, 12) == 144);
  CHECK(gp::qvm_call(m.vm, gp::kQvmSampleSum, 4) == 60);
  const auto shown = q3_vm_profile("qagame", &m);
  CHECK(m.vm.profile.empty());  // the second word stops it
  CHECK(shown.size() >= 3);
  CHECK(has(shown, "qagame's time by function"));
  CHECK(has(shown, "vmMain"));        // named by the symbol file
  CHECK(has(shown, "function at "));  // the others by their index
  // One row past the limit: the rest summed.
  CHECK(q3_vm_profile("qagame", &m).size() == 1);  // started again
  CHECK(gp::qvm_call(m.vm, gp::kQvmSampleFib, 6) == 8);
  CHECK(gp::qvm_call(m.vm, gp::kQvmSampleSum, 2) == 10);
  const auto cut = q3_vm_profile("qagame", &m, 1);
  CHECK(cut.size() == 3 && cut.back().find("other functions") != std::string::npos);
}

TEST(the_windows_vminfo_and_vmprofile_read_its_hosted_modules) {
  const auto ours = q3_window_vm_info(nullptr, nullptr);
  CHECK(has(ours, "cgame: our own HUD, built in") && has(ours, "ui: our own menus, built in"));
  CHECK(has(ours, "qagame: runs on the server"));
  CHECK(has(q3_window_vm_profile("", nullptr, nullptr), "no module to profile"));
  CHECK(has(q3_window_vm_profile("qagame", nullptr, nullptr), "vmprofile [cgame|ui]"));
  Q3ModuleCore ui = sample("");
  const auto info = q3_window_vm_info(nullptr, &ui);
  CHECK(has(info, "ui: the mod's own, interpreted") && !has(info, "Game modules:"));
  // None named: the menus, the only module hosted; the first word starts, the next prints.
  CHECK(has(q3_window_vm_profile("", nullptr, &ui), "Profiling ui"));
  CHECK(gp::qvm_call(ui.vm, gp::kQvmSampleFib, 10) == 55);
  CHECK(has(q3_window_vm_profile("ui", nullptr, &ui), "ui's time by function"));
}
