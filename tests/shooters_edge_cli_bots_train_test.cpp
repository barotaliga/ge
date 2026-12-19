// `secli bots train` (games/shooters_edge/cli/bots_train.hpp) on written client recordings of the
// fixture halls: `--no-train` reads a recording into the store's rows once (a copy of it under
// another name is the same recording), a second run finds nothing new, a new recording is trained
// with a share of the old by a stand-in trainer that writes the net, and a missing folder and an
// unknown mode are refused with the next step; training goes on from nets.tsv's last net of this
// view (`--init`) unless `--fresh`.
//
// ge:summary Tests secli bots train: the rows, read once, the old share, going on, refusals
// ge:keywords test secli bots-train training-store trained-tsv nets-tsv old-share
// ge:keywords going-on init fresh refused
// ge:skill agent-interface shooterbots testing
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "brush/write.hpp"
#include "check.hpp"
#include "gamecli/gamecli.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/client/demo_rows.hpp"
#include "shooters_edge/q1/client/q1_demo_write.hpp"
#include "vfs/pak.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
namespace cc = ge::classic::content;
namespace sb = ge::shooterbots;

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
  CHECK_MSG(
      run({"bots", "train", (root / "demos").string(), "--store=" + store, "--no-train", "--json"},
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

  CHECK_MSG(
      run({"bots", "train", (root / "demos").string(), "--store=" + store, "--no-train", "--json"},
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
  CHECK_MSG(run({"bots", "train", (root / "demos").string(), "--store=" + store, "--no-train"}, out,
                root) == 0,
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

TEST(training_goes_on_from_the_last_net_unless_fresh) {
  const fs::path root = setup();
  const fs::path store = root / "store";
  std::string out;
  CHECK_MSG(
      run({"bots", "train", (root / "demos").string(), "--store=" + store.string(), "--no-train"},
          out, root) == 0,
      out);
  // The store's last net: one layer of zeros, of this view.
  sb::Net n;
  n.view_version = sb::kNetViewVersion;
  n.inputs = sb::kNetInputs;
  sb::NetLayer l;
  l.inputs = sb::kNetInputs;
  l.outputs = sb::kNetOutputs;
  l.weights.assign(static_cast<size_t>(sb::kNetInputs) * sb::kNetOutputs, 0.0f);
  l.biases.assign(sb::kNetOutputs, 0.0f);
  n.layers.push_back(l);
  const fs::path last = store / "nets" / "last.genet";
  write(last, sb::write_net(n));
  std::ofstream(store / "nets.tsv") << "# when\tnet\tview\trows\tnew\told\n"
                                    << "x\t" << last.string() << "\t4\t1\t1\t0\n";
  // A stand-in trainer: keeps its arguments and writes something at --out.
  const fs::path trainer = root / "trainer.sh";
  const fs::path args = root / "args.txt";
  std::ofstream(trainer) << "echo \"$@\" > \"" << args.string()
                         << "\"; while [ $# -gt 0 ]; do if [ \"$1\" = --out ]; then echo net > "
                            "\"$2\"; fi; shift; done\n";
  const auto said = [&] {
    std::ifstream in(args);
    return std::string(std::istreambuf_iterator<char>(in), {});
  };
  write(root / "new" / "b.qwd", recording(160));
  CHECK_MSG(run({"bots", "train", (root / "new").string(), "--store=" + store.string(),
                 "--python=sh", "--trainer=" + trainer.string(), "--fresh"},
                out, root) == 0,
            out);
  CHECK_MSG(said().find("--init") == std::string::npos, said());
  // The fresh run's net is not of this view (the stand-in wrote text): put the line back.
  std::ofstream(store / "nets.tsv") << "x\t" << last.string() << "\t4\t1\t1\t0\n";
  write(root / "new2" / "c.qwd", recording(200));
  CHECK_MSG(run({"bots", "train", (root / "new2").string(), "--store=" + store.string(),
                 "--python=sh", "--trainer=" + trainer.string()},
                out, root) == 0,
            out);
  CHECK_MSG(said().find("--init " + last.string()) != std::string::npos, said());
}
#endif

TEST(a_map_the_install_lacks_is_found_in_map_dirs_zipped_or_loose) {
  const fs::path root = setup();
  fs::remove(root / std::string(cc::q1_profile().base_dir) / "pak0.pak");  // the halls gone
  std::string out;
  CHECK(run({"bots", "train", (root / "demos").string(), "--store=" + (root / "s1").string(),
             "--no-train"},
            out, root) == 0);
  CHECK_MSG(out.find("--map-dirs") != std::string::npos, out);  // the skip names the way out

  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bsp, &error),
            error);
  std::vector<uint8_t> pak;
  CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &pak, &error), error);
  // Each kind on its own: a pack, a zip pathed from the game folder, a zip with the map at its
  // root beside a readme, and the map gzipped.
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> kinds = {
      {"halls.pak", pak},
      {"halls.zip",
       ge::vfs::write_stored_zip({{"readme.txt", {'h', 'i'}}, {"maps/halls.bsp", bsp}})},
      {"halls.zip", ge::vfs::write_stored_zip({{"readme.txt", {'h', 'i'}}, {"halls.bsp", bsp}})},
      {"halls.bsp.gz", ge::vfs::write_gzip(bsp, "halls.bsp")},
  };
  for (size_t k = 0; k < kinds.size(); k++) {
    const fs::path dir = root / ("maps" + std::to_string(k));
    write(dir / "deathmatch" / kinds[k].first, kinds[k].second);
    CHECK_MSG(run({"bots", "train", (root / "demos").string(),
                   "--store=" + (root / ("s" + std::to_string(k + 2))).string(), "--no-train",
                   "--map-dirs=" + (root / "nowhere").string() + "," + dir.string(), "--json"},
                  out, root) == 0,
              out);
    CHECK_MSG(out.find("\"map\":\"halls\"") != std::string::npos, kinds[k].first + ": " + out);
    CHECK_MSG(out.find("\"new\":1") != std::string::npos, kinds[k].first + ": " + out);
  }
}

TEST(games_and_skip_games_choose_by_the_servers_game_folder) {
  const fs::path root = setup();  // its recordings' server ran the game folder "baseline"
  std::string out;
  const auto read = [&](const std::string& store, const std::string& flag) {
    CHECK_MSG(run({"bots", "train", (root / "demos").string(), "--store=" + (root / store).string(),
                   "--no-train", flag, "--json"},
                  out, root) == 0,
              out);
  };
  read("s1", "--games=qw,team");
  CHECK_MSG(
      out.find("\"new\":0") != std::string::npos && out.find("\"left_out\":1") != std::string::npos,
      out);
  read("s2", "--skip-games=fortress,baseline");
  CHECK_MSG(
      out.find("\"new\":0") != std::string::npos && out.find("\"left_out\":1") != std::string::npos,
      out);
  read("s3", "--games=baseline");
  CHECK_MSG(out.find("\"new\":1") != std::string::npos, out);
  // The store keeps the folder as its line's last column.
  std::ifstream in(root / "s3" / "trained.tsv");
  std::string line, last;
  while (std::getline(in, line))
    if (!line.empty() && line[0] != '#') last = line;
  CHECK_MSG(last.size() > 9 && last.substr(last.size() - 9) == "\tbaseline", last);
}

TEST(missing_folders_and_unknown_modes_are_refused) {
  const fs::path root = setup();
  std::string out;
  CHECK(run({"bots", "train", (root / "nowhere").string()}, out, root) == 1);
  CHECK_MSG(out.find("there is no file or folder") != std::string::npos, out);
  CHECK(run({"bots", "train", (root / "demos").string(), "--modes=ctf"}, out, root) == 2);
  CHECK(run({"bots", "train", (root / "demos").string(), "--modes=4on3"}, out, root) == 2);
  CHECK_MSG(out.find("1on1,2on2,4on4,ffa") != std::string::npos, out);
  CHECK(run({"bots", "train", (root / "demos").string(), "--modes=solo,1on1", "--no-train",
             "--store=" + (root / "s").string()},
            out, root) == 0);  // the fixture's one player reads as solo
  CHECK_MSG(out.find("halls") != std::string::npos, out);
}

TEST(locs_name_the_places_mates_say_in_the_rows) {
  // A mate sees an enemy "at bridge stairs"; only a --locs folder's halls.loc ("bridge-low")
  // puts that place in the rows (the newest named place's inputs, fresh).
  const fs::path root = setup();
  fs::remove_all(root / "demos");
  cl::DemoScript script = cl::loop_script("halls", {256, 192, 24}, 120, 600);
  script.printed.push_back({50, "(mate): enemy at bridge stairs\n"});
  write(root / "demos" / "talk.qwd", cl::write_client_demo(script));
  fs::create_directories(root / "locs");
  std::ofstream(root / "locs" / "halls.loc") << "4096 1536 192 bridge$loc_name_separatorlow\n";
  const auto fresh_rows = [&](const std::string& store, const std::string& flag) {
    std::string out;
    std::vector<std::string> args = {"bots", "train", (root / "demos").string(),
                                     "--store=" + (root / store).string(), "--no-train"};
    if (!flag.empty()) args.push_back(flag);
    CHECK_MSG(run(args, out, root) == 0, out);
    int64_t fresh = 0;
    for (const auto& e : fs::recursive_directory_iterator(root / store / "rows")) {
      if (e.path().extension() != ".gerows") continue;
      std::ifstream f(e.path(), std::ios::binary);
      const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
      cl::RowSet rows;
      std::string error;
      CHECK_MSG(cl::read_rows(bytes, rows, error), error);
      const size_t spot = size_t{ge::shooterbots::kNetInputs - ge::shooterbots::kNetSpotInputs};
      for (int64_t r = 0; r < rows.rows(); ++r)
        fresh += rows.views[static_cast<size_t>(r) * ge::shooterbots::kNetInputs + spot] > 0;
    }
    return fresh;
  };
  CHECK(fresh_rows("without", "") == 0);
  CHECK(fresh_rows("with",
                   "--locs=" + (root / "nowhere").string() + "," + (root / "locs").string()) > 0);
}
