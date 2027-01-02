// The movie commands (engine/movie/deck.hpp).
//
// ge:summary Tests: the movie commands: played, sought, reloaded as it is written, saved, refused
// ge:keywords test movie deck movie_play movie_seek movie_save reload refuses
// ge:skill movie console testing
// ge:test tests/movie_deck_test.cpp
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#include "capture/prores.hpp"
#include "check.hpp"
#include "movie/deck.hpp"
#include "movie/practice.hpp"

namespace mv = ge::movie;
namespace fs = std::filesystem;

namespace {

struct Game {
  fs::path at = fs::temp_directory_path() / "ge_movie_deck_test";
  ge::console::Console console;
  std::string said, no;
  int loads = 0, left = 0;
  std::unique_ptr<mv::MovieDeck> deck;

  Game() {
    fs::remove_all(at);
    fs::create_directories(at / "movies");
    console.set_sink([this](std::string_view line) { said += std::string(line) + "\n"; });
    remake(host());
  }
  mv::MovieHost host() {
    mv::MovieHost h;
    h.refuses = [this] { return no; };
    h.stage = [this](const mv::Script&, const mv::FilmFiles&, mv::Stage& s, std::string&) {
      if (loads++ == 0) return mv::MovieHost::Load::loading;  // a map takes a picture or two
      s = mv::practice_stage();
      return mv::MovieHost::Load::ready;
    };
    h.left = [this] { left++; };
    h.folder = [this] { return at; };
    h.hooks.draw = [](const mv::Moment&, ge::lab::Picture& p, std::string&) {
      std::ranges::fill(p.rgba, uint8_t(90));
      return true;
    };
    return h;
  }
  void remake(const mv::MovieHost& h) {
    deck.reset();
    deck = std::make_unique<mv::MovieDeck>(console, h);
  }
  ~Game() { fs::remove_all(at); }
  void film(const std::string& text, int age = 0) {
    std::ofstream(at / "movies/night.ges", std::ios::binary) << text;
    fs::last_write_time(at / "movies/night.ges",
                        fs::file_time_type::clock::now() + std::chrono::seconds(age));
  }
  void type(const std::string& line) { console.execute(line + "\n"); }
};

constexpr const char* kFilm =
    "map hall\nactor r figure guard at 100 200 0\ncamera c at 100 100 50 looks at r lens 35\nscene "
    "\"s\"\n"
    "  cut to c\n  wait 4\n";

}  // namespace

TEST(played_to_its_end) {
  Game g;
  g.film(kFilm);
  g.type("movie_play night");
  CHECK(g.deck->frame(0.1) == nullptr);  // the map loads
  const mv::Moment* m = g.deck->frame(0.1);
  CHECK(m && m->t == 0);
  m = g.deck->frame(0.1);
  CHECK(m && std::abs(m->t - 0.1) < 1e-9);
  g.type("movie_seek 3.5");
  m = g.deck->frame(0.1);
  CHECK(m && std::abs(m->t - 3.5) < 1e-9);
  g.type("movie_pause");
  g.deck->frame(0.1);
  m = g.deck->frame(0.1);
  CHECK(m && std::abs(m->t - 3.6) < 1e-9);
  g.type("movie_where");
  CHECK(g.said.find("c at 100 100 50") != g.said.npos);
  g.type("movie_pause");
  for (int i = 0; i < 8; i++) g.deck->frame(0.1);
  CHECK(!g.deck->playing() && g.left == 1);
}

TEST(it_follows_the_text_as_it_is_written) {
  Game g;
  g.film(kFilm);
  g.type("movie_play night");
  for (int i = 0; i < 5; i++) g.deck->frame(0.1);
  g.film(std::string(kFilm) + "  wait 5\n", 5);
  for (int i = 0; i < 6; i++) g.deck->frame(0.1);
  CHECK(g.deck->plan()->seconds > 8.9 && g.deck->at() > 0.8);
  g.film(std::string(kFilm) + "  r jumbles\n", 10);
  for (int i = 0; i < 6; i++) CHECK(g.deck->frame(0.1) != nullptr);
  CHECK(g.said.find("line 7") != g.said.npos);
  CHECK(g.deck->playing());
}

