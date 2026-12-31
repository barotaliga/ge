// The film's file read (script.hpp): a line's words taken off its front one phrase at a time, so
// every refusal can say what stood there and what may.
//
// ge:summary The .ges reader: statements, actors' and cameras' directions, blocks, refusals
// ge:keywords movie script ges parser read_script reader refusal directions verbs
// ge:skill movie
// ge:test tests/movie_script_test.cpp
#include "movie/script.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "input/text.hpp"

namespace ge::movie {
namespace {

using input::text::number;

// One line's words, taken off the front. The first thing wrong with it is kept; the rest of the
// line is then left alone.
struct Words {
  std::vector<std::string> w;
  size_t i = 0;
  std::string wrong;

  bool done() const { return i >= w.size(); }
  std::string peek() const { return done() ? std::string() : w[i]; }
  void refuse(std::string why) {
    if (wrong.empty()) wrong = std::move(why);
    i = w.size();
  }
  std::string found() const { return done() ? "the line ends" : "\"" + w[i] + "\" stands"; }
  bool take(std::string_view word) {
    if (done() || w[i] != word) return false;
    i++;
    return true;
  }
  bool take2(std::string_view a, std::string_view b) {
    if (i + 1 >= w.size() || w[i] != a || w[i + 1] != b) return false;
    i += 2;
    return true;
  }
  bool number_next() const { return !done() && number(w[i]).has_value(); }
  double num(const char* what) {
    const auto v = done() ? std::nullopt : number(w[i]);
    if (!v || !std::isfinite(*v)) {
      refuse(std::string(what) + " must be a number; " + found() + " there");
      return 0;
    }
    i++;
    return *v;
  }
  double positive(const char* what) {
    const size_t at = i;
    const double v = num(what);
    if (wrong.empty() && !(v > 0)) {
      i = at;
      refuse(std::string(what) + " must be over 0");
    }
    return v;
  }
  double time(const char* what) {
    const double t = done() ? -1 : read_time(w[i]);
    if (t < 0) {
      refuse(std::string(what) + " must be a time in seconds, or as 1:02.5; " + found() + " there");
      return 0;
    }
    i++;
    return t;
  }
  std::string word(const char* what) {
    if (done()) {
      refuse(std::string(what) + " is missing at the end of the line");
      return {};
    }
    return w[i++];
  }
  Place place(const char* what) {
    Place p;
    p.given = true;
    if (number_next()) {
      p.at.x = num("x");
      p.at.y = num("y");
      p.at.z = num("z");
    } else {
      p.name = word(what);
    }
    return p;
  }
  // `rook`, `rook and knox`, `1 2 3`
  std::vector<Place> places(const char* what) {
    std::vector<Place> out{place(what)};
    while (take("and")) out.push_back(place(what));
    return out;
  }
};

bool name_ok(const std::string& s) {
  return !s.empty() && !number(s) && std::ranges::none_of(s, [](char c) { return c == '"'; });
}

struct Reader {
  Script& s;
  std::vector<Problem>& problems;
  bool ok = true;
  int line = 0;
  // The open blocks of a scene, innermost last: where the next direction goes.
  std::vector<Direction> open;

  void bad(int at, std::string what) {
    problems.push_back({at, std::move(what), false});
    ok = false;
  }

  Facing facing(Words& w) {
    Facing f;
    if (w.number_next()) {
      f.kind = Facing::Kind::degrees;
      f.degrees = w.num("facing");
    } else {
      f.kind = Facing::Kind::toward;
      f.toward = w.place("who or what is faced");
    }
    return f;
  }

  std::string new_name(Words& w, const char* what) {
    const std::string name = w.word(what);
    if (!w.wrong.empty()) return name;
    if (!name_ok(name)) w.refuse(std::string(what) + " must be a word, not a number");
    if (s.mark(name) || s.actor(name) >= 0 || s.camera(name) >= 0)
      w.refuse("the name \"" + name + "\" is taken; give each mark, actor and camera its own");
    static constexpr std::string_view kOwn[] = {
        "cut",      "wait", "fade",   "title",   "music", "sound", "scene", "end",    "at",
        "together", "in",   "effect", "trigger", "on",    "speed", "eyes",  "config", "set"};
    if (std::ranges::find(kOwn, name) != std::end(kOwn))
      w.refuse("\"" + name + "\" is a direction of its own; choose another name");
    return name;
  }

