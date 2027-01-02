// games/shooters_edge/games/rtcw/client/rtcw_film.cpp: the campaign's character and a match's
// players read out of packs, each with the paces and clips of its files; a film's scene put into an
// empty level's frame: a walk, a shot and its strike in a wall or a body, a rocket on its way and
// its burst, a death; the weapon at the eyes the camera is; a figure of the other program left out.
//
// ge:summary Test: Wolfenstein's figures and shots of a film as the game's own scene shows them
// ge:keywords test rtcw film rtcw_film_cast figures weapons rocket blast death put-scene
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/client/rtcw_film.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "lab/png.hpp"
#include "rtcw_tape.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"
#include "vfs/zip.hpp"

namespace {

using namespace rtcw_tape;
using Vec = ge::shooter::Vec3f;

std::vector<uint8_t> bytes_of(const std::string& text) { return {text.begin(), text.end()}; }

constexpr const char* kTable =
    "VERSION 2 SKELETAL STARTANIMS\n"
    "rests 0 10 10 20 0\nstrolls 10 10 10 20 60\nruns 20 10 10 20 200\nguards 30 10 10 20 0\n"
    "fires 40 5 0 20 0\ndeath_1 50 20 0 20 0\nwaves 70 20 0 20 0\nfights 90 10 10 20 0\n"
    "ENDANIMS\n";
constexpr const char* kScript =
    "ANIMATIONS\n"
    "STATE RELAXED { idle { default { both rests\n} } walk { default { both strolls\n} } }\n"
    "STATE ALERT { idle { default { both guards\n} } walk { default { both strolls\n} }\n"
    "  run { default { both runs\n} } }\n"
    "STATE COMBAT { idle { default { both fights\n} } walk { default { both strolls\n} }\n"
    "  run { default { both runs\n} } }\n"
    "STATECHANGES\n"
    "EVENTS\nfireweapon { default { torso fires\n} }\n";

struct Cast {
  cl::FilmCast cast;
  std::vector<cl::FilmFigure> figures;
  std::vector<std::vector<cl::FilmClip>> clips;

  Cast() {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "ge_rtcw_film";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "main");
    const auto pack = [&root](const char* name, const std::vector<std::string>& folders,
                              const std::vector<std::string>& skins) {
      std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
      for (const std::string& f : folders) {
        files.emplace_back(f + "/wolfanim.cfg", bytes_of(kTable));
        files.emplace_back(f + "/wolfanim.script", bytes_of(kScript));
      }
      for (const std::string& s : skins) files.emplace_back(s, bytes_of("a,b\n"));
      CHECK(ge::lab::write_file((root / "main" / name).string(), ge::vfs::write_stored_zip(files)));
    };
    const std::string at = "models/players/";
    pack("pak0.pk3", {}, {"both.txt"});
    pack("sp_pak1.pk3", {at + "infantryss"},
         {at + "infantryss/body_winter.skin", at + "infantryss/head_hood.skin"});
    pack("mp_pak0.pk3", {at + "multi", at + "multi_axis"}, {});
    ge::classic::content::SearchPath files;
    std::string error;
    CHECK_MSG(ge::classic::content::open_game_dir(root.string(), "", files, error,
                                                  *ge::classic::content::find_profile("rtcw")),
              error);
    cl::rtcw_film_cast(cast);
    cast.read(files, figures, clips);
    std::filesystem::remove_all(root);
  }
  const cl::FilmFigure* figure(const std::string& name) const {
    const auto it = std::ranges::find(figures, name, &cl::FilmFigure::name);
    CHECK_MSG(it != figures.end(), name);
    return it != figures.end() ? &*it : nullptr;
  }
  int clip(const std::string& name) const {
    const auto it = std::ranges::find(clips[0], name, &cl::FilmClip::name);
    return static_cast<int>(it - clips[0].begin());
  }
  cl::FilmBody body(const std::string& who, int id, Vec at) const {
    cl::FilmBody b;
    b.id = b.slot = id;
    b.figure = figure(who);
    b.origin = at;
    return b;
  }
  // `film` put into `level`'s frame.
  const cl::RtcwScene& put(const cl::FilmScene& film, const cl::DemoState& level) {
    state = level;
    cast.put(film, state);
    return cl::rtcw_demo_view(state)->scene;
  }
  cl::DemoState state;
};