TEST(one_scene_over_and_over_stills_and_a_sheet) {
  Game g;
  g.film(std::string(kFilm) + "scene \"next\"\n  c pushes in 20 over 1\n  wait 1\n");
  g.type("movie_play night");
  g.type("movie_scene next");  // before it is staged
  g.deck->frame(0.1), g.deck->frame(0.1);
  for (int i = 0; i < 25; i++) {
    g.deck->frame(0.1);
    CHECK(g.deck->at() >= 4 && g.deck->at() <= 5);
  }
  g.type("movie_still 4.5 64x36");
  CHECK(fs::exists(g.at / "movies/stills/night-4.50.png"));
  g.type("movie_sheet scene next 3");
  for (int i = 0; i < 4; i++) g.deck->frame(0.1);
  CHECK(fs::exists(g.at / "movies/stills/night-scene-2-sheet.png"));
  CHECK(g.deck->playing());
  g.type("movie_scene elsewhere");
  CHECK(g.said.find("2 next") != g.said.npos);
  g.type("movie_scene 2 once");
  for (int i = 0; i < 15; i++) g.deck->frame(0.1);
  CHECK(!g.deck->playing());
}

TEST(asked_from_a_script_and_then_the_next_command) {
  Game g;
  g.film(kFilm);
  g.type("movie_has night");
  g.type("movie_then echo gone");
  for (int i = 0; i < 4; i++) g.deck->frame(0.1);
  CHECK(!g.deck->playing());
  CHECK(g.said.find("figure guard: ") != g.said.npos && g.said.find("gone") != g.said.npos);
  g.said.clear();
  g.film("demo first round.demo\nplayer ada \"Ada\"\nscene \"s\" from first 1 to 3\n");
  g.type("movie_has night caught");
  for (int i = 0; i < 4; i++) g.deck->frame(0.1);
  CHECK(g.said.find("demo first 0:04.50 Ada caught Bo at the door") != g.said.npos);
  CHECK(g.said.find("figure") == g.said.npos);
  g.film(kFilm, 2);
  g.type("movie_still night 0:02 320x180");
  for (int i = 0; i < 4; i++) g.deck->frame(0.1);
  CHECK(fs::exists(g.at / "movies/stills/night-2.00.png") && !g.deck->playing());
  // And in a script's next line, before the film it plays is up.
  g.type("movie_play night");
  g.type("movie_still 0:01 320x180");
  for (int i = 0; i < 4; i++) g.deck->frame(0.1);
  CHECK(fs::exists(g.at / "movies/stills/night-1.00.png") && g.deck->playing());
  g.type("movie_stop");
  g.type("movie_sheet night cuts");
  g.type("movie_then echo sheeted");
  for (int i = 0; i < 9; i++) g.deck->frame(0.1);
  CHECK(fs::exists(g.at / "movies/stills/night-sheet.png"));
  CHECK(g.said.find("sheeted") != g.said.npos && !g.deck->playing());
  g.type("movie_save night 64x36@10 scene s");
  for (int i = 0; i < 60; i++) g.deck->frame(0.1);
  CHECK(fs::exists(g.at / "movies/night.mp4"));
}

TEST(a_row_of_requests_is_done_one_after_the_other) {
  Game g;
  g.film(kFilm);
  fs::path folder;  // not known yet, as when a script runs before the game is loaded
  mv::MovieHost h = g.host();
  h.folder = [&] { return folder; };
  g.remake(h);
  g.type("movie_sheet night 2");
  g.type("movie_trace night");
  g.type("movie_has night figures");
  g.type("movie_then echo gone");
  g.deck->frame(0.1);
  CHECK(g.said.empty());
  folder = g.at;
  for (int i = 0; i < 60; i++) g.deck->frame(0.1);
  CHECK(fs::exists(g.at / "movies/stills/night-sheet.png"));
  CHECK(fs::exists(g.at / "movies/traces/night.tsv"));
  const size_t sheet = g.said.find("2 pictures: "), trace = g.said.find("Picture by picture: "),
               has = g.said.find("figure guard: "), gone = g.said.find("gone");
  CHECK(sheet < trace && trace < has && has < gone && gone != g.said.npos);
  g.said.clear();
  g.type("movie_has night walrus");
  for (int i = 0; i < 4; i++) g.deck->frame(0.1);
  CHECK(g.said.starts_with("Nothing here has walrus in its name. The kinds are figures, "));
}