  void read_mark(Words& w) {
    MarkLine m;
    m.line = line;
    m.name = new_name(w, "a mark's name");
    w.take("at");
    m.at = {w.num("x"), 0, 0};
    m.at.y = w.num("y");
    m.at.z = w.num("z");
    if (w.take("facing")) m.facing = facing(w);
    if (w.wrong.empty() && w.done()) s.marks.push_back(m);
  }

  void read_player(Words& w) {
    ActorLine a;
    a.line = line;
    a.name = new_name(w, "a player's name in this film");
    a.player = w.word("the player's name in the recording, in quotes, or #<number>");
    if (w.wrong.empty() && w.done()) s.actors.push_back(a);
  }

  void read_scene(Words& w) {
    SceneLines sc;
    sc.line = line;
    if (!w.done() && w.peek() != "from") sc.name = w.word("a name");
    if (w.take("from")) {
      sc.demo = w.word("a demo's name");
      if (w.wrong.empty() && s.demo(sc.demo) < 0)
        w.refuse("there is no demo \"" + sc.demo + "\"; name it above: demo " + sc.demo +
                 " <file>");
      if (!w.done() && w.peek() != "to" && w.peek() != "at") sc.from = w.time("where it begins");
      if (w.take("to")) sc.to = w.time("where it ends");
      if (w.take2("at", "speed")) sc.speed = w.positive("speed");
      if (w.wrong.empty() && sc.to >= 0 && sc.to <= sc.from)
        w.refuse("the stretch ends before it begins");
    }
    s.scenes.push_back(std::move(sc));
  }

  void read_actor(Words& w, bool prop) {
    ActorLine a;
    a.line = line;
    a.prop = prop;
    a.name = new_name(w, prop ? "a prop's name" : "an actor's name");
    while (!w.done()) {
      if (w.take("figure"))
        a.figure = w.word("a figure");
      else if (w.take("model"))
        a.model = w.word("a model's file");
      else if (w.take("skin"))
        a.skin = w.word("a skin");
      else if (w.take("holds"))
        a.holds = w.word("what is held");
      else if (w.take("scale"))
        a.scale = w.positive("scale");
      else if (w.take("hidden"))
        a.hidden = true;
      else if (w.take("at"))
        a.at = w.place("a mark");
      else if (w.take("facing"))
        a.facing = facing(w);
      else if (w.take("colours") || w.take("colors")) {
        a.colours = w.word("a colour");
        if (w.number_next()) a.colours += " " + w.word("a colour");
      } else
        w.refuse(w.found() +
                 " where figure, model, skin, colours, holds, scale, at, facing or hidden may");
    }
    if (!w.wrong.empty()) return;
    if (a.figure.empty() == a.model.empty())
      w.refuse(prop ? "a prop needs `model <file>`"
                    : "an actor needs `figure <name>` or `model <file>`, one of them");
    else if (!a.at.given)
      w.refuse("say where \"" + a.name + "\" is: at <mark>, or at <x> <y> <z>");
    else
      s.actors.push_back(a);
  }

  bool lens_word(Words& w, LensWords& l) {
    if (w.take("lens"))
      l.mm = w.positive("the lens in mm");
    else if (w.take("fov"))
      l.fov = w.positive("fov");
    else if (w.take("zoom"))
      l.zoom = w.positive("zoom");
    else if (w.take("aperture"))
      l.aperture = aperture(w);
    else
      return false;
    return true;
  }
  // `2.8`, `f/2.8` or `off`
  double aperture(Words& w) {
    if (w.take("off")) return 0;
    if (!w.done() && w.w[w.i].starts_with("f/")) w.w[w.i].erase(0, 2);
    return w.positive("an aperture (2.8, or off)");
  }

  void read_camera(Words& w) {
    CameraLine c;
    c.line = line;
    c.name = new_name(w, "a camera's name");
    if (w.number_next()) c.at = w.place("a place");
    while (!w.done()) {
      const bool behind = w.take("behind");
      if (behind || w.take2("ahead", "of")) {
        c.follows = w.word("the actor it follows");
        c.behind = (behind ? 1 : -1) * w.num("how far");
      } else if (w.take("at"))
        c.at = w.place("a mark");
      else if (w.take("up"))
        c.up = w.num("up");
      else if (w.take("side"))
        c.side = w.num("side");
      else if (w.take2("looks", "at"))
        c.looks_at = w.places("who or what it looks at");
      else if (w.take("facing"))
        c.facing = facing(w);
      else if (w.take("tilt"))
        c.tilt = w.num("tilt");
      else if (w.take("roll"))
        c.roll = w.num("roll");
      else if (w.take("handheld"))
        c.handheld = w.number_next() ? w.num("handheld") : 0.5;
      else if (w.take2("focus", "on"))
        c.focus_on = w.places("what is sharp");
      else if (w.take("focus"))
        c.focus_at = w.positive("the focus distance");
      else if (!lens_word(w, c.lens))
        w.refuse(w.found() +
                 " where at, behind, ahead of, up, side, looks at, facing, tilt, roll, lens, fov, "
                 "zoom, aperture, focus or handheld may");
    }
    if (!w.wrong.empty()) return;
    if (c.at.given == !c.follows.empty())
      w.refuse("a camera stands `at` a place or keeps `behind` an actor, one of them");
    else
      s.cameras.push_back(c);
  }

