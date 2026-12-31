// A film's settings (engine/movie/look.hpp).
//
// ge:summary Tests: a film's configs give looks only, a scene over the film, the player's own back
// ge:keywords test movie config look settings refused untrusted exec bind password
// ge:skill movie console testing
// ge:test tests/movie_look_test.cpp
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "movie/look.hpp"

namespace gc = ge::console;
namespace mv = ge::movie;

namespace {

struct Player {
  gc::Console c;
  std::map<std::string, std::string> files;
  Player() {
    const auto add = [&](const char* name, uint32_t flags) {
      c.cvars().add({.name = name, .fallback = "1", .flags = flags, .kind = gc::CvarKind::text});
    };
    add("r_fog", gc::kArchive), add("r_shadows", gc::kArchive), add("s_volume", gc::kArchive);
    add("r_lightcheat", gc::kCheat), add("name", gc::kUserInfo), add("rcon_password", 0);
    add("sv_gravity", gc::kServer), add("fs_folder", 0);
    c.set_sink([](std::string_view) {});
  }
  mv::ReadFile read() {
    return [this](const std::string& f, std::vector<uint8_t>& out) {
      if (!files.contains(f)) return false;
      out.assign(files[f].begin(), files[f].end());
      return true;
    };
  }
  std::string value(const char* name) { return c.cvars().find(name)->value; }
};

mv::Script script(const std::string& film, const std::string& scene) {
  mv::Script s;
  std::vector<mv::Problem> p;
  CHECK(mv::read_script(film +
                            "map m\ncamera c at 0 0 0\nscene \"a\"\n  cut to c\n  wait 1\n"
                            "scene \"b\"\n" +
                            scene + "  wait 1\n",
                        s, p));
  return s;
}

}  // namespace

TEST(only_looks_are_taken_from_a_whole_config) {
  Player p;
  p.files["his.cfg"] =
      "// his\nset r_fog 7; seta s_volume 0.2\nname Thief\nrcon_password x\nsv_gravity 0\n"
      "r_lightcheat 1\nfs_folder /etc\nbind w +back\nalias go \"quit\"\nconnect 1.2.3.4\nquit\n"
      "r_nosuch 1\nexec more.cfg\n";
  p.files["more.cfg"] = "r_shadows 0\nexec his.cfg\n";
  mv::FilmLook look(p.c);
  look.prepare(script("config his.cfg\n", ""), p.read());
  look.wear(0);
  CHECK(p.value("r_fog") == "7" && p.value("s_volume") == "0.2" && p.value("r_shadows") == "0");
  for (const char* kept : {"name", "rcon_password", "sv_gravity", "r_lightcheat", "fs_folder"})
    CHECK(p.value(kept) == "1");
  CHECK(!p.c.aliases().contains("go"));
  std::string said;
  for (const std::string& r : look.refused()) said += r;
  for (const char* named : {"name", "rcon_password", "bind", "alias", "without end"})
    CHECK(said.find(named) != said.npos);
  look.take_off();
  CHECK(p.value("r_fog") == "1" && p.value("s_volume") == "1" && p.value("r_shadows") == "1");
}

TEST(a_scene_over_the_film) {
  Player p;
  p.c.execute("r_shadows 5\n");
  p.files["film.cfg"] = "r_fog 2\n";
  p.files["then.cfg"] = "r_fog 9\nr_shadows 0\n";
  mv::FilmLook look(p.c);
  look.prepare(script("config film.cfg\nset r_fog 3\n", "  config then.cfg\n"), p.read());
  CHECK(look.refused().empty());
  look.wear(0);
  CHECK(p.value("r_fog") == "3" && p.value("r_shadows") == "5");
  look.wear(1);
  CHECK(p.value("r_fog") == "9" && p.value("r_shadows") == "0");
  look.wear(0);
  CHECK(p.value("r_fog") == "3" && p.value("r_shadows") == "5");
  look.wear(1);
  look.take_off();
  CHECK(p.value("r_fog") == "1" && p.value("r_shadows") == "5");
}

TEST(a_config_that_is_not_there_is_named) {
  Player p;
  mv::FilmLook look(p.c);
  look.prepare(script("config gone.cfg\n", ""), p.read());
  CHECK(look.refused().size() == 1 && look.refused()[0].starts_with("line 1: gone.cfg"));
}