TEST(it_waits_for_the_next_map_and_keeps_the_last_picture) {
  Game g;
  g.film("page \"a\"\n  wait 0.5\npage \"b\" with dissolve 1\n  wait 2\n");
  bool loaded = false;
  int kept = 0;
  mv::MovieHost h = g.host();
  h.ready = [&](const mv::Moment& m) { return m.t < 0.45 || loaded; };
  h.keep = [&](ge::ui::Image& i) {
    kept++;
    i = ge::ui::make_image(8, 8, {1, 1, 1, 1});
    return true;
  };
  g.remake(h);
  g.type("movie_play night");
  for (int i = 0; i < 12; i++) g.deck->frame(0.1);
  CHECK(g.deck->playing() && g.deck->at() < 0.55 && kept == 0);
  loaded = true;
  for (int i = 0; i < 6; i++) g.deck->frame(0.1);
  CHECK(kept == 1 && g.deck->at() > 0.9);  // once for the whole dissolve
}

TEST(a_kept_picture_waits_until_all_in_it_is_final) {
  Game g;
  g.film(kFilm);
  bool making = true;
  mv::MovieHost h = g.host();
  h.unfinished = [&](const mv::Moment&) { return making ? "textures are being enhanced" : ""; };
  g.remake(h);
  g.type("movie_play night");
  for (int i = 0; i < 6; i++) g.deck->frame(0.1);
  const double at = g.deck->at();
  CHECK(g.deck->playing() && at > 0.2);  // the film itself goes on
  g.type("movie_sheet 2");
  for (int i = 0; i < 6; i++) CHECK(g.deck->frame(0.1) != nullptr);
  CHECK(!fs::exists(g.at / "movies/stills/night-sheet.png"));
  const std::string told = "The pictures wait: textures are being enhanced.";
  CHECK(g.said.find(told) != g.said.npos && g.said.find(told) == g.said.rfind(told));
  making = false;
  for (int i = 0; i < 6; i++) g.deck->frame(0.1);
  CHECK(fs::exists(g.at / "movies/stills/night-sheet.png"));
}

TEST(a_damaged_pack_and_another_version_of_the_map_are_named) {
  Game g;
  std::string map = "hall, first";
  mv::MovieHost h = g.host();
  h.hooks.read = [&](const std::string& f, std::vector<uint8_t>& out) {
    if (f != "maps/hall.bsp") return false;
    out.assign(map.begin(), map.end());
    return true;
  };
  h.plays_on = [](const mv::Script&, const mv::FilmFiles&) {
    return std::vector<std::string>{"maps/hall.bsp"};
  };
  g.remake(h);
  g.film(kFilm);
  g.type("movie_pack night");
  const fs::path pack = g.at / "movies/night.gesz";
  CHECK(fs::exists(pack));
  const auto play = [&] {
    g.said.clear();
    g.loads = 0;
    g.type("movie_play night.gesz");
    for (int i = 0; i < 4; i++) g.deck->frame(0.02);
    CHECK(g.deck->playing());
  };
  play();
  CHECK(g.said.find("damaged") == std::string::npos && g.said.find("version") == std::string::npos);
  map = "hall, second";
  play();
  CHECK(g.said.find("another version of maps/hall.bsp") != std::string::npos);
  const auto raw = [](const std::string& s) { return std::vector<uint8_t>(s.begin(), s.end()); };
  const std::string zero(64, '0');
  const std::vector<uint8_t> zip = ge::vfs::write_stored_zip(
      {{"files.sha256", raw("# ge-film 1\n" + zero + "  night.ges\n" + zero + "  hm.wav\n")},
       {"night.ges", raw(kFilm)}});
  std::ofstream(pack, std::ios::binary) << std::string(zip.begin(), zip.end());
  play();
  CHECK(g.said.find("night.ges in night.gesz is damaged") != std::string::npos);
  CHECK(g.said.find("hm.wav is missing from night.gesz") != std::string::npos);
}

TEST(refused_where_it_may_not_play) {
  Game g;
  g.film(kFilm);
  g.no = "Films play on your own games only.";
  g.type("movie_play night");
  CHECK(g.deck->frame(0.1) == nullptr && g.loads == 0);
  CHECK(g.said.find("your own games") != g.said.npos);
  g.no.clear();
  g.type("movie_play night");
  g.deck->frame(0.1), g.deck->frame(0.1);
  CHECK(g.deck->playing());
  g.no = "Films play on your own games only.";
  CHECK(g.deck->frame(0.1) == nullptr && !g.deck->playing() && g.left == 1);
  g.no.clear();
  g.type("movie_play nowhere");
  CHECK(g.said.find("No film called nowhere") != g.said.npos);
}