  // The words any direction may end with. Returns whether one was taken.
  bool tail(Words& w, Direction& d) {
    if (w.take("over") || w.take("for"))
      d.seconds = w.time("how long");
    else if (w.take("via"))
      d.via = w.places("a mark");
    else if (w.take2("at", "speed"))
      d.speed = w.positive("speed");
    else if (w.take("voice"))
      d.voice = w.word("a sound file");
    else if (w.take("volume"))
      d.volume = w.num("volume");
    else if (w.take("facing"))
      d.facing = facing(w);
    else if (w.take2("and", "stays"))
      d.stays = true;
    else if (w.take("evenly"))
      d.ease = Ease::even;
    else if (w.take("suddenly"))
      d.ease = Ease::sudden;
    else if (w.take("meanwhile"))
      d.meanwhile = true;
    else
      return false;
    return true;
  }

  void actor_verb(Words& w, Direction& d) {
    if (const ActorLine& a = s.actors[static_cast<size_t>(s.actor(d.who))]; !a.player.empty())
      return w.refuse("\"" + d.who + "\" is a player in a recording, who does what was recorded");
    const bool walks = w.take("walks");
    if (walks || w.take("runs")) {
      d.verb = walks ? Verb::walk : Verb::run;
      if (!w.take("to")) return w.refuse("say where to: " + d.who + " walks to <mark>");
      d.places = {w.place("a mark")};
    } else if (w.take2("moves", "to")) {
      d.verb = Verb::move;
      d.places = {w.place("a mark")};
    } else if (w.take("stands")) {
      d.verb = Verb::stand;
    } else if (w.take("appears")) {
      d.verb = Verb::appear;
      if (w.take("at")) d.places = {w.place("a mark")};
    } else if (w.take("leaves")) {
      d.verb = Verb::leave;
    } else if (w.take2("looks", "at")) {
      d.verb = Verb::look;
      d.places = w.places("who or what");
    } else if (w.take2("looks", "ahead")) {
      d.verb = Verb::look;
      d.ahead = true;
    } else if (w.take2("turns", "to")) {
      d.verb = Verb::turn;
      d.facing = facing(w);
    } else if (w.take("says")) {
      d.verb = Verb::say;
      d.text = w.word("the words, in quotes");
    } else if (w.take("plays")) {
      d.verb = Verb::play;
      d.text = w.word("an animation");
    } else if (w.take("holds")) {
      d.verb = Verb::hold;
      d.text = w.word("what is held, or nothing");
    } else if (w.take("fires")) {
      d.verb = Verb::fire;
      if (w.take("at")) d.places = {w.place("who or what")};
    } else {
      w.refuse(w.found() +
               " where walks to, runs to, moves to, stands, appears, leaves, looks at, looks "
               "ahead, turns to, says, plays, holds or fires may");
    }
  }

