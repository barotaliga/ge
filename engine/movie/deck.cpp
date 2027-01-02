// The movie commands and a film played picture by picture (deck.hpp).
//
// ge:summary movie_play and the rest: staged, played, reloaded as it is written, saved, packed
// ge:keywords movie deck movie_play movie_save movie_seek reload staged
// ge:skill movie console
// ge:test tests/movie_deck_test.cpp
#include "movie/deck.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <utility>

#include "capture/phone.hpp"
#include "charset/charset.hpp"
#include "core/math.hpp"
#include "core/safe_path.hpp"
#include "lab/png.hpp"

namespace ge::movie {
namespace {

namespace fs = std::filesystem;

constexpr double kLookEvery = 0.5;  // seconds between two looks at the film's file

template <class... A>
std::string words(const char* format, A... a) {
  std::array<char, 300> out{};
  std::snprintf(out.data(), out.size(), format, a...);
  return out.data();
}

fs::path path_of(std::string_view s) { return {std::u8string(s.begin(), s.end())}; }
std::string words_of(const fs::path& p) {
  const auto s = p.u8string();
  return {s.begin(), s.end()};
}
std::string word(const console::Args& a, size_t i) {
  return i < a.words.size() ? a.words[i] : std::string();
}
constexpr size_t kMostListed = 24;

std::string clock(double t) {
  const int minutes = static_cast<int>(t) / 60;
  return words("%d:%05.2f", minutes, t - 60 * minutes);
}

}  // namespace

MovieDeck::MovieDeck(console::Console& console, MovieHost host)
    : console_(console), host_(std::move(host)), look_(console, host_.allows) {
  using console::Args;
  using console::Console;
  const auto add = [&](const char* name, const char* help, auto run) {
    console_.add_command(name, help, [this, run](Console&, const Args& a) {
      // A script's lines may come before the game has said where its films are.
      if (!host_.folder || !host_.folder().empty()) return run(a);
      next_.push_back([run, a] { run(a); });
    });
  };
  // What is made of a film one after the other: asked for while another is made, it comes after.
  const auto make = [&](const char* name, const char* help, auto run) {
    add(name, help, [this, run](const Args& a) {
      // `upright` may stand anywhere after the film's name, and is the film's, not the command's.
      Args b = a;
      const bool upright = std::erase(b.words, "upright") > 0;
      const auto go = [this, run, b, upright] {
        upright_ = upright;
        run(b);
      };
      if (!busy()) return go();
      next_.push_back(go);
    });
  };
  add("movie_play",
      "<file> [time] [upright]: plays a film of the movies folder. Save its text and it goes on "
      "from the same moment. upright: as it is for a phone.",
      [this](const Args& a) {
        Args b = a;
        upright_ = std::erase(b.words, "upright") > 0;
        play(b);
      });
  add("movie_stop", "Stops the film.", [this](const Args&) {
    next_.clear();
    if (phase_ == Phase::off) return console_.print("No film is playing.");
    end("Film stopped.");
  });
  add("movie_pause", "Holds the film where it is. Again: goes on.",
      [this](const Args&) { paused_ = !paused_; });
  add("movie_seek", "<time>: to a time of the film, as 2:05, or +5 and -5 from here.",
      [this](const Args& a) { seek(word(a, 1)); });
  add("movie_speed", "<n>: how fast the film plays, 1 as written.", [this](const Args& a) {
    const double n = std::atof(word(a, 1).c_str());
    if (n > 0 && n <= 16) speed_ = n;
    console_.print(words("The film plays at %g.", speed_));
  });
  add("movie_where", "The film's time and shot, and where the camera is, as a film writes it.",
      [this](const Args&) { where(); });
  make("movie_save",
       "<file> [upload|editor|prores] [size] [from] [to]: saves a film as an .mp4 to upload, "
       "or a lossless .mov for a video editor. Sizes: 720p30, 1080p60, 4k60, 2560x1440@30, and "
       "upright for Instagram, TikTok and YouTube Shorts.",
       [this](const Args& a) { save(a); });
  add("movie_pack", "<file>: the film with its voices, music and models as one .gesz to pass on.",
      [this](const Args& a) { pack(word(a, 1)); });
  add("movie_scene",
      "<scene> [once]: plays one scene over and over, by name or number, while its "
      "lines are changed. all: the whole film again.",
      [this](const Args& a) { scene(a); });
  make("movie_still", "[film] [time] [size]: a picture of the film as it is now, or at a time.",
       [this](const Args& a) { still_of(a); });
  make("movie_sheet",
       "[film] [scene <scene>] [cuts|<n>]: many small pictures on one, each with its "
       "scene, time and camera. cuts: one at every cut and camera move.",
       [this](const Args& a) { sheet(a); });
  make("movie_trace",
       "[film] [scene <scene>] [from] [to]: where the camera and every model are, picture by "
       "picture, in a file, and what looks wrong: shakes, jerks, walls, sliding feet.",
       [this](const Args& a) { trace(a); });
  make(
      "movie_map",
      "[film] [scene <s>]: the map from above and from the side, with everyone's way, the camera's "
      "and where it looks, and the times; a picture a scene and one of the whole film.",
      [this](const Args& a) { map(a); });
  make("movie_has",
       "<file> [word]: what the game has for the film: figures and their animations, effects, "
       "things to hold, fonts, maps, models, sounds, and who is in its recordings and what "
       "happened when. A word keeps the lines with it.",
       [this](const Args& a) {
         if (!word(a, 1).empty()) {
           begin(a, word(a, 1));
           has_asked_ = close_after_ = phase_ == Phase::loading;
           has_about_ = word(a, 2);
         } else if (plan_) {
           has("");
         } else {
           console_.print("Say which film.");
         }
       });
  add("movie_then", "<command>: runs it once the film, the video or the sheet is done.",
      [this](const Args& a) {
        then_.clear();
        for (size_t i = 1; i < a.words.size(); i++) then_ += (i > 1 ? " " : "") + a.words[i];
        if (phase_ == Phase::off && next_.empty()) done();
      });
  add("movie_list", "The films in the movies folder.", [this](const Args&) { list(); });
}

MovieDeck::~MovieDeck() {
  // Whoever renders the synth has stopped by now, or outlives nothing of ours: let go at once.
  if (track_) track_->silence(stems());
}

fs::path MovieDeck::find(const std::string& name) const {
  const fs::path folder = host_.folder() / "movies";
  std::error_code ec;
  for (const std::string_view ending : {std::string_view(), kScriptEnding, kPackEnding}) {
    fs::path f = path_of(name + std::string(ending));
    if (core::stays_inside(name) && fs::is_regular_file(folder / f, ec)) return folder / f;
    if (fs::is_regular_file(f, ec)) return f;
  }
  return {};
}

void MovieDeck::play(const console::Args& a) {
  const std::string name = word(a, 1);
  if (name.empty()) return list();
  if (const std::string why = host_.refuses ? host_.refuses() : ""; !why.empty())
    return console_.print(why);
  const fs::path f = find(name);
  if (f.empty())
    return console_.print("No film called " + name + ". movie_list shows the ones there are.");
  FilmFiles files;
  std::string error;
  if (!files.open(f, error)) return console_.print("The film cannot be opened: " + error + ".");
  Script script;
  std::vector<Problem> problems;
  if (!read_script(files.text(), script, problems, upright_))
    return console_.print(words_of(f.filename()) + " cannot play yet:\n" + problem_text(problems));
  const PackCheck check = files.check();
  for (const std::string& m : check.damaged)
    console_.print(m + " in " + words_of(f.filename()) + " is damaged. Get the film again.");
  for (const std::string& m : check.missing)
    console_.print(m + " is missing from " + words_of(f.filename()) + ". Get the film again.");
  if (phase_ != Phase::off) {
    starting_ = true;
    end("");
    starting_ = false;
  }
  files_ = std::move(files);
  file_ = f;
  script_ = std::move(script);
  scene_.clear(), save_scene_.clear();
  still_asked_ = {};
  sheet_asked_ = has_asked_ = close_after_ = save_asked_ = trace_asked_ = map_asked_ = once_ =
      false;
  at_ = std::max(0.0, word(a, 2).empty() ? 0.0 : read_time(word(a, 2)));
  speed_ = 1;
  paused_ = false;
  phase_ = Phase::loading;
  read_look();
}

void MovieDeck::read_look() {
  look_.prepare(script_, [this](const std::string& f, std::vector<uint8_t>& out) {
    return files_.read(f, out) || (host_.hooks.read && host_.hooks.read(f, out));
  });
  for (const std::string& r : look_.refused()) console_.print(r + ".");
  look_.wear(0);
}

void MovieDeck::seek(const std::string& to) {
  if (phase_ != Phase::playing) return console_.print("No film is playing.");
  const bool on = to.starts_with('+'), back = to.starts_with('-');
  const double t = read_time(std::string_view(to).substr(on || back ? 1 : 0));
  if (t < 0) return console_.print("Say when, as 2:05, +5 or -5.");
  at_ = core::clamp(on ? at_ + t : back ? at_ - t : t, 0, plan_->seconds);
}

void MovieDeck::where() {
  if (phase_ != Phase::playing) return console_.print("No film is playing.");
  const Vec3 eye = to_file(plan_->stage.axes, now_.pose.eye);
  if (now_.camera < 0 && now_.eyes < 0)
    return console_.print(
        words("%s of %s, a page", clock(at_).c_str(), clock(plan_->seconds).c_str()));
  const std::string camera = now_.camera < 0
                                 ? "the eyes of " + plan_->actors[size_t(now_.eyes)].name
                                 : plan_->cameras[size_t(now_.camera)].name;
  console_.print(words("%s of %s, %s at %.0f %.0f %.0f facing %.0f tilt %.0f lens %.0f",
                       clock(at_).c_str(), clock(plan_->seconds).c_str(), camera.c_str(), eye.x,
                       eye.y, eye.z, degrees_of(plan_->stage.axes, now_.pose.yaw),
                       now_.pose.pitch * 180 / core::kPi, now_.lens.mm));
}

void MovieDeck::list() {
  std::error_code ec;
  std::vector<std::string> names;
  for (const auto& e : fs::directory_iterator(host_.folder() / "movies", ec)) {
    const std::string ending = words_of(e.path().extension());
    if (ending == kScriptEnding || ending == kPackEnding)
      names.push_back(words_of(e.path().filename()));
  }
  std::ranges::sort(names);
  if (names.empty())
    return console_.print("No films yet. They go in " + words_of(host_.folder() / "movies") + ".");
  for (const std::string& n : names) console_.print(n);
}

void MovieDeck::pack(const std::string& name) {
  const fs::path f = name.empty() ? file_ : find(name);
  if (f.empty()) return console_.print("Say which film to pack.");
  fs::path out = f;
  out.replace_extension(path_of(kPackEnding));
  Packed p;
  std::string error;
  std::vector<std::string> maps;
  if (host_.plays_on) {
    FilmFiles film;
    Script script;
    std::vector<Problem> problems;
    if (film.open(f, error) && read_script(film.text(), script, problems))
      maps = host_.plays_on(script, film);
  }
  if (!pack_film(f, out, p, error, host_.hooks.read, maps))
    return console_.print("Not packed: " + error + ".");
  console_.print(words("Packed %zu files, %.1f MB: ", p.files.size(), double(p.bytes) / 1e6) +
                 words_of(out));
  for (const std::string& own : p.own_files)
    console_.print(own + " is the game's own, or missing beside the film: left out.");
}

void MovieDeck::save(const console::Args& a) {
  if (save_) return console_.print("A film is being saved. movie_stop ends it.");
  FilmOptions o;
  if (upright_) read_film_size("upright", o);
  std::vector<double> times;
  std::string scene;
  for (size_t i = 2; i < a.words.size(); i++) {
    const std::string& w = a.words[i];
    if (w == "scene" && i + 1 < a.words.size())
      scene = a.words[++i];
    else if (read_film_kind(w, o) || read_film_size(w, o))
      continue;
    else if (const double t = read_time(w); t >= 0)
      times.push_back(t);
    else
      return console_.print("Not a size, a time, upload, editor or prores: " + w + ".");
  }
  if (o.prores && capture::prores_encoder_name().empty())
    return console_.print("ProRes can only be made on a Mac. movie_save " + word(a, 1) +
                          " editor makes a lossless film.");
  if (!times.empty()) o.from = times[0];
  if (times.size() > 1) o.to = times[1];
  upright_ = o.upright();
  begin(a, word(a, 1));
  if (phase_ != Phase::loading) return;
  save_scene_ = scene;
  save_as_ = std::move(o);
  save_asked_ = true;
}

void MovieDeck::begin(const console::Args& a, const std::string& film) {
  console::Args asked;
  asked.words = {"movie_play", film};
  asked.source = a.source;
  play(asked);
}

FilmHooks MovieDeck::hooks() const {
  FilmHooks h = host_.hooks;
  h.read = [this](const std::string& f, std::vector<uint8_t>& out) {
    return files_.read(f, out) || (host_.hooks.read && host_.hooks.read(f, out));
  };
  return h;
}

// Never over one there already.
fs::path MovieDeck::free_name(const std::string& folder, const std::string& name,
                              const char* ending) const {
  std::error_code ec;
  const fs::path at = host_.folder() / path_of(folder);
  fs::create_directories(at, ec);
  fs::path out = at / path_of(name + ending);
  for (int n = 2; fs::exists(out, ec); n++)
    out = at / path_of(name + "-" + std::to_string(n) + ending);
  return out;
}

void MovieDeck::scene(const console::Args& a) {
  const std::string name = word(a, 1);
  if (phase_ == Phase::off) return console_.print("No film is playing.");
  if (name == "all" || name.empty()) {
    scene_.clear();
    return console_.print(name.empty() ? "Say which scene, by name or number, or all."
                                       : "The whole film plays.");
  }
  if (plan_) {
    const int n = scene_named(*plan_, name);
    if (n < 0) {
      std::string all = "No scene called " + name + ". They are:";
      for (size_t i = 0; i < plan_->scenes.size(); i++)
        all += "\n" + std::to_string(i + 1) + " " + plan_->scenes[i].name;
      return console_.print(all);
    }
    at_ = span_of(*plan_, n).from_s;
  }
  scene_ = name;
  once_ = word(a, 2) == "once";
  paused_ = false;
}

void MovieDeck::still_of(const console::Args& a) {
  if (save_ || sheet_) return console_.print("The film is busy being saved.");
  FilmOptions size;
  if (script_.upright) read_film_size("upright", size);
  double t = at_;
  for (size_t i = 1; i < a.words.size(); i++) {
    if (read_film_size(a.words[i], size)) continue;
    const double said = read_time(a.words[i]);
    if (said >= 0) {
      t = said;
      continue;
    }
    if (i > 1) return console_.print("Not a time or a size: " + a.words[i] + ".");
    // Of a film by name: taken once it is up, and the film is over.
    begin(a, a.words[i]);
    if (phase_ != Phase::loading) return;
    close_after_ = true;
    still_asked_ = a;
    still_asked_.words.erase(still_asked_.words.begin() + 1);
    return;
  }
  if (phase_ == Phase::loading) {
    still_asked_ = a;
    return;
  }
  if (phase_ != Phase::playing) return console_.print("No film is playing.");
  t = std::min(t, plan_->seconds);
  look_.wear(size_t(scene_at(*plan_, t)));
  lab::Picture p;
  std::string error;
  const std::string name = files_.name() + words("-%.2f", t);
  const std::string out = words_of(free_name("movies/stills", name, ".png"));
  if (!still(*plan_, t, hooks(), &art_, size.width, size.height, p, error))
    console_.print("No picture: " + error + ".");
  else if (!lab::write_png(out, p))
    console_.print("The picture cannot be written: " + out);
  else
    console_.print(where_text(*plan_, t) + ": " + out);
}

void MovieDeck::sheet(const console::Args& a) {
  if (save_ || sheet_ || map_) return console_.print("The film is busy being saved.");
  std::string film, of;
  Look look;
  bool said = false;
  for (size_t i = 1; i < a.words.size(); i++) {
    const std::string& w = a.words[i];
    if (w == "scene" && i + 1 < a.words.size())
      of = a.words[++i];
    else if (w == "cuts")
      look.at = Look::At::cuts, said = true;
    else if (i > 1 || phase_ == Phase::playing) {
      const int n = std::atoi(w.c_str());
      if (n > 0)
        look.count = n, said = true;
      else if (i == 1)
        film = w;
      else
        return console_.print("Not a number of pictures, cuts or a scene: " + w + ".");
    } else {
      film = w;
    }
  }
  if (!said && of.empty()) look.at = Look::At::cuts;
  if (!film.empty()) {
    begin(a, film);
    if (phase_ != Phase::loading) return;
    close_after_ = true;
  } else if (phase_ != Phase::playing) {
    return console_.print("Say which film.");
  }
  sheet_scene_ = of;
  sheet_look_ = look;
  sheet_asked_ = true;
}

// One picture of the sheet a frame.
void MovieDeck::take_sheet() {
  std::string error;
  if (sheet_asked_) {
    sheet_asked_ = false;
    const int n = sheet_scene_.empty() ? -1 : scene_named(*plan_, sheet_scene_);
    if (n < 0 && !sheet_scene_.empty()) {
      console_.print("No scene called " + sheet_scene_ + ".");
      return;
    }
    sheet_ =
        std::make_unique<Sheet>(*plan_, &art_, times_of(*plan_, span_of(*plan_, n), sheet_look_));
  }
  look_.wear(size_t(scene_at(*plan_, sheet_->time())));
  if (!sheet_->next(hooks(), error)) {
    console_.print("No sheet: " + error + ".");
    sheet_.reset();
    return;
  }
  if (!sheet_->finished()) return;
  const std::string out = words_of(
      free_name("movies/stills",
                files_.name() +
                    (sheet_scene_.empty()
                         ? ""
                         : "-scene-" + std::to_string(scene_named(*plan_, sheet_scene_) + 1)) +
                    "-sheet",
                ".png"));
  if (lab::write_png(out, sheet_->picture()))
    console_.print(words("%zu pictures: ", sheet_->size()) + out);
  else
    console_.print("The sheet cannot be written: " + out);
  sheet_.reset();
}

void MovieDeck::trace(const console::Args& a) {
  if (save_ || sheet_ || trace_ || map_) return console_.print("The film is busy.");
  std::string film, of;
  std::vector<double> times;
  for (size_t i = 1; i < a.words.size(); i++) {
    const std::string& w = a.words[i];
    if (w == "scene" && i + 1 < a.words.size())
      of = a.words[++i];
    else if (const double t = read_time(w); t >= 0)
      times.push_back(t);
    else if (i == 1)
      film = w;
    else
      return console_.print("Not a time or a scene: " + w + ".");
  }
  if (!film.empty()) {
    begin(a, film);
    if (phase_ != Phase::loading) return;
    close_after_ = true;
  } else if (phase_ != Phase::playing) {
    return console_.print("Say which film.");
  }
  trace_scene_ = of;
  trace_times_ = std::move(times);
  trace_asked_ = true;
}

// Several pictures of it a frame: nothing is drawn for them.
void MovieDeck::take_trace() {
  if (trace_asked_) {
    trace_asked_ = false;
    const int n = trace_scene_.empty() ? -1 : scene_named(*plan_, trace_scene_);
    if (n < 0 && !trace_scene_.empty())
      return console_.print("No scene called " + trace_scene_ + ".");
    Span span = span_of(*plan_, n);
    if (!trace_times_.empty()) span.from_s = trace_times_[0];
    if (trace_times_.size() > 1) span.to_s = trace_times_[1];
    trace_ = std::make_unique<Trace>(*plan_, span.from_s, span.to_s, host_.drawn);
  }
  for (int i = 0; i < 8 && !trace_->finished(); i++) {
    // A map it comes to is loaded first, as for a picture.
    if (host_.ready && !host_.ready(moment_at(*plan_, trace_->time()))) return;
    trace_->next();
  }
  if (!trace_->finished()) return;
  const std::string out = words_of(free_name("movies/traces", files_.name(), ".tsv"));
  const std::string text = trace_->text();
  if (std::ofstream(path_of(out), std::ios::binary) << text)
    console_.print(trace_->summary() + "\nPicture by picture: " + out);
  else
    console_.print(trace_->summary() + "\nThe file cannot be written: " + out);
  trace_.reset();
}

void MovieDeck::map(const console::Args& a) {
  if (save_ || sheet_ || trace_ || map_) return console_.print("The film is busy.");
  std::string film, of;
  for (size_t i = 1; i < a.words.size(); i++) {
    const std::string& w = a.words[i];
    if (w == "scene" && i + 1 < a.words.size())
      of = a.words[++i];
    else if (i == 1)
      film = w;
    else
      return console_.print("Not a scene: " + w + ".");
  }
  if (!film.empty()) {
    begin(a, film);
    if (phase_ != Phase::loading) return;
    close_after_ = true;
  } else if (phase_ != Phase::playing) {
    return console_.print("Say which film.");
  }
  map_scene_ = of;
  map_asked_ = true;
}

// A stretch of the film a frame, then a picture.
void MovieDeck::take_map() {
  if (map_asked_) {
    map_asked_ = false;
    const int n = map_scene_.empty() ? -1 : scene_named(*plan_, map_scene_);
    if (n < 0 && !map_scene_.empty()) return console_.print("No scene called " + map_scene_ + ".");
    map_left_.clear();
    const auto scene = [&](int i, bool whole) {
      const std::string title = std::to_string(i + 1) + "  " + plan_->scenes[size_t(i)].name,
                        name = "-scene-" + std::to_string(i + 1);
      const Span span = span_of(*plan_, i);
      if (whole) map_left_.push_back({span, title, name});
      for (const ShotsSpan& s : by_shots(*plan_, span)) {
        const std::string from = std::to_string(s.first), to = std::to_string(s.last);
        std::string says = title, file = name;
        says.append(", shots ").append(from).append(" to ").append(to);
        file.append("-shots-").append(from).append("-").append(to);
        map_left_.push_back({s.span, says, file});
      }
    };
    const int scenes = static_cast<int>(plan_->scenes.size());
    if (n >= 0) {
      scene(n, true);
    } else {
      for (int i = 0; i < scenes; i++)
        if (!plan_->page(plan_->scenes[size_t(i)].from_s)) scene(i, scenes > 1);
      map_left_.push_back({span_of(*plan_, -1),
                           plan_->script.title.empty() ? files_.name() : plan_->script.title, ""});
    }
    std::ranges::reverse(map_left_);
  }
  if (!map_) {
    if (map_left_.empty()) return;
    const MapPart& p = map_left_.back();
    map_ = std::make_unique<FilmMap>(*plan_, p.span, p.title, host_.drawn, host_.above);
  }
  for (int i = 0; i < 8 && !map_->finished(); i++) {
    if (host_.ready && !host_.ready(moment_at(*plan_, map_->time()))) return;
    const size_t had = map_->pictures();
    map_->next();
    if (map_->pictures() != had) break;
  }
  if (!map_->finished()) return;
  for (size_t i = 0; i < map_->pictures(); i++) {
    const std::string out =
        words_of(free_name("movies/maps", files_.name() + map_left_.back().name, ".png"));
    console_.print((lab::write_png(out, map_->picture(i)) ? "From above: "
                                                          : "The picture cannot be written: ") +
                   out);
  }
  if (map_->pictures() == 0) console_.print("Nothing goes on on a map there: it is all pages.");
  map_.reset();
  map_left_.pop_back();
}

void MovieDeck::has(const std::string& about) const {
  const Stage& s = plan_->stage;
  const auto lower = [](std::string t) {
    for (char& c : t)
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return t;
  };
  std::string wanted = lower(about);
  if (wanted == "hold" || wanted == "holds") wanted = "thing";
  // A kind may be asked for as one or as many.
  for (const char* kind : {"figure", "effect", "thing", "font", "map", "model", "sound", "demo"})
    if (wanted == std::string(kind) + "s") wanted = kind;
  bool any = false;
  const auto say = [&](const std::string& line) {
    if (!wanted.empty() && lower(line).find(wanted) == line.npos) return;
    any = true;
    console_.print(line);
  };
  for (const Figure& f : s.figures) {
    std::string line = "figure " + f.name + ":";
    for (const Clip& c : f.clips) line += " " + c.name + words("(%.1fs)", c.seconds);
    if (f.face) line += "; a face that moves (smiles, blinks)";
    if (f.limbs) line += "; limbs that bend";
    say(line);
  }
  // Many of a kind are counted until they are asked for.
  const auto each = [&](const char* kind, const std::vector<std::string>& all) {
    if (wanted.empty() && all.size() > kMostListed)
      return console_.print(std::string(kind) + ": " + std::to_string(all.size()) +
                            " of them; movie_has " + files_.name() + " " + kind +
                            " lists them, or any word in their names");
    for (const std::string& one : all) say(std::string(kind) + " " + one);
  };
  std::vector<std::string> effects, fonts;
  for (const Effect& e : s.effects) effects.push_back(e.name + words(" (%.1fs)", e.seconds));
  for (const charset::FontInfo& f : charset::fonts()) fonts.emplace_back(f.name);
  each("effect", effects);
  each("thing", s.things);
  each("font", fonts);
  each("map", s.maps);
  each("model", s.models);
  each("sound", s.sounds);
  for (const Footage& f : plan_->footage) {
    const std::string demo = "demo " + f.name;
    say(demo + ": " + f.map + ", " + clock(f.seconds));
    for (const FootagePlayer& p : f.players) {
      // When each life began and ended, for a scene to be cut round.
      std::string lives;
      const Taken* last = nullptr;
      for (const Taken& k : p.frames) {
        if (k.there != (last && last->there))
          lives += k.there ? " " + clock(k.at_s) + " to" : " " + clock(k.at_s) + ",";
        last = &k;
      }
      say(demo + ": " + p.name + ", alive" + (lives.empty() ? " never" : lives));
    }
    for (const FootageEvent& h : f.events) say(demo + " " + clock(h.at_s) + " " + h.what);
  }
  if (!wanted.empty() && !any)
    console_.print("Nothing here has " + about +
                   " in its name. The kinds are figures, effects, things (to hold), fonts, maps, "
                   "models, sounds and demos.");
}

bool MovieDeck::busy() const {
  return save_ || sheet_ || trace_ || map_ || !map_left_.empty() || save_asked_ || sheet_asked_ ||
         !still_asked_.words.empty() || trace_asked_ || map_asked_ || has_asked_;
}

// The next of what was asked for in a row, once the one before it is done.
void MovieDeck::go_on() {
  if (next_.empty() || busy() || (host_.folder && host_.folder().empty())) return;
  const std::function<void()> run = std::move(next_.front());
  next_.erase(next_.begin());
  run();
  if (next_.empty() && phase_ == Phase::off) done();
}

void MovieDeck::done() {
  if (then_.empty()) return;
  const std::string command = std::exchange(then_, "") + "\n";
  console_.execute(command);
}

void MovieDeck::let_go() {
  sheet_.reset();
  trace_.reset();
  map_.reset();
  map_left_.clear();
  if (track_) {
    track_->silence(stems());
    kept_.push_back({std::move(plan_), std::move(track_)});
  }
  plan_.reset();
}

void MovieDeck::end(const std::string& why) {
  if (save_) {
    std::string error;
    const bool whole = save_->finished();
    if (!save_->close(error))
      console_.print("The film was not saved: " + error + ".");
    else
      console_.print((whole ? "Film saved: " : "Film saved up to where it was stopped: ") +
                     save_as_.file);
    if (error.empty() && save_as_.kind == FilmKind::upload && !save_->plays_anywhere()) {
      const std::string& f = save_as_.file;
      const std::string phone = f.substr(0, f.size() - 4) + "-phone.mp4";
      console_.print("ffmpeg makes one that every phone plays" +
                     std::string(script_.upright ? " and Instagram and TikTok take" : "") +
                     ":\nffmpeg -i \"" + f +
                     "\" -c:v libx264 -crf 18 -maxrate 24M -bufsize 48M -pix_fmt yuv420p -c:a aac "
                     "-b:a 320k -movflags +faststart \"" +
                     phone + "\"");
    }
    if (error.empty() && save_as_.kind == FilmKind::editor && !save_as_.prores &&
        !capture::prores_encoder_name().empty())
      console_.print(
          "QuickTime Player and Quick Look can't open a lossless film. prores4444 "
          "makes one that they and every editor on a Mac can.");
    save_.reset();
  }
  still_asked_ = {};
  save_asked_ = sheet_asked_ = has_asked_ = trace_asked_ = map_asked_ = false;
  phase_ = Phase::off;
  let_go();
  look_.take_off();
  if (!why.empty()) console_.print(why);
  if (host_.left) host_.left();
  if (!starting_ && next_.empty()) done();
}

void MovieDeck::close() {
  if (phase_ != Phase::off) end("");
}

void MovieDeck::stage() {
  Stage stage;
  std::string why;
  switch (host_.stage(script_, files_, stage, why)) {
    case MovieHost::Load::loading:
      return;
    case MovieHost::Load::failed:
      return end("The film cannot play: " + why);
    case MovieHost::Load::ready:
      break;
  }
  const ReadFile read = [this](const std::string& f, std::vector<uint8_t>& out) {
    return files_.read(f, out) || (host_.hooks.read && host_.hooks.read(f, out));
  };
  if (!plan_)  // once a film, now that its game is loaded
    for (const std::string& own : files_.differing(host_.hooks.read))
      console_.print("This film was made with another version of " + own +
                     " than yours, so it may not look as it was meant to.");
  if (!stage.sound_length)
    stage.sound_length = [read](std::string_view file, Loudness* loudness) {
      std::vector<uint8_t> bytes;
      SoundFile sound;
      std::string error;
      const std::string name(file);
      if (!read(name, bytes)) return -1.0;
      if (!loudness) return sound_seconds(bytes, name);
      if (!read_sound(bytes, name, sound, error)) return -1.0;
      *loudness = loudness_of(sound);
      return sound.seconds();
    };
  if (!stage.text)
    stage.text = [read](const std::string& file, std::string& text) {
      std::vector<uint8_t> bytes;
      if (!read(file, bytes)) return false;
      text.assign(bytes.begin(), bytes.end());
      return true;
    };
  auto plan = std::make_unique<Plan>();
  std::vector<Problem> problems;
  const bool plays = make_plan(script_, std::move(stage), *plan, problems);
  if (!problems.empty()) console_.print(problem_text(problems));
  if (!plays) {
    if (!plan_) return end("The film cannot play yet.");
    phase_ = Phase::playing;  // the last good one stays
    return;
  }
  let_go();
  plan_ = std::move(plan);
  at_ = std::min(at_, plan_->seconds);
  phase_ = Phase::playing;
  if (host_.to_game) host_.to_game();
  held_ = {};
  shown_ = false;
  art_.load(plan_->script, read, host_.hooks.letters);
  if (!save_asked_) {
    for (const std::string& m : art_.missing()) console_.print("Not shown: " + m + ".");
    track_ = std::make_unique<Soundtrack>(*plan_, read);
    for (const std::string& m : track_->missing()) console_.print("No sound, " + m + ".");
    return;
  }
  save_asked_ = false;
  if (!save_scene_.empty()) {
    const int n = scene_named(*plan_, save_scene_);
    if (n < 0) return end("No scene called " + save_scene_ + ".");
    save_as_.from = span_of(*plan_, n).from_s;
    save_as_.to = span_of(*plan_, n).to_s;
  }
  const char* ending = save_as_.kind == FilmKind::editor ? ".mov" : ".mp4";
  save_as_.file = words_of(free_name("movies", files_.name(), ending));
  auto save = std::make_unique<SaveFilm>();
  std::string error;
  if (!save->open(*plan_, save_as_, hooks(), error))
    return end("The film was not saved: " + error + ".");
  for (const std::string& m : save->missing()) console_.print("Missing: " + m + ".");
  console_.print(words("Saving %lld pictures of %dx%d, about %.1f GB. movie_stop ends it.",
                       static_cast<long long>(save->frames()), save_as_.width, save_as_.height,
                       double(save->expected_bytes()) / 1e9));
  if (save_as_.kind == FilmKind::upload && !save->plays_anywhere())
    console_.print(
        "This computer has no encoder for the kind of film every phone plays (H.264 with AAC). A "
        "video site takes this one; some phones and players cannot open it.");
  if (const std::string long_by = capture::phone_limits(save->seconds());
      script_.upright && !long_by.empty())
    console_.print(long_by);
  save_ = std::move(save);
}

// A picture that is kept is taken once all in it is as it will stay; the game goes on drawing the
// moment meanwhile, so that it gets there.
bool MovieDeck::waits_for_pictures() {
  const bool keeps = save_ || sheet_asked_ || sheet_ || !still_asked_.words.empty();
  if (!keeps || !host_.unfinished) return false;
  double t = save_    ? save_as_.from + static_cast<double>(save_->frame()) / save_as_.fps
             : sheet_ ? sheet_->time()
                      : at_;
  for (const std::string& w : still_asked_.words)
    if (const double said = read_time(w); said >= 0) t = said;
  Moment next = moment_at(*plan_, std::min(t, plan_->seconds));
  const std::string why = host_.unfinished(next);
  if (why.empty()) {
    waits_told_ = false;
    return false;
  }
  if (!waits_told_) console_.print("The pictures wait: " + why + ".");
  waits_told_ = true;
  if (track_) track_->silence(stems());
  now_ = std::move(next);
  return true;
}

const Moment* MovieDeck::frame(double dt) {
  std::erase_if(kept_, [&](const Kept& k) { return !k.track->reads(stems()); });
  go_on();
  if (phase_ == Phase::off) return nullptr;
  if (const std::string why = host_.refuses ? host_.refuses() : ""; !why.empty()) {
    end(why);
    return nullptr;
  }
  if (phase_ == Phase::loading) stage();
  if (phase_ != Phase::playing) return plan_ ? &now_ : nullptr;
  if (waits_for_pictures()) return &now_;
  if (save_) {
    std::string error;
    at_ = save_as_.from + static_cast<double>(save_->frame()) / save_as_.fps;
    now_ = moment_at(*plan_, std::min(at_, plan_->seconds));
    look_.wear(size_t(scene_at(*plan_, at_)));
    if (!save_->next(error)) {
      end("The film stopped being saved: " + error + ".");
      return nullptr;
    }
    if (save_->finished()) {
      end("");
      return nullptr;
    }
    return &now_;
  }
  if (has_asked_) has(has_about_), has_asked_ = false;
  if (!still_asked_.words.empty()) still_of(std::exchange(still_asked_, {}));
  if (sheet_asked_ || sheet_) {
    if (track_) track_->silence(stems());
    take_sheet();
  }
  if (trace_asked_ || trace_) {
    if (track_) track_->silence(stems());
    take_trace();
  }
  if (trace_) {
    now_ = moment_at(*plan_, trace_->time());
    return &now_;
  }
  if (map_asked_ || map_ || !map_left_.empty()) {
    if (track_) track_->silence(stems());
    take_map();
  }
  if (map_) {
    now_ = moment_at(*plan_, map_->time());
    return &now_;
  }
  if (close_after_ && !sheet_ && map_left_.empty()) {
    end("");
    return nullptr;
  }
  if (sheet_) {
    now_ = moment_at(*plan_, sheet_->time());
    return &now_;
  }
  since_look_ += dt;
  if (since_look_ >= kLookEvery) {
    since_look_ = 0;
    if (files_.changed()) {
      Script script;
      std::vector<Problem> problems;
      if (read_script(files_.text(), script, problems, script_.upright)) {
        script_ = std::move(script);
        read_look();
        phase_ = Phase::loading;  // the stage is asked again: it may name another model
        stage();
        if (phase_ == Phase::off) return nullptr;
      } else {
        console_.print("The film goes on as it was:\n" + problem_text(problems));
      }
    }
  }
  if (!plan_) return nullptr;
  Moment next_up = moment_at(*plan_, at_);
  if (host_.ready && !host_.ready(next_up)) {
    // What was up stays up: a page, most often, while the next map loads.
    if (track_) track_->silence(stems());
    return shown_ ? &now_ : nullptr;
  }
  const bool over = next_up.join.turn >= Turn::dissolve;
  const bool take = over && held_.empty() && shown_ && now_.t < at_ && host_.keep;
  if (!over || (take && !host_.keep(held_))) held_ = {};
  now_ = std::move(next_up);
  shown_ = true;
  look_.wear(size_t(scene_at(*plan_, at_)));
  if (paused_) {
    if (track_) track_->silence(stems());
    return &now_;
  }
  const int only = scene_.empty() ? -1 : scene_named(*plan_, scene_);
  const Span span = span_of(*plan_, only);
  if (only >= 0 && (at_ < span.from_s || at_ >= span.to_s)) {
    if (at_ >= span.to_s && once_) {
      end("");
      return nullptr;
    }
    at_ = span.from_s;
  }
  const double next = std::min(span.to_s, at_ + dt * speed_);
  // Slowed or hurried, its sounds would break up: they are heard at its own pace only.
  if (track_ && host_.synth && speed_ == 1) track_->play(now_, at_, next, stems());
  if (track_ && speed_ != 1) track_->silence(stems());
  if (only < 0 && at_ >= plan_->seconds) {
    end("");
    return nullptr;
  }
  at_ = next;
  return &now_;
}

}  // namespace ge::movie
