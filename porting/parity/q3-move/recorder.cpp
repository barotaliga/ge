// THE MOVE'S RECORDER (porting/parity/q3-move/README.md): runs the reference's own move, compiled
// by the reference's module compiler (build.sh, harness.c), on our module VM over the scenarios
// of games/shooters_edge/games/q3/defs/q3_move_scenarios, and writes
// tests/golden/classic_q3_move.txt. The module asks this host for every trace, every point's
// contents and every snap, which answer from the same course our own move runs over; its sines,
// cosines and square roots are the host's (our libm in double, rounded to float; a correctly
// rounded root), as the game's host gives a module its own. It then runs our move over the same
// scenarios and names the first line that differs.
//
//   q3_move_recorder <harness.qvm> <golden.txt> [--every=N] [--check]
//
// --check writes nothing and exits 1 on a difference; --every=1 writes a line a command, to find
// the command a difference starts at.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "quakec/qvm.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"

namespace {

namespace gc = ge::classic;
namespace gp = ge::quakec;

// The module's io record (harness.c's io_t), by offset.
constexpr int kIoCmd = 0, kIoTraceMask = 24, kIoNoFootsteps = 28, kIoGauntletHit = 32,
              kIoFixed = 36, kIoFixedMsec = 40, kIoTouchCount = 44, kIoTouch = 48, kIoMins = 176,
              kIoMaxs = 188, kIoWaterType = 200, kIoWaterLevel = 204, kIoXySpeed = 208,
              kIoPadNumber = 264, kIoPadLaunch = 268, kIoSize = 280;
// The module's trace record, by offset.
constexpr int kTrAllSolid = 0, kTrStartSolid = 4, kTrFraction = 8, kTrEnd = 12, kTrNormal = 24,
              kTrDist = 36, kTrType = 40, kTrSignBits = 41, kTrSurface = 44, kTrContents = 48,
              kTrEntity = 52, kTrSize = 56;

struct Host {
  gp::Qvm vm;
  const gc::Q3World* world = nullptr;
  int32_t ps_addr = 0, io_addr = 0;
  std::string printed;
};

gc::Vec3f read_vec(gp::Qvm& vm, int32_t addr) {
  float v[3] = {};
  if (const uint8_t* p = gp::qvm_ptr(vm, addr, 12, "a vector")) std::memcpy(v, p, 12);
  return {v[0], v[1], v[2]};
}

void write_vec(gp::Qvm& vm, int32_t addr, gc::Vec3f v) {
  const float f[3] = {v.x, v.y, v.z};
  if (uint8_t* p = gp::qvm_ptr(vm, addr, 12, "a vector")) std::memcpy(p, f, 12);
}

int32_t syscall(void* user, gp::Qvm& vm, const int32_t* a) {
  auto& h = *static_cast<Host*>(user);
  const auto f = [](int32_t bits) { return gp::qvm_float(bits); };
  switch (a[0]) {
    case 0: {  // trace(results, start, mins, maxs, end, pass, mask)
      const gc::Q3Trace t = h.world->trace(h.world->ctx, read_vec(vm, a[2]), read_vec(vm, a[3]),
                                           read_vec(vm, a[4]), read_vec(vm, a[5]), a[6], a[7]);
      uint8_t* out = gp::qvm_ptr(vm, a[1], kTrSize, "a trace");
      if (!out) return 0;
      std::memset(out, 0, kTrSize);
      const int32_t all = t.all_solid, start = t.start_solid;
      std::memcpy(out + kTrAllSolid, &all, 4);
      std::memcpy(out + kTrStartSolid, &start, 4);
      std::memcpy(out + kTrFraction, &t.fraction, 4);
      const float end[3] = {t.end.x, t.end.y, t.end.z};
      const float normal[3] = {t.normal.x, t.normal.y, t.normal.z};
      std::memcpy(out + kTrEnd, end, 12);
      std::memcpy(out + kTrNormal, normal, 12);
      std::memcpy(out + kTrSurface, &t.surface_flags, 4);
      std::memcpy(out + kTrContents, &t.contents, 4);
      std::memcpy(out + kTrEntity, &t.entity, 4);
      (void)kTrDist;
      (void)kTrType;
      (void)kTrSignBits;
      return 0;
    }
    case 1:  // point contents(point, pass)
      return h.world->contents(h.world->ctx, read_vec(vm, a[1]), a[2]);
    case 2: {  // snap(vector)
      gc::Vec3f v = read_vec(vm, a[1]);
      v = {gc::q3_snap(v.x), gc::q3_snap(v.y), gc::q3_snap(v.z)};
      write_vec(vm, a[1], v);
      return 0;
    }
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

// One command through the module.
void module_pad(void* ctx, gc::Q3PlayerState& ps, int32_t pad, gc::Vec3f launch) {
  auto& h = *static_cast<Host*>(ctx);
  uint8_t* vps = gp::qvm_ptr(h.vm, h.ps_addr, sizeof ps, "the player state");
  uint8_t* io = gp::qvm_ptr(h.vm, h.io_addr, kIoSize, "the io record");
  if (!vps || !io) return;
  std::memcpy(vps, &ps, sizeof ps);
  std::memcpy(io + kIoPadNumber, &pad, 4);
  const float l[3] = {launch.x, launch.y, launch.z};
  std::memcpy(io + kIoPadLaunch, l, sizeof l);
  gp::qvm_call(h.vm, 7);
  std::memcpy(&ps, vps, sizeof ps);
}

void module_step(void* ctx, gc::Q3PlayerState& ps, gc::Q3Move& m, const gc::Q3World& world) {
  auto& h = *static_cast<Host*>(ctx);
  h.world = &world;
  uint8_t* vps = gp::qvm_ptr(h.vm, h.ps_addr, sizeof ps, "the player state");
  uint8_t* io = gp::qvm_ptr(h.vm, h.io_addr, kIoSize, "the io record");
  if (!vps || !io) return;
  std::memcpy(vps, &ps, sizeof ps);
  std::memcpy(io + kIoCmd, &m.cmd, sizeof m.cmd);
  const int32_t no_steps = m.no_footsteps, gauntlet = m.gauntlet_hit;
  const int32_t fixed = m.fixed_msec > 0, fixed_msec = m.fixed_msec;
  std::memcpy(io + kIoTraceMask, &m.trace_mask, 4);
  std::memcpy(io + kIoNoFootsteps, &no_steps, 4);
  std::memcpy(io + kIoGauntletHit, &gauntlet, 4);
  std::memcpy(io + kIoFixed, &fixed, 4);
  std::memcpy(io + kIoFixedMsec, &fixed_msec, 4);
  gp::qvm_call(h.vm, 2);
  std::memcpy(&ps, vps, sizeof ps);
  std::memcpy(&m.touch_count, io + kIoTouchCount, 4);
  std::memcpy(m.touch, io + kIoTouch, sizeof m.touch);
  float box[6];
  std::memcpy(box, io + kIoMins, 24);
  m.mins = {box[0], box[1], box[2]};
  m.maxs = {box[3], box[4], box[5]};
  std::memcpy(&m.water_type, io + kIoWaterType, 4);
  std::memcpy(&m.water_level, io + kIoWaterLevel, 4);
  std::memcpy(&m.xy_speed, io + kIoXySpeed, 4);
}

std::vector<uint8_t> read_file(const char* path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr,
                 "usage: q3_move_recorder <harness.qvm> <golden.txt> [--every=N] [--check]\n");
    return 2;
  }
  int every = 8;
  bool check = false;
  for (int i = 3; i < argc; ++i) {
    if (std::strncmp(argv[i], "--every=", 8) == 0) every = std::atoi(argv[i] + 8);
    if (std::strcmp(argv[i], "--check") == 0) check = true;
  }

  Host host;
  std::string error;
  const std::vector<uint8_t> file = read_file(argv[1]);
  if (file.empty() || !gp::load_qvm(file, host.vm, error)) {
    std::fprintf(stderr,
                 "recorder: %s could not be loaded: %s\n  next: porting/parity/q3-move/build.sh\n",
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

  auto course = gc::q3_move_course(&error);
  if (!course) {
    std::fprintf(stderr, "recorder: the course could not be built: %s\n", error.c_str());
    return 2;
  }
  const gc::Q3World world = course->world();
  const std::vector<std::string> theirs =
      gc::q3_move_recording(world, {&host, module_step, nullptr, module_pad}, every);
  if (!host.vm.fault.empty()) {
    std::fprintf(stderr, "recorder: the module faulted: %s\n", host.vm.fault.c_str());
    return 2;
  }
  const std::vector<std::string> ours = gc::q3_move_recording(world, {}, every);

  size_t differ = 0, first = theirs.size();
  std::string last_scenario;
  for (size_t i = 0; i < theirs.size() && i < ours.size(); ++i) {
    if (theirs[i] == ours[i]) continue;
    // Only a scenario's first differing line says anything: the rest follow from it.
    const std::string scenario = theirs[i].substr(0, theirs[i].find(' '));
    ++differ;
    if (scenario == last_scenario) continue;
    last_scenario = scenario;
    if (i < first) first = i;
    std::printf("differs: %s\n  reference %s\n  ours      %s\n", scenario.c_str(),
                theirs[i].c_str(), ours[i].c_str());
  }
  std::printf("recorder: %zu lines, %zu differ (%llu module instructions)\n", theirs.size(), differ,
              static_cast<unsigned long long>(host.vm.instructions));
  if (!check) {
    std::ofstream out(argv[2]);
    out << "# Quake III Arena's move over the recorded scenarios "
           "(games/shooters_edge/games/q3/defs/q3_move_scenarios):\n"
           "# scenario, command, the hash of every state so far, origin, velocity, move flags and\n"
           "# time, ground, the events, the animations, the weapon, touches, water, xy speed.\n";
    for (const std::string& l : theirs) out << l << '\n';
    std::printf("recorder: wrote %s\n", argv[2]);
  }
  return differ || theirs.size() != ours.size() ? 1 : 0;
}