template <class R>
cl::DemoState empty_level(int protocol) {
  Tape<R> tape(protocol);
  tape.begin();
  tape.tick();
  Watch watch(std::move(tape.file));
  watch.next();
  return watch.demo.state;
}
cl::DemoState campaign() { return empty_level<cn::RtcwSpRecords>(49); }
cl::DemoState match() { return empty_level<cn::RtcwMpRecords>(60); }

int clip_of(int32_t anim) { return anim & ~int32_t{gc::kRtcwAnimToggle}; }

cl::FilmShown fired(const cl::FilmCast& cast, const char* gun, Vec from, Vec to, double age,
                    double flight) {
  cl::FilmShown w;
  w.shot = cast.shot(gun);
  CHECK(w.shot != nullptr);
  w.id = 3, w.by = 0, w.from = from, w.to = to, w.age_s = age, w.flight_s = flight;
  if (flight > 0) w.vel = (to - from) * static_cast<float>(1 / flight);
  w.at = from + w.vel * static_cast<float>(age);
  return w;
}

}  // namespace

TEST(both_programs_people_are_read_with_their_own_paces) {
  Cast c;
  CHECK(c.figures.size() == 9);  // one of the campaign's, and four classes a side
  const cl::FilmFigure* const ss = c.figure("infantryss");
  if (ss == nullptr) return;
  CHECK(ss->idle == "rests" && ss->upper_free);
  CHECK(static_cast<int>(ss->walk_frame) == c.clip("strolls"));
  CHECK(static_cast<int>(ss->run_frame) == c.clip("runs"));
  CHECK(ss->run > ss->walk && ss->walk > 0);
  CHECK(ss->lo.z == -24 && ss->hi.z == 48);  // as tall as in the game, so a page shows him whole
  CHECK(c.figure("axis_medic") != nullptr && c.figure("allied_lieutenant") != nullptr);
}

TEST(a_body_plays_what_its_script_says_of_how_it_goes) {
  Cast c;
  const cl::DemoState level = campaign();
  cl::FilmScene film;
  film.bodies = {c.body("infantryss", 0, {10, 20, 24})};
  cl::FilmBody& b = film.bodies[0];
  b.name = "Karl", b.look_yaw = 30, b.yaw = 90, b.look_pitch = 10;
  const auto now = [&]() -> const cl::RtcwSceneFigure& {
    const cl::RtcwScene& scene = c.put(film, level);
    CHECK(scene.figures.size() == 1);
    return scene.figures.at(0);
  };
  CHECK(clip_of(now().legs_anim) == c.clip("rests"));
  CHECK(c.state.names[0] == "Karl" && c.state.figure_keys[1] == "infantryss/winter/hood");
  CHECK(now().angles[0] == -10 && now().angles[1] == 30 && now().heading == 60);
  b.held = c.cast.shot("mp40");
  CHECK(clip_of(now().torso_anim) == c.clip("guards") && now().weapon == gc::kRtcwWeaponMp40);
  b.moving = true, b.legs = b.upper = c.clip("runs");
  CHECK(clip_of(now().legs_anim) == c.clip("runs"));
  // He shoots as he runs, and once more: the clip begins again.
  b.fires = 1, b.fired_s = 0.05;
  const int32_t first = now().torso_anim;
  CHECK(clip_of(first) == c.clip("fires") && clip_of(now().legs_anim) == c.clip("runs"));
  CHECK(now().events == 1);
  b.fires = 2;
  CHECK(now().torso_anim != first && clip_of(now().torso_anim) == c.clip("fires"));
  // The film's own word over that, on the upper body while he goes; a death is all of him.
  b.upper = c.clip("waves");
  CHECK(clip_of(now().torso_anim) == c.clip("waves") && clip_of(now().legs_anim) == c.clip("runs"));
  b.upper = c.clip("death_1");
  CHECK(clip_of(now().legs_anim) == c.clip("death_1") && now().dead && now().weapon == 0);
}

TEST(whoever_has_a_gun_in_the_game_has_it_in_a_film) {
  Cast c;
  CHECK(c.figure("infantryss")->holds == "mp40");
  CHECK(c.figure("axis_medic")->holds == "mp40" && c.figure("allied_medic")->holds == "thompson");
  // With nothing in his hands a match's player lets his arms hang; the campaign's stand at ease.
  for (const bool of_match : {false, true}) {
    const cl::DemoState level = of_match ? match() : campaign();
    cl::FilmScene film;
    film.bodies = {c.body(of_match ? "axis_soldier" : "infantryss", 0, {0, 0, 24})};
    const auto hangs = [&] {
      const auto& moved = c.put(film, level).figures.at(0).moved;
      return moved != nullptr && moved->arms_hang;
    };
    CHECK(hangs() == of_match);
    film.bodies[0].upper = c.clip("waves");  // his arms are told what to do
    CHECK(!hangs());
    film.bodies[0].upper = -1, film.bodies[0].held = c.cast.shot("mp40");
    CHECK(!hangs());
  }
}