  void camera_verb(Words& w, Direction& d) {
    // `<verb> <this|that way> <how far>`
    struct Way {
      const char *verb, *plus, *minus;
      Verb is;
    };
    static constexpr Way kWays[] = {{"slides", "right", "left", Verb::slide},
                                    {"pans", "right", "left", Verb::pan},
                                    {"tilts", "up", "down", Verb::tilt},
                                    {"rolls", "right", "left", Verb::roll}};
    for (const Way& way : kWays) {
      if (!w.take(way.verb)) continue;
      d.verb = way.is;
      const bool plus = w.take(way.plus);
      if (!plus && !w.take(way.minus))
        return w.refuse(std::string(way.verb) + " " + way.minus + " or " + way.plus + "?");
      d.amount = (plus ? 1 : -1) * w.num("how far");
      return;
    }
    if (w.take2("pushes", "in") || w.take2("pulls", "back")) {
      d.verb = Verb::push;
      d.amount = (w.w[w.i - 1] == "in" ? 1 : -1) * w.num("how far");
    } else if (w.take("rises") || w.take("sinks")) {
      d.verb = Verb::rise;
      d.amount = (w.w[w.i - 1] == "rises" ? 1 : -1) * w.num("how far");
    } else if (w.take2("dolly", "zooms")) {
      d.verb = Verb::dolly_zoom;
      if (w.take("on")) d.places = w.places("who keeps their size");
      if (!w.take("to")) return w.refuse("say how near it ends: dolly zooms to 0.4");
      d.amount = w.positive("the share of the distance");
    } else if (w.take2("zooms", "to")) {
      d.verb = Verb::zoom;
      d.amount = w.positive("zoom");
    } else if (w.take2("lens", "to")) {
      d.verb = Verb::lens;
      d.amount = w.positive("the lens in mm");
    } else if (w.take2("fov", "to")) {
      d.verb = Verb::fov;
      d.amount = w.positive("fov");
    } else if (w.take("orbits")) {
      d.verb = Verb::orbit;
      if (!w.number_next()) d.places = w.places("what it goes round");
      d.amount = w.num("how many degrees");
    } else if (w.take2("moves", "to")) {
      d.verb = Verb::go;
      d.places = {w.place("a mark")};
    } else if (w.take("follows")) {
      d.verb = Verb::follow;
      d.places = {w.place("an actor")};
      if (w.wrong.empty() && s.actor(d.places[0].name) < 0)
        w.refuse("a camera follows an actor or a prop; \"" + d.places[0].name + "\" is neither");
      while (true) {
        if (w.take("behind"))
          d.behind = w.num("how far");
        else if (w.take2("ahead", "of") || w.take("ahead"))
          d.behind = -w.num("how far");
        else if (w.take("up"))
          d.up = w.num("up");
        else if (w.take("side"))
          d.side = w.num("side");
        else
          break;
      }
    } else if (w.take2("looks", "at")) {
      d.verb = Verb::aim;
      d.places = w.places("who or what");
    } else if (w.take2("focuses", "on")) {
      d.verb = Verb::focus;
      d.places = w.places("what is sharp");
    } else if (w.take2("focuses", "at")) {
      d.verb = Verb::focus;
      d.amount = w.positive("the distance");
    } else if (w.take2("aperture", "to")) {
      d.verb = Verb::aperture;
      d.amount = aperture(w);
    } else if (w.take("handheld")) {
      d.verb = Verb::handheld;
      d.amount = w.take("off") ? 0 : w.num("how much (0 to 1, or off)");
    } else if (w.take("shakes")) {
      d.verb = Verb::shake;
      d.amount = w.number_next() ? w.positive("how hard (0 to 1)") : 0.6;
    } else {
      w.refuse(w.found() +
               " where pushes in, pulls back, slides, rises, sinks, pans, tilts, rolls, orbits, "
               "moves to, follows, looks at, zooms to, lens to, fov to, dolly zooms, focuses on, "
               "focuses "
               "at, aperture to, handheld or shakes may");
    }
  }

