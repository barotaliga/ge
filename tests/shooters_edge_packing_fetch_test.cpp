// The files a packed recording needs of another program, fetched once the player says yes: each
// address in turn, the archive held to its SHA-256, its files put in the game's folder and read
// from there. The archive is the test's own; a machine with no loopback socket skips.
//
// ge:summary A packing's files fetched: a wrong archive refused, the next address, put away, kept
// ge:keywords test packing-fetch qizmo download sha256 sources demo_qizmo_url qizmo_take
// ge:skill testing shooter net
#include "shooters_edge/client/demos/packing_fetch.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "assets/sha256.hpp"
#include "cli/game/gamecli.hpp"
#include "console/console.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/games/q1/net/qizmo_files.hpp"
#include "temp_dir.hpp"
#include "tv_web_server.hpp"
#include "vfs/tar.hpp"
#include "vfs/unpack.hpp"

namespace cl = shooters_edge::client;
namespace sn = shooters_edge::net;
namespace fs = std::filesystem;

using Bytes = std::vector<uint8_t>;

namespace {

Bytes text(std::string_view s) { return {s.begin(), s.end()}; }

std::string read(const fs::path& at) {
  std::ifstream f(at, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

Bytes archive(bool whole) {
  std::vector<std::pair<std::string, Bytes>> files = {{"qizmo/README", text("words")},
                                                      {"qizmo/compress.dat", text("the tables")}};
  if (whole) files.emplace_back("qizmo/qizmo", text("the program"));
  return ge::vfs::write_gzip(ge::vfs::write_tar(files), "");
}

// What a packing says it needs, with the sums of the test's own archive.
struct Needs {
  Bytes bytes;
  std::string sum;
  cl::PackingFiles files;
  explicit Needs(Bytes b)
      : bytes(std::move(b)),
        sum(ge::assets::sha256_hex(bytes)),
        files{.what = "Qizmo",
              .setting = "demo_test_url",
              .sources = "",
              .sha256 = sum.c_str(),
              .files = "compress.dat and qizmo",
              .version = "Qizmo 2.91 for Linux",
              .folder = sn::qizmo_folder,
              .missing = sn::qizmo_missing,
              .take = sn::qizmo_take} {}
};

fs::path fresh(const char* name) {
  const fs::path at = fs::temp_directory_path() / (std::string("ge_") + name);
  ge::test::clear_dir(at);
  fs::create_directories(at);
  sn::qizmo_look_in({});
  sn::qizmo_look_in({at});
  return at;
}

}  // namespace

TEST(the_next_address_is_tried_when_one_gives_something_else) {
  ge::test::WebServer web;
  if (!web.open()) return;
  const Needs needs(archive(true));
  const fs::path root = fresh("packing-fetch");
  CHECK(sn::qizmo_missing());
  web.answer = [&](const std::string& head) {
    if (head.find("/gone") != std::string::npos) return ge::test::http_reply(404, "no");
    if (head.find("/other") != std::string::npos)
      return ge::test::http_reply(200, "a page that says welcome");
    return ge::test::http_reply(200, std::string(needs.bytes.begin(), needs.bytes.end()));
  };
  double now = 0;
  cl::PackingFetch f;
  cl::packing_fetch_start(f, needs.files,
                          web.url("/gone") + "  " + web.url("/other") + " " + web.url("/a.tgz"), "",
                          now);
  CHECK(web.run([&](double t) { return cl::packing_fetch_step(f, t); }, now));
  CHECK_MSG(f.error.empty(), f.error);
  CHECK_MSG(fs::path(f.where) == root / "qizmo", f.where);
  CHECK(read(root / "qizmo" / "compress.dat") == "the tables");
  CHECK(read(root / "qizmo" / "qizmo") == "the program");
  // Nothing else of the archive is kept, and the program can't be started by accident (Windows
  // keeps no such mark: a file is a program by its name there, and this one has no .exe).
  CHECK(std::distance(fs::directory_iterator(root / "qizmo"), {}) == 2);
#ifndef _WIN32
  CHECK((fs::status(root / "qizmo" / "qizmo").permissions() & fs::perms::owner_exec) ==
        fs::perms::none);
#endif
  CHECK(web.asked.size() == 3);
  web.close();
  sn::qizmo_look_in({});
  ge::test::clear_dir(root);
}

TEST(no_address_says_why_of_each_and_leaves_no_file) {
  ge::test::WebServer web;
  if (!web.open()) return;
  const Needs needs(archive(false));  // the right sum, but the program is not in it
  const fs::path root = fresh("packing-fetch-none");
  web.answer = [&](const std::string& head) {
    if (head.find("/gone") != std::string::npos) return ge::test::http_reply(404, "no");
    return ge::test::http_reply(200, std::string(needs.bytes.begin(), needs.bytes.end()));
  };
  double now = 0;
  cl::PackingFetch f;
  cl::packing_fetch_start(f, needs.files, web.url("/gone") + " " + web.url("/a.tgz"), "", now);
  CHECK(web.run([&](double t) { return cl::packing_fetch_step(f, t); }, now));
  CHECK(f.where.empty());
  CHECK_MSG(f.error.find("404") != std::string::npos && f.error.find("; ") != std::string::npos,
            f.error);
  CHECK(!fs::exists(root / "qizmo" / "compress.dat"));
  // The page after it names the folder, which is there to copy into, and no address or reason.
  const std::string folder = needs.files.folder();
  CHECK(fs::is_directory(folder));
  const shooters_edge::menu::Question q = cl::packing_by_hand(needs.files, folder);
  CHECK(q.back == "no");
  std::string shown;
  for (const std::string& line : q.lines) shown += line;
  CHECK(shown.ends_with(folder));
  for (const std::string& line : q.lines)
    CHECK(line.find("404") == std::string::npos && line.find("http") == std::string::npos);
  cl::packing_fetch_start(f, needs.files, " ", "", now);
  CHECK(cl::packing_fetch_step(f, now));
  CHECK_MSG(f.error.find("demo_test_url") != std::string::npos, f.error);
  web.close();
  sn::qizmo_look_in({});
  ge::test::clear_dir(root);
}

TEST(another_file_by_that_name_is_kept_beside) {
  const fs::path root = fresh("packing-fetch-kept");
  fs::create_directories(root / "qizmo");
  std::ofstream(root / "qizmo" / "qizmo") << "another version";
  CHECK(sn::qizmo_missing());
  std::string where, error;
  CHECK_MSG(sn::qizmo_take(archive(true), where, error), error);
  CHECK(read(root / "qizmo" / "qizmo") == "the program");
  CHECK(read(root / "qizmo" / "qizmo.old") == "another version");
  CHECK(sn::qizmo_take(archive(true), where, error));  // again: nothing moves
  CHECK(read(root / "qizmo" / "qizmo.old") == "another version");
  sn::qizmo_look_in({});
  ge::test::clear_dir(root);
}

TEST(the_command_line_fetches_them_and_takes_no_name) {
  std::string out;
  const int code = ge::gamecli::run(shooters_edge::cli::spec(), {"demos", "fetch-files", "qizmo"},
                                    out, fs::temp_directory_path().string());
  CHECK(code == 2);
  CHECK_MSG(out.find("demos fetch-files takes no name") != std::string::npos, out);
}

TEST(the_question_and_the_setting_name_the_program) {
  const Needs needs(archive(true));
  const shooters_edge::menu::Question q = cl::packing_question(needs.files);
  for (const std::string& line : q.lines) CHECK_MSG(line.size() <= 24, line);  // the quit box's
  CHECK(q.box && q.more == "yes");
  CHECK(q.title == "Download Qizmo?" && q.back == "no" && q.answers.front().first == "yes");
  ge::console::Cvars cvars;
  cl::add_packing_cvars(cvars);
  const ge::console::Cvar* v = cvars.find("demo_qizmo_url");
  CHECK(v != nullptr);
  if (v == nullptr) return;
  CHECK(v->value.starts_with("https://") && v->value.find(" https://") != std::string::npos);
  CHECK(v->help.find("Qizmo") != std::string::npos);
}
