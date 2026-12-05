// `secli bots train` (games/shooters_edge/cli/bots_train.hpp) on written client recordings of the
// fixture halls: `--no-train` reads a recording into the store's rows once (a copy of it under
// another name is the same recording), a second run finds nothing new, a new recording is trained
// with a share of the old by a stand-in trainer that writes the net, and a missing folder and an
// unknown mode are refused with the next step.
//
// ge:summary Tests secli bots train: the store's rows and lines, read once, the old share, refusals
// ge:keywords test secli bots-train training-store trained-tsv nets-tsv old-share refused
// ge:skill agent-interface shooterbots testing
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "brush/write.hpp"
#include "check.hpp"
#include "gamecli/gamecli.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/client/demo_write.hpp"
#include "vfs/pak.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
namespace cc = ge::classic::content;

namespace {

int run(std::vector<std::string> args, std::string& out, const fs::path& root) {
  const std::string home = (root / "home").string();
#ifdef _WIN32
  _putenv_s("APPDATA", home.c_str());
#else
  setenv("HOME", home.c_str(), 1);
  setenv("XDG_DATA_HOME", home.c_str(), 1);
#endif
  args.insert(args.begin(),
              {"--fs_basegame=q1", "--fs_basedir_q1=" + root.string(),
               "--state=" + (root / "state").string(), "--logs=" + (root / "logs").string()});
  out.clear();
  return gc::run(shooters_edge::cli::spec(), args, out, (root / "bin").string());
}

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

std::vector<uint8_t> recording(float radius) {
  return cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, radius, 600));
}

// The install (the halls in its pack) and two copies of one recording.
fs::path setup() {
  const fs::path root = fs::temp_directory_path() / "ge_secli_bots_train";
  fs::remove_all(root);
  std::vector<uint8_t> bsp, pak;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bsp, &error),
            error);
  CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &pak, &error), error);
  write(root / std::string(cc::q1_profile().base_dir) / "pak0.pak", pak);
  write(root / "demos" / "a.qwd", recording(120));
  write(root / "demos" / "copy" / "a-again.qwd", recording(120));
  return root;
}

}  // namespace

TEST(no_train_keeps_the_rows_and_reads_a_recording_once) {
  const fs::path root = setup();
  const std::string store = (root / "store").string();
  std::string out;
  CHECK_MSG(run({"bots", "train", (root / "demos").string(), "--store=" + store, "--no-train",
                 "--json"},
                out, root) == 0,
            out);
  CHECK_MSG(out.find("\"new\":1") != std::string::npos, out);
  CHECK_MSG(out.find("\"already_trained\":1") != std::string::npos, out);
  CHECK_MSG(out.find("\"map\":\"halls\"") != std::string::npos, out);
  CHECK_MSG(out.find("\"trained\":false") != std::string::npos, out);
  CHECK(fs::exists(fs::path(store) / "trained.tsv"));
  int rows_files = 0;
  for (const auto& e : fs::recursive_directory_iterator(fs::path(store) / "rows"))
    rows_files += e.path().extension() == ".gerows" ? 1 : 0;
  CHECK(rows_files == 1);

  CHECK_MSG(run({"bots", "train", (root / "demos").string(), "--store=" + store, "--no-train",
                 "--json"},
                out, root) == 0,
            out);
  CHECK_MSG(out.find("\"new\":0") != std::string::npos, out);
  CHECK_MSG(out.find("\"already_trained\":2") != std::string::npos, out);
}

#ifndef _WIN32
TEST(a_new_recording_is_trained_with_the_old_share) {
  const fs::path root = setup();
  const std::string store = (root / "store").string();
  std::string out;
  CHECK_MSG(run({"bots", "train", (root / "demos").string(), "--store=" + store, "--no-train"},
                out, root) == 0,
            out);
  // A stand-in trainer: writes something at --out.
  const fs::path trainer = root / "trainer.sh";
  std::ofstream(trainer) << "while [ $# -gt 0 ]; do if [ \"$1\" = --out ]; then echo net > "
                            "\"$2\"; fi; shift; done\n";
  write(root / "new" / "b.qwd", recording(160));
  CHECK_MSG(run({"bots", "train", (root / "new").string(), "--store=" + store, "--old=1",
                 "--python=sh", "--trainer=" + trainer.string(), "--json"},
                out, root) == 0,
            out);
  CHECK_MSG(out.find("\"new\":1") != std::string::npos, out);
  CHECK_MSG(out.find("\"drawn\":1") != std::string::npos, out);
  CHECK_MSG(out.find("\"trained\":true") != std::string::npos, out);
  CHECK(fs::exists(fs::path(store) / "bot.genet"));
  CHECK(fs::exists(fs::path(store) / "nets.tsv"));
}
#endif

TEST(missing_folders_and_unknown_modes_are_refused) {
  const fs::path root = setup();
  std::string out;
  CHECK(run({"bots", "train", (root / "nowhere").string()}, out, root) == 1);
  CHECK_MSG(out.find("there is no file or folder") != std::string::npos, out);
  CHECK(run({"bots", "train", (root / "demos").string(), "--modes=ctf"}, out, root) == 2);
  CHECK_MSG(out.find("duel,team,ffa") != std::string::npos, out);
}