TEST(a_pistol_is_kept_down_and_a_heavy_gun_up_before_the_first_shot) {
  Cast c;
  const cl::DemoState level = campaign();
  cl::FilmScene film;
  film.bodies = {c.body("infantryss", 0, {0, 0, 24})};
  cl::FilmBody& b = film.bodies[0];
  const auto stance = [&] { return clip_of(c.put(film, level).figures.at(0).torso_anim); };
  b.held = c.cast.shot("luger");
  CHECK(stance() == c.clip("rests"));
  b.fires = 1, b.fired_s = 2;
  CHECK(stance() == c.clip("fights"));
  b.fires = 0, b.fired_s = -1, b.held = c.cast.shot("flamethrower");
  CHECK(stance() == c.clip("fights"));
  b.held = c.cast.shot("mp40");
  CHECK(stance() == c.clip("guards"));
}

TEST(a_page_shows_the_films_own_and_says_who_they_are) {
  Cast c;
  const cl::DemoState level = campaign();
  cl::FilmScene film;
  film.bare = true;
  film.bodies = {c.body("infantryss", 0, {0, 0, 24}), c.body("infantryss", 1, {60, 0, 24})};
  film.bodies[1].figure = nullptr;  // a model file, which is nobody
  const cl::RtcwScene& scene = c.put(film, level);
  CHECK(scene.figures.size() == 1 && scene.models.empty() && scene.columns.empty());
  CHECK(scene.people.size() == 2 && scene.people[1] == c.state.figure_keys[1]);
}

TEST(a_film_turns_a_recordings_player_where_it_says_unless_he_lies_dead) {
  Cast c;
  const cl::DemoState level = match();
  cl::FilmScene film;
  film.bodies = {c.body("axis_soldier", 0, {0, 0, 24}), c.body("axis_soldier", 1, {90, 0, 24})};
  film.bodies[0].yaw = film.bodies[0].look_yaw = 10;
  film.bodies[1].upper = c.clip("death_1");
  const auto before = c.put(film, level);
  c.cast.face(c.state, 0, {25, -70, 0});
  c.cast.face(c.state, 1, {25, -70, 0});
  const cl::RtcwScene& after = cl::rtcw_demo_view(c.state)->scene;
  CHECK(after.figures.size() == 2);
  if (after.figures.size() != 2) return;
  CHECK(after.figures[0].angles[0] == 25 && after.figures[0].angles[1] == -70);
  CHECK(after.figures[0].heading == before.figures[0].heading);
  CHECK(after.figures[1].dead && after.figures[1].angles[1] == before.figures[1].angles[1]);
}

TEST(the_dead_fall_as_the_film_tells_in_the_pose_they_died_in_and_empty_handed) {
  Cast c;
  CHECK(c.figure("infantryss")->limp && c.figure("axis_medic")->gibs);
  for (const bool of_match : {false, true}) {
    const cl::DemoState level = of_match ? match() : campaign();
    cl::FilmScene film;
    film.bodies = {c.body(of_match ? "axis_soldier" : "infantryss", 2, {10, 20, 24})};
    cl::FilmBody& b = film.bodies[0];
    b.held = c.cast.shot("mp40");
    const int32_t stood = c.put(film, level).figures.at(0).legs_anim;
    b.death.since_s = 0.2, b.death.pose_s = 0.7;
    const cl::RtcwScene& limp = c.put(film, level);
    CHECK(limp.figures.size() == 1 && limp.hits.empty());
    const cl::RtcwSceneFigure& lies = limp.figures.at(0);
    CHECK(lies.death.since_s == 0.2 && !lies.dead);
    CHECK(lies.legs_anim == stood && lies.weapon == 0);
    b.death.gibbed = true;
    const cl::RtcwScene& torn = c.put(film, level);
    CHECK(torn.figures.size() == 1 && torn.figures.at(0).death.gibbed);
    CHECK(torn.hits.size() == 1);
    if (!torn.hits.empty())
      CHECK(torn.hits[0].kind == cl::RtcwHitKind::kInPieces && torn.hits[0].body == 2);
    b.death.since_s = 3;
    CHECK(c.put(film, level).hits.empty());  // what it was blown into is thrown once
  }
}