TEST(saved_for_an_editor_never_over_another) {
  Game g;
  g.film(kFilm);
  std::ofstream(g.at / "movies/night.mov") << "mine";
  g.type("movie_save night editor 64x36@10 1 2");
  for (int i = 0; i < 20 && (i < 2 || g.deck->playing()); i++) g.deck->frame(0.1);
  CHECK(!g.deck->playing());
  CHECK(fs::file_size(g.at / "movies/night.mov") == 4);
  CHECK(fs::file_size(g.at / "movies/night-2.mov") > 5000);
  CHECK(g.said.find("Film saved: ") != g.said.npos);
  // Where ProRes is made, the system's own players can't open this one, and the save says so.
  CHECK((g.said.find("prores4444") != g.said.npos) == !ge::capture::prores_encoder_name().empty());
  g.type("movie_save night sideways");
  CHECK(g.said.find("sideways") != g.said.npos);
}

TEST(its_configs_a_scene_at_a_time_and_the_players_own_after) {
  Game g;
  const auto bright = [&] { return g.console.cvars().find("r_bright")->number; };
  g.console.cvars().add({.name = "r_bright", .fallback = "1", .flags = ge::console::kArchive});
  g.console.execute("r_bright 3\n");
  std::ofstream(g.at / "movies/look.cfg") << "r_bright 2\nbind x quit\n";
  std::ofstream(g.at / "movies/old.cfg") << "r_bright 0.5\n";
  g.film(
      "map hall\nconfig look.cfg\nactor r figure guard at 100 200 0\ncamera c at 100 100 50 looks "
      "at r\n"
      "scene \"now\"\n  cut to c\n  wait 1\nscene \"then\"\n  config old.cfg\n  wait 1\n"
      "scene \"now again\"\n  wait 1\n");
  g.type("movie_play night");
  CHECK(bright() == 2);  // before the map loads
  g.deck->frame(0.1), g.deck->frame(0.1);
  g.type("movie_seek 1.5");
  g.deck->frame(0.1);
  CHECK(bright() == 0.5);
  g.type("movie_seek 2.5");
  g.deck->frame(0.1);
  CHECK(bright() == 2);
  g.type("movie_stop");
  CHECK(bright() == 3);
  CHECK(g.said.find("left out") != g.said.npos && g.said.find("bind") != g.said.npos);
}

TEST(a_film_in_numbers) {
  Game g;
  g.film(kFilm);
  g.type("movie_trace night 1 2");
  g.type("movie_then echo after");
  for (int i = 0; i < 40; i++) g.deck->frame(1.0 / 60);
  CHECK(g.said.find("61 pictures, 1 models: nothing looks wrong.") != std::string::npos);
  CHECK(g.said.find("after") != std::string::npos && !g.deck->playing());
  std::ifstream in(g.at / "movies/traces/night.tsv");
  std::string line;
  int rows = 0;
  while (std::getline(in, line)) rows += !line.starts_with('#');
  CHECK(rows == 1 + 61 * 2);
}

TEST(a_film_from_above) {
  Game g;
  mv::MovieHost h = g.host();
  int asked = 0;
  h.above = [&](const mv::MapAsk& ask, ge::overview::Picture& out) {
    asked++;
    return mv::practice_above(ask, out);
  };
  g.remake(h);
  g.film(std::string(mv::practice_pages()));
  g.type("movie_map night");
  g.type("movie_then echo after");
  for (int i = 0; i < 2000 && g.said.find("after") == std::string::npos; i++)
    g.deck->frame(1.0 / 60);
  // The two scenes and the whole film; a page has no map.
  CHECK(asked == 3 && !g.deck->playing());
  for (const char* name : {"night-scene-3.png", "night-scene-5.png", "night.png"})
    CHECK_MSG(fs::exists(g.at / "movies/maps" / name), name);
  CHECK(!fs::exists(g.at / "movies/maps/night-scene-1.png"));
  // One scene of eight shots: the whole, and four shots each.
  std::string busy =
      "map hall\nactor r figure guard at 100 200 0\ncamera c at 40 40 60 looks at r\n"
      "camera d at 200 40 60 looks at r\nscene \"s\"\n";
  for (int i = 0; i < 4; i++) busy += "  cut to c\n  wait 0.3\n  cut to d\n  wait 0.3\n";
  g.film(busy);
  g.said.clear();
  g.type("movie_map night");
  g.type("movie_then echo after");
  for (int i = 0; i < 2000 && g.said.find("after") == std::string::npos; i++)
    g.deck->frame(1.0 / 60);
  CHECK(asked == 6);
  for (const char* name : {"night-scene-1-shots-1-4.png", "night-scene-1-shots-5-8.png"})
    CHECK_MSG(fs::exists(g.at / "movies/maps" / name), name);
}