  void direction(Words& w) {
    Direction d;
    d.line = line;
    if (w.w[0] == "at") {
      w.take("at");
      d.at = w.time("when");
    } else if (w.w[0] == "on") {
      w.take("on");
      d.on = w.time("when in the recording");
      if (w.wrong.empty() && s.scenes.back().demo.empty())
        w.refuse("`on` is a time in a recording, and this scene plays none: use `at`");
    }
    if (!w.wrong.empty()) return;
    const std::string first = w.peek();
    if (w.take("together") || w.take2("in", "order")) {
      d.verb = first == "together" ? Verb::together : Verb::in_order;
      if (w.take("meanwhile")) d.meanwhile = true;
      if (!w.done()) return w.refuse(w.found() + " after \"" + first + "\", which stands alone");
      open.push_back(d);
      return;
    }
    if (w.take("wait")) {
      d.verb = Verb::wait;
      d.seconds = w.time("how long");
    } else if (w.take2("cut", "to")) {
      d.verb = Verb::cut;
      d.eyes = w.take2("eyes", "of");
      d.who = w.word(d.eyes ? "an actor" : "a camera");
      if (d.eyes && w.wrong.empty() && s.actor(d.who) < 0)
        w.refuse("there is no actor \"" + d.who + "\"");
      if (!d.eyes && w.wrong.empty() && s.camera(d.who) < 0)
        w.refuse("there is no camera \"" + d.who + "\"");
    } else if (w.take2("fade", "out")) {
      d.verb = Verb::fade_out;
    } else if (w.take2("fade", "in")) {
      d.verb = Verb::fade_in;
    } else if (w.take("title")) {
      d.verb = Verb::title;
      d.text = w.word("the words, in quotes");
    } else if (w.take2("music", "stops")) {
      d.verb = Verb::music_stop;
    } else if (w.take("music")) {
      d.verb = Verb::music;
      d.text = w.word("a sound file");
    } else if (w.take("sound")) {
      d.verb = Verb::sound;
      d.text = w.word("a sound file");
      if (w.take("at")) d.places = {w.place("where it is heard from")};
    } else if (w.take("effect")) {
      d.verb = Verb::effect;
      d.text = w.word("an effect");
      if (w.take("at")) {
        d.places = {w.place("where")};
      } else if (w.take("from")) {
        d.places = {w.place("where from")};
        if (!w.take("to"))
          w.refuse("say where to: effect " + d.text + " from <mark> to <mark>");
        else
          d.places.push_back(w.place("where to"));
      } else {
        w.refuse("say where: effect " + d.text + " at <mark>, or from <mark> to <mark>");
      }
    } else if (w.take2("speed", "to")) {
      d.verb = Verb::speed;
      d.amount = w.positive("speed (1: as it was, 0.25: a quarter)");
      if (w.wrong.empty() && s.scenes.back().demo.empty())
        w.refuse("only a recording has a speed: scene \"<name>\" from <demo> <when>");
    } else if (w.take("trigger")) {
      d.verb = Verb::trigger;
      d.text = w.word("the thing's name in the map");
    } else if (s.actor(first) >= 0) {
      d.who = w.word("an actor");
      actor_verb(w, d);
    } else if (s.camera(first) >= 0) {
      d.who = w.word("a camera");
      camera_verb(w, d);
    } else {
      w.refuse("\"" + first +
               "\" is no actor, camera or direction (cut to, wait, fade in, fade out, title, "
               "music, sound, effect, trigger, speed to, together, in order)");
    }
    while (w.wrong.empty() && !w.done())
      if (!tail(w, d))
        w.refuse(w.found() +
                 " where over, for, via, at speed, voice, volume, facing, and stays, evenly, "
                 "suddenly or meanwhile may");
    if (w.wrong.empty()) add(std::move(d));
  }

  void add(Direction d) {
    if (open.empty())
      s.scenes.back().directions.push_back(std::move(d));
    else
      open.back().inside.push_back(std::move(d));
  }

  void close_blocks() {
    while (!open.empty()) {
      bad(open.back().line, "this block has no `end`");
      Direction d = std::move(open.back());
      open.pop_back();
      add(std::move(d));
    }
  }

  std::vector<LookLine>& looks() { return s.scenes.empty() ? s.looks : s.scenes.back().looks; }

  void statement(Words& w) {
    if (w.take("scene")) {
      close_blocks();
      read_scene(w);
    } else if (w.w[0] == "end" && !s.scenes.empty()) {
      w.take("end");
      if (open.empty()) return w.refuse("nothing is open here for `end` to close");
      Direction d = std::move(open.back());
      open.pop_back();
      add(std::move(d));
    } else if (w.take("mark")) {
      read_mark(w);
    } else if (w.take("camera")) {
      read_camera(w);
    } else if (w.take("config")) {
      looks().push_back({line, w.word("a config's file"), "", ""});
    } else if (w.take("set")) {
      const std::string name = w.word("a setting");
      looks().push_back({line, "", name, w.word("its value")});
    } else if (!s.scenes.empty()) {
      direction(w);
    } else if (w.take("movie")) {
      s.title = w.word("the film's name");
    } else if (w.take("by")) {
      s.by = w.word("who made it");
    } else if (w.take("game")) {
      s.game = w.word("a game");
    } else if (w.take("map")) {
      s.map = w.word("a map");
    } else if (w.take("picture")) {
      s.picture = w.positive("the picture's width over its height");
      if (w.take("to")) s.picture /= w.positive("the height");
    } else if (w.take("fov")) {
      s.fov = w.positive("fov");
    } else if (w.take("sensor")) {
      s.sensor = w.positive("the sensor's height in mm");
    } else if (w.take("demo")) {
      DemoLine d;
      d.line = line;
      d.name = w.word("a name for the demo");
      if (s.demo(d.name) >= 0) w.refuse("the demo \"" + d.name + "\" is named twice");
      d.file = w.word("the demo's file");
      if (w.wrong.empty()) s.demos.push_back(d);
    } else if (w.take("player")) {
      read_player(w);
    } else if (w.take("actor")) {
      read_actor(w, false);
    } else if (w.take("prop")) {
      read_actor(w, true);
    } else {
      w.refuse("\"" + w.w[0] +
               "\" may not stand before the first `scene`: there come movie, by, game, map, "
               "picture, fov, sensor, set, demo, player, mark, actor, prop and camera");
    }
  }