TEST(a_shot_strikes_the_wall_or_whoever_stands_there) {
  Cast c;
  for (const bool of_match : {false, true}) {
    const cl::DemoState level = of_match ? match() : campaign();
    const char* const who = of_match ? "axis_soldier" : "infantryss";
    cl::FilmScene film;
    film.bodies = {c.body(who, 0, {0, 0, 24}), c.body(who, 1, {400, 0, 24})};
    film.bodies[0].held = c.cast.shot("mp40");
    film.shown = {fired(c.cast, "mp40", {20, 0, 50}, {390, 0, 40}, 0.02, 0)};
    const cl::RtcwScene& scene = c.put(film, level);
    CHECK(scene.hits.size() == 1);
    if (scene.hits.empty()) continue;
    CHECK(scene.hits[0].kind == cl::RtcwHitKind::kInBody && scene.hits[0].body == 1);
    film.shown[0].to = {900, 0, 40};
    const cl::RtcwScene& past = c.put(film, level);
    CHECK(past.hits.size() == 1 && past.hits[0].kind == cl::RtcwHitKind::kRound);
    CHECK(past.hits[0].shooter == 0 && past.hits[0].way[0] < -0.9f);
    film.shown[0].age_s = 5;
    CHECK(c.put(film, level).hits.empty());  // told no longer
  }
}

TEST(a_rocket_flies_then_bursts) {
  Cast c;
  const cl::DemoState level = campaign();
  cl::FilmScene film;
  film.bodies = {c.body("infantryss", 0, {0, 0, 24})};
  film.shown = {fired(c.cast, "panzerfaust", {0, 0, 50}, {1000, 0, 50}, 0.25, 1)};
  const cl::RtcwScene& flies = c.put(film, level);
  CHECK(flies.models.size() == 1 && flies.models[0].flies && flies.hits.empty());
  if (!flies.models.empty()) CHECK(std::fabs(flies.models[0].origin[0] - 250) < 2);
  // On a way that bends it is where the film has it.
  film.shown[0].at = {240, 60, 80}, film.shown[0].vel = {0, 900, 0};
  const cl::RtcwScene& bent = c.put(film, level);
  CHECK(bent.models.size() == 1);
  if (!bent.models.empty())
    CHECK(bent.models[0].origin[1] == 60 && bent.models[0].axes[0][1] > 0.99f);
  film.shown[0].age_s = 1.1;
  const cl::RtcwScene& burst = c.put(film, level);
  CHECK(burst.models.empty() && burst.hits.size() == 1);
  if (!burst.hits.empty()) CHECK(burst.hits[0].kind == cl::RtcwHitKind::kRocket);
  // The same burst with nobody's rocket, and smoke that goes on for as long as it lasts.
  cl::FilmShown at;
  at.effect = c.cast.effect("dynamite"), at.id = 5, at.from = at.to = {5, 6, 7}, at.age_s = 0.1;
  film.shown = {at};
  const cl::RtcwScene& mine = c.put(film, level);
  CHECK(mine.hits.size() == 1 && mine.hits[0].kind == cl::RtcwHitKind::kDynamite);
  at.effect = c.cast.effect("smoke"), at.age_s = 2;
  film.shown = {at};
  CHECK(c.put(film, level).hits.size() >= 4);
}

TEST(the_eyes_the_camera_is_hold_the_weapon) {
  Cast c;
  const cl::DemoState level = match();
  cl::FilmScene film;
  film.bodies = {c.body("allied_soldier", 4, {0, 0, 24}), c.body("infantryss", 1, {90, 0, 24})};
  film.bodies[0].held = c.cast.shot("thompson");
  film.bodies[0].fires = 1, film.bodies[0].fired_s = 0.1;
  film.eyes = 4;
  const cl::RtcwScene& scene = c.put(film, level);
  CHECK(scene.figures.size() == 1);  // the campaign's soldier has no files on a match's map
  if (!scene.figures.empty()) CHECK(scene.figures[0].own && scene.figures[0].entity == 4);
  CHECK(scene.hand.shown && scene.hand.weapon == gc::kRtcwWeaponThompson);
  CHECK(scene.time_ms - scene.hand.shot_at_ms == 100);
  c.cast.outside(c.state);
  const cl::RtcwScene& seen = cl::rtcw_demo_view(c.state)->scene;
  CHECK(!seen.hand.shown && !seen.figures.empty() && !seen.figures[0].own);
}
