// The settings report: a console's values with every place that set each, why one has no effect,
// its binds and aliases, whole across JSON; and a caller's lines run to their end.
//
// ge:summary Tests the settings report: values, what set them, no effect, JSON there and back
// ge:keywords test cfg_report make_report report_json read_report answer_lines idle_reason
// ge:skill console testing
#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "console/report.hpp"

using namespace ge::console;

namespace {

void cvars(Console& c) {
  c.cvars().add({.name = "fov",
                 .fallback = "90",
                 .flags = kArchive,
                 .help = "How wide you see.",
                 .kind = CvarKind::number,
                 .min = 10,
                 .max = 170});
  c.cvars().add({.name = "r_bloom",
                 .fallback = "1",
                 .flags = kArchive,
                 .help = "Glow round lights.",
                 .kind = CvarKind::boolean});
  c.cvars().add({.name = "r_bloom_size",
                 .fallback = "3",
                 .flags = kArchive,
                 .help = "How far the glow goes.",
                 .kind = CvarKind::number});
  c.set_sink([](std::string_view) {});
}

}  // namespace

TEST(the_report_says_what_decides_a_value_and_survives_json) {
  Console c;
  cvars(c);
  c.execute("fov 100", Source::local, Origin{"config.cfg", 1});
  c.execute("fov \"110\"\nr_bloom 0\nbind f5 \"say \\hi\"\nalias zoom \"fov 30\"", Source::local,
            Origin{"autoexec.cfg", 1});
  Report r;
  std::string error;
  CHECK_MSG(read_report(report_json(make_report(c)), r, error), error);
  const ReportSetting* fov = r.find("FOV");
  CHECK(fov != nullptr);
  if (fov == nullptr) return;
  CHECK(fov->value == "110" && fov->fallback == "90" && fov->why == "set");
  CHECK_MSG(fov->from == "autoexec.cfg line 1", fov->from);
  CHECK(fov->sets.size() == 2);
  CHECK(!fov->sets[0].in_force && fov->sets[0].file == "config.cfg");
  CHECK(fov->sets[1].in_force && fov->sets[1].line == 1);
  const ReportSetting* size = r.find("r_bloom_size");
  CHECK(size != nullptr && size->why == "default" && !size->changed);
  CHECK_MSG(size != nullptr && size->idle.find("r_bloom") != std::string::npos, "no reason");
  bool bound = false;
  for (const ReportBind& b : r.binds) bound = bound || (b.key == "f5" && b.command == "say \\hi");
  CHECK(bound);
  CHECK(r.aliases.size() == 1 && r.aliases[0].body == "fov 30");
  CHECK(r.find("nothing") == nullptr);
  CHECK(!read_report("{}", r, error) && !error.empty());
}

TEST(a_hosts_own_reason_comes_first) {
  Console c;
  cvars(c);
  c.set_idle_note([](const Cvar& v) {
    return v.name == "fov" ? std::string("the demo decides it.") : std::string();
  });
  CHECK(make_report(c).find("fov")->idle == "the demo decides it.");
  CHECK(make_report(c).find("r_bloom_size")->idle.empty());
}

TEST(commands_are_told_apart_from_settings) {
  Console c;
  cvars(c);
  c.add_command("paint", "paint <colour>: Paints it.", [](Console&, const Args&) {});
  c.add_command_synonym("colour_it", "paint");
  c.execute("paint red", Source::local, {"duel.cfg", 4});
  c.execute("fov 100; bind f1 help", Source::local, {"duel.cfg", 5});
  c.execute("paint blue");  // typed: no config's
  Report r;
  std::string error;
  CHECK_MSG(read_report(report_json(make_report(c)), r, error), error);
  const ReportCommand* paint = r.find_command("colour_it");
  CHECK(paint != nullptr && paint->name == "paint" &&
        paint->help.find("Paints") != std::string::npos);
  CHECK(r.ran.size() == 1 && r.ran[0].text == "paint red" && r.ran[0].line == 4);
}

TEST(a_callers_lines_run_in_order_each_to_its_end) {
  const auto dir = std::filesystem::temp_directory_path() / "ge_console_report";
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  const std::string a = (dir / "a.json").generic_string(), b = (dir / "b.json").generic_string();
  std::ofstream(dir / "ask.txt") << "cfg_report \"" << a << "\"\nwait 3; fov 120\ncfg_report \""
                                 << b << "\"\n";
  Console c;
  cvars(c);
  CHECK(answer_lines(c, (dir / "ask.txt").string()));
  CHECK(!answer_lines(c, (dir / "none.txt").string()));
  const auto value = [](const std::string& file) {
    std::ifstream in(file);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    Report r;
    std::string error;
    if (!read_report(text, r, error)) return error;
    return r.find("fov")->value;
  };
  CHECK(value(a) == "90");
  CHECK(value(b) == "120");
  std::filesystem::remove_all(dir, ec);
}