  // Every name a place uses is a mark, an actor, a prop or a camera.
  void check(int at, const Place& p) {
    if (p.name.empty() || s.mark(p.name) || s.actor(p.name) >= 0 || s.camera(p.name) >= 0) return;
    bad(at, "there is no mark, actor or camera \"" + p.name + "\"");
  }
  void check(int at, const Facing& f) {
    if (f.kind == Facing::Kind::toward) check(at, f.toward);
  }
  void check(const std::vector<Direction>& ds) {
    for (const Direction& d : ds) {
      for (const Place& p : d.places) check(d.line, p);
      for (const Place& p : d.via) check(d.line, p);
      check(d.line, d.facing);
      check(d.inside);
    }
  }

  void read(std::string_view text) {
    for (const auto& [n, raw] : input::text::lines(text)) {
      line = n;
      Words w{input::text::split_words(raw), 0, {}};
      if (w.w.empty()) continue;
      statement(w);
      if (w.wrong.empty() && !w.done()) w.refuse("nothing more may follow, but " + w.found());
      if (!w.wrong.empty()) bad(line, w.wrong);
    }
    close_blocks();
    const bool staged = std::ranges::any_of(s.scenes, [](const auto& x) { return x.demo.empty(); });
    if (s.map.empty() && staged) bad(1, "say which map it plays on: map <name>");
    if (s.cameras.empty() && staged) bad(1, "a film needs a camera: camera <name> at <x> <y> <z>");
    if (s.scenes.empty()) bad(1, "a film needs a scene: scene \"<name>\"");
    for (const MarkLine& m : s.marks) check(m.line, m.facing);
    for (const ActorLine& a : s.actors)
      if (a.player.empty()) check(a.line, a.at), check(a.line, a.facing);
    for (const CameraLine& c : s.cameras) {
      check(c.line, c.at);
      check(c.line, c.facing);
      for (const Place& p : c.looks_at) check(c.line, p);
      for (const Place& p : c.focus_on) check(c.line, p);
      if (!c.follows.empty() && s.actor(c.follows) < 0)
        bad(c.line, "there is no actor \"" + c.follows + "\" to follow");
    }
    for (const SceneLines& sc : s.scenes) check(sc.directions);
  }
};

template <class T>
int index_of(const std::vector<T>& list, std::string_view name) {
  for (size_t i = 0; i < list.size(); i++)
    if (list[i].name == name) return static_cast<int>(i);
  return -1;
}

}  // namespace

const MarkLine* Script::mark(std::string_view name) const {
  const int i = index_of(marks, name);
  return i < 0 ? nullptr : &marks[static_cast<size_t>(i)];
}
int Script::demo(std::string_view name) const { return index_of(demos, name); }
int Script::actor(std::string_view name) const { return index_of(actors, name); }
int Script::camera(std::string_view name) const { return index_of(cameras, name); }

std::string problem_text(const std::vector<Problem>& problems) {
  std::string out;
  for (const Problem& p : problems) out += "line " + std::to_string(p.line) + ": " + p.what + "\n";
  return out;
}

double read_time(std::string_view word) {
  const size_t colon = word.find(':');
  const auto part = [](std::string_view s) {
    const bool digits = !s.empty() && s.find_first_not_of("0123456789.") == s.npos;
    const auto v = digits ? number(s) : std::nullopt;
    return v ? *v : -1.0;
  };
  if (colon == word.npos) return part(word);
  const double m = part(word.substr(0, colon)), sec = part(word.substr(colon + 1));
  return m < 0 || sec < 0 ? -1 : m * 60 + sec;
}

bool read_script(std::string_view text, Script& script, std::vector<Problem>& problems) {
  script = {};
  Reader r{script, problems, true, 0, {}};
  r.read(text);
  std::ranges::stable_sort(problems, {}, &Problem::line);
  return r.ok;
}

}  // namespace ge::movie
