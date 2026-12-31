// THE WEAPONS' AND ITEMS' RECORDER (porting/parity/q3-arms/README.md): puts every case of
// games/shooters_edge/games/q3/defs/q3_arms_cases to the reference's own code, compiled by the
// reference's module compiler (build.sh, harness.c) and run on our module VM, and writes
// tests/golden/classic_q3_arms.txt. The module's sines, cosines, square roots, floors and
// ceilings are the host's, as the game's host gives a module its own. It then answers the same
// cases with our steps and names every line that differs.
//
//   q3_arms_recorder <harness.qvm> <golden.txt> [--check]
//
// --check writes nothing and exits 1 on a difference.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "quakec/qvm.hpp"
#include "shooters_edge/games/q3/defs/q3_arms_cases.hpp"

namespace {

namespace gc = ge::classic;
namespace gp = ge::quakec;

// The module's io record (harness.c's io_t), by offset.
constexpr int kIoInI = 0, kIoInF = 128, kIoOutI = 256, kIoOutF = 384, kIoSize = 640;

struct Host {
  gp::Qvm vm;
  int32_t ps_addr = 0, io_addr = 0;
  std::string printed;
};

int32_t syscall(void* user, gp::Qvm& vm, const int32_t* a) {
  auto& h = *static_cast<Host*>(user);
  const auto f = [](int32_t bits) { return gp::qvm_float(bits); };
  switch (a[0]) {
    case 3:  // print
    case 4:  // error
      h.printed += std::string(gp::qvm_string(vm, a[1], "a message"));
      if (a[0] == 4) gp::qvm_raise(vm, "the module called its error: " + h.printed);
      return 0;
    case 100: {  // memset(dest, value, count)
      if (uint8_t* p = gp::qvm_ptr(vm, a[1], static_cast<uint32_t>(a[3]), "memset"))
        std::memset(p, a[2], static_cast<size_t>(a[3]));
      return a[1];
    }
    case 101: {  // memcpy(dest, src, count)
      uint8_t* d = gp::qvm_ptr(vm, a[1], static_cast<uint32_t>(a[3]), "memcpy to");
      const uint8_t* s = gp::qvm_ptr(vm, a[2], static_cast<uint32_t>(a[3]), "memcpy from");
      if (d && s) std::memmove(d, s, static_cast<size_t>(a[3]));
      return a[1];
    }
    case 102: {  // strncpy(dest, src, count)
      char* d =
          reinterpret_cast<char*>(gp::qvm_ptr(vm, a[1], static_cast<uint32_t>(a[3]), "strncpy to"));
      const std::string s(gp::qvm_string(vm, a[2], "strncpy from"));
      if (d) std::strncpy(d, s.c_str(), static_cast<size_t>(a[3]));
      return a[1];
    }
    case 103:
      return gp::qvm_bits(static_cast<float>(ge::core::libm::sin(static_cast<double>(f(a[1])))));
    case 104:
      return gp::qvm_bits(static_cast<float>(ge::core::libm::cos(static_cast<double>(f(a[1])))));
    case 105:
      return gp::qvm_bits(static_cast<float>(
          ge::core::libm::atan2(static_cast<double>(f(a[1])), static_cast<double>(f(a[2])))));
    case 106:
      return gp::qvm_bits(static_cast<float>(std::sqrt(static_cast<double>(f(a[1])))));
    case 110:
      return gp::qvm_bits(std::floor(f(a[1])));
    case 111:
      return gp::qvm_bits(std::ceil(f(a[1])));
    default:
      gp::qvm_raise(vm, "the module made system call " + std::to_string(a[0]) +
                            ", which the recorder does not answer");
      return 0;
  }
}

std::string text_at(gp::Qvm& vm, int32_t addr) {
  return addr ? std::string(gp::qvm_string(vm, addr, "an item's string")) : std::string();
}

// One case through the module.
void module_run(void* ctx, const gc::Q3ArmsCase& c, gc::Q3ArmsAnswer& a) {
  auto& h = *static_cast<Host*>(ctx);
  a = {};
  uint8_t* vps = gp::qvm_ptr(h.vm, h.ps_addr, sizeof c.ps, "the player state");
  uint8_t* io = gp::qvm_ptr(h.vm, h.io_addr, kIoSize, "the io record");
  if (!vps || !io) return;
  std::memcpy(vps, &c.ps, sizeof c.ps);
  std::memset(io, 0, kIoSize);
  std::memcpy(io + kIoInI, c.in_i, sizeof c.in_i);
  std::memcpy(io + kIoInF, c.in_f, sizeof c.in_f);
  a.answer = gp::qvm_call(h.vm, c.kind);
  std::memcpy(a.out_i, io + kIoOutI, sizeof a.out_i);
  std::memcpy(a.out_f, io + kIoOutF, sizeof a.out_f);
  std::memcpy(&a.ps, vps, sizeof a.ps);
  if (c.kind == gc::kQ3CaseItem) {
    // The row's strings by address: class, pickup name, kind, tag, quantity, sound, icon, four
    // models, sounds.
    const int32_t* o = a.out_i;
    a.text = text_at(h.vm, o[0]) + '|' + text_at(h.vm, o[1]) + '|' + text_at(h.vm, o[5]) + '|' +
             text_at(h.vm, o[6]) + '|' + text_at(h.vm, o[7]) + '|' + text_at(h.vm, o[8]) + '|' +
             text_at(h.vm, o[11]);
    // A third or fourth model would be a row ours cannot hold: let it show as a difference.
    if (o[9] || o[10]) a.text += '|' + text_at(h.vm, o[9]) + '|' + text_at(h.vm, o[10]);
    const int32_t row[3] = {o[2], o[3], o[4]};
    std::memset(a.out_i, 0, sizeof a.out_i);
    std::memcpy(a.out_i, row, sizeof row);
  }
}

std::vector<uint8_t> read_file(const char* path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr, "usage: q3_arms_recorder <harness.qvm> <golden.txt> [--check]\n");
    return 2;
  }
  bool check = false;
  for (int i = 3; i < argc; ++i)
    if (std::strcmp(argv[i], "--check") == 0) check = true;

  Host host;
  std::string error;
  const std::vector<uint8_t> file = read_file(argv[1]);
  if (file.empty() || !gp::load_qvm(file, host.vm, error)) {
    std::fprintf(stderr,
                 "recorder: %s could not be loaded: %s\n  next: porting/parity/q3-arms/build.sh\n",
                 argv[1], error.empty() ? "no such file" : error.c_str());
    return 2;
  }
  host.vm.syscall = syscall;
  host.vm.user = &host;
  host.ps_addr = gp::qvm_call(host.vm, 0);
  host.io_addr = gp::qvm_call(host.vm, 1);
  const int32_t ps_size = gp::qvm_call(host.vm, 3), io_size = gp::qvm_call(host.vm, 4);
  if (ps_size != static_cast<int32_t>(sizeof(gc::Q3PlayerState)) || io_size != kIoSize) {
    std::fprintf(stderr,
                 "recorder: the module's player state is %d bytes (ours %zu) and its io record %d "
                 "(ours %d)\n  next: bring games/shooters_edge/games/q3/defs/q3_state.hpp and "
                 "harness.c's io_t in line\n",
                 ps_size, sizeof(gc::Q3PlayerState), io_size, kIoSize);
    return 2;
  }

  const std::vector<std::string> theirs = gc::q3_arms_recording({&host, module_run});
  if (!host.vm.fault.empty()) {
    std::fprintf(stderr, "recorder: the module faulted: %s\n", host.vm.fault.c_str());
    return 2;
  }
  const std::vector<std::string> ours = gc::q3_arms_recording();

  size_t differ = 0;
  for (size_t i = 0; i < theirs.size() && i < ours.size(); ++i) {
    if (theirs[i] == ours[i]) continue;
    if (++differ <= 40)
      std::printf("differs:\n  reference %s\n  ours      %s\n", theirs[i].c_str(), ours[i].c_str());
  }
  std::printf("recorder: %zu lines, %zu differ (%llu module instructions)\n", theirs.size(), differ,
              static_cast<unsigned long long>(host.vm.instructions));
  if (!check) {
    std::ofstream out(argv[2]);
    out << "# Quake III Arena's weapons and items over the recorded cases "
           "(games/shooters_edge/games/q3/defs/q3_arms_cases):\n"
           "# the kind, its number, the answer, the answer's whole numbers, its floats in hex, an\n"
           "# item row's strings, and the hash of the player state the case left.\n";
    for (const std::string& l : theirs) out << l << '\n';
    std::printf("recorder: wrote %s\n", argv[2]);
  }
  return differ || theirs.size() != ours.size() ? 1 : 0;
}
