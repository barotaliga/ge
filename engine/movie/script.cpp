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

#include "capture/phone.hpp"
#include "charset/charset.hpp"
#include "movie/faces.hpp"
#include "movie/script_words.hpp"

namespace ge::movie {
namespace {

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
        "cut",      "wait", "fade",   "title",   "music",   "sound",     "scene", "end",    "at",
        "together", "in",   "effect", "trigger", "on",      "speed",     "eyes",  "config", "set",
        "page",     "font", "titles", "credits", "picture", "subtitles", "shot",  "when",   "only"};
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

  void read_page(Words& w) {
    SceneLines sc;
    sc.line = line;
    sc.page = PageLine{};
    if (!w.done() && w.peek() != "over" && w.peek() != "with") sc.name = w.word("a name");
    if (w.take("over")) read_page_over(w, *sc.page);
    if (w.take("with")) sc.with = read_transition(w);
    s.scenes.push_back(std::move(sc));
  }

  void read_font(Words& w) {
    FontLine f;
    f.line = line;
    f.name = w.word("a name for the font");
    f.file = w.word("the font's file, or game");
    if (w.wrong.empty() && (s.font(f.name) || charset::find_font(f.name)))
      w.refuse("the font \"" + f.name + "\" is there already; give each its own name");
    if (w.wrong.empty()) s.fonts.push_back(f);
  }

  void read_scene(Words& w) {
    SceneLines sc;
    sc.line = line;
    if (!w.done() && w.peek() != "from" && w.peek() != "with") sc.name = w.word("a name");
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
    if (w.take("with")) sc.with = read_transition(w);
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

  double lively(Words& w) {
    const double n = w.number_next() ? w.num("lively") : 0.5;
    if (w.wrong.empty() && (n < 0 || n > 2))
      w.refuse("lively is 0 (keeps its place) to 1 (swings about), 2 at most");
    return n;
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
      else if (w.take("lively"))
        c.lively = lively(w);
      else if (w.take2("focus", "on"))
        c.focus_on = w.places("what is sharp");
      else if (w.take("focus"))
        c.focus_at = w.positive("the focus distance");
      else if (!lens_word(w, c.lens))
        w.refuse(w.found() +
                 " where at, behind, ahead of, up, side, looks at, facing, tilt, roll, lens, fov, "
                 "zoom, aperture, focus, handheld or lively may");
    }
    if (!w.wrong.empty()) return;
    if (c.at.given == !c.follows.empty())
      w.refuse("a camera stands `at` a place or keeps `behind` an actor, one of them");
    else
      s.cameras.push_back(c);
  }

  // The words any direction may end with. Returns whether one was taken.
  bool tail(Words& w, Direction& d) {
    if ((d.verb == Verb::face || d.verb == Verb::bend) && w.take("for"))
      d.lasts = w.time("how long it stays");
    else if (w.take("over") || w.take("for"))
      d.seconds = w.time("how long");
    else if ((d.verb == Verb::jump || d.verb == Verb::effect) && w.take("high"))
      d.high = w.positive("how high");
    else if (d.verb != Verb::jump && w.take("via"))
      d.via = w.places("a mark");
    else if (d.verb == Verb::effect && w.take("homing"))
      d.homing = true;
    else if ((d.verb == Verb::effect || d.verb == Verb::shot) && w.take("as"))
      name_shot(w, d);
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

  void name_shot(Words& w, Direction& d) {
    if (d.verb == Verb::effect && d.places.size() < 2)
      return w.refuse("only what flies is given a name: effect " + d.text +
                      " from <mark> to <mark> as <name>");
    ActorLine a;
    a.line = line;
    a.flies = true;
    a.name = d.as = new_name(w, "a name for what is shot");
    if (w.wrong.empty()) s.actors.push_back(a);
  }
  // Something shot by an earlier line.
  std::string shot_name(Words& w) {
    const std::string name = w.word("what was shot, by its name");
    const int a = w.wrong.empty() ? s.actor(name) : -1;
    if (w.wrong.empty() && (a < 0 || !s.actors[static_cast<size_t>(a)].flies))
      w.refuse("nothing shot above is called \"" + name +
               "\": effect rocket from <mark> to <mark> as " + name);
    return name;
  }
  // `when shell lands`, `0.15 before shell lands`, `1 after shell lands`.
  bool when_lands(Words& w, Direction& d) {
    const bool counted = w.number_next() && w.i + 1 < w.w.size() &&
                         (w.w[w.i + 1] == "before" || w.w[w.i + 1] == "after");
    if (!counted && !w.take("when")) return false;
    if (counted) {
      d.after = w.time("how long");
      if (w.take("before"))
        d.after = -d.after;
      else
        w.take("after");
    }
    d.lands = shot_name(w);
    if (w.wrong.empty() && !w.take("lands")) w.refuse(w.found() + " where lands may");
    return true;
  }

  // `looks up 20`, `looks left 40 down 10`.
  bool angles(Words& w, Direction& d) {
    while (w.wrong.empty()) {
      const bool up = w.take("up"), down = !up && w.take("down");
      const bool right = !up && !down && w.take("right");
      if (!up && !down && !right && !w.take("left")) break;
      const double by = w.num("how many degrees");
      (up || down ? d.up : d.side) = up || right ? by : -by;
      d.angled = true;
    }
    if (std::fabs(d.up) > 85 || std::fabs(d.side) > 180)
      w.refuse("nobody looks that far round: up and down to 85 degrees, left and right to 180");
    return d.angled;
  }
  // Where somebody faces and looks; false when the line says neither.
  bool facing_verb(Words& w, Direction& d) {
    if (w.take("turns")) {
      d.verb = Verb::turn;
      if (w.take("ahead"))
        d.ahead = true;
      else if (w.take("to"))
        d.facing = facing(w);
      else
        w.refuse(d.who + " turns to <degrees or someone>, or turns ahead: the way it goes");
      return true;
    }
    if (!w.take("looks")) return false;
    d.verb = Verb::look;
    if (w.take("at"))
      d.places = w.places("who or what");
    else if (w.take("ahead"))
      d.ahead = true;
    else if (!angles(w, d))
      w.refuse(w.found() + " where at, ahead, up, down, left or right may");
    return true;
  }

  // `dies limp from rook force 500 up 30`.
  void dies(Words& w, Direction& d) {
    using Dying = Direction::Dying;
    d.verb = Verb::die;
    d.up = -1;
    if (s.actors[static_cast<size_t>(s.actor(d.who))].prop)
      return w.refuse("\"" + d.who + "\" is a prop: an actor dies");
    if (w.take("limp") || w.take("ragdoll"))
      d.dying = Dying::limp;
    else if (w.take("gibbed"))
      d.dying = Dying::gibbed;
    else if (w.take("playing"))
      d.dying = Dying::clip, d.text = w.word("an animation");
    while (w.wrong.empty()) {
      if (w.take("force"))
        d.speed = w.positive("the force, units a second");
      else if (w.take("up"))
        d.up = w.num("how many degrees up");
      else if (w.take("from"))
        d.facing = facing(w), d.away = true;
      else if (w.take("toward"))
        d.facing = facing(w), d.away = false;
      else
        break;
    }
    if (w.wrong.empty() && (d.up > 90 || d.up < -1)) w.refuse("up is 0 to 90 degrees");
  }

  void recorded_verb(Words& w, Direction& d) {
    if (w.take2("looks", "as") && w.take("recorded")) {
      d.verb = Verb::look;
      d.given = true;
    } else if (!face_verb(w, d) && !facing_verb(w, d)) {
      w.refuse(
          "\"" + d.who +
          "\" is a player in a recording, who goes where it was recorded; a film can say where "
          "they face and look, and what their face does: turns to, turns ahead, looks at, looks "
          "up, "
          "looks ahead, looks as recorded, smiles, squints, eyes at, bends");
    }
  }

  void actor_verb(Words& w, Direction& d) {
    if (const ActorLine& a = s.actors[static_cast<size_t>(s.actor(d.who))]; !a.player.empty())
      return recorded_verb(w, d);
    else if (a.flies)
      return w.refuse("\"" + d.who +
                      "\" is something shot: the line that shoots it says where it goes (via, "
                      "homing, high, at speed)");
    if (w.take2("shown", "at")) {
      d.verb = Verb::shown;
      if (!s.scenes.back().page)
        return w.refuse("only a page shows someone at a place in the picture; in a scene: " +
                        d.who + " appears at <mark>");
      d.places = {
          {"", {w.num("how far across (0 to 1)"), w.num("how far down (0 to 1)"), 0}, true}};
      d.amount = 0.8;
      while (w.wrong.empty()) {
        if (w.take("size"))
          d.amount = w.positive("the share of the picture's height");
        else if (w.take("turned"))
          d.facing.degrees = w.num("degrees");
        else if (w.take("turning"))
          d.speed = w.num("degrees a second"), d.turning = true;
        else
          break;
      }
      return;
    }
    const bool walks = w.take("walks");
    if (walks || w.take("runs")) {
      d.verb = walks ? Verb::walk : Verb::run;
      if (!w.take("to")) return w.refuse("say where to: " + d.who + " walks to <mark>");
      d.places = {w.place("a mark")};
    } else if (w.take2("moves", "to")) {
      d.verb = Verb::move;
      d.places = {w.place("a mark")};
    } else if (w.take2("jumps", "to")) {
      d.verb = Verb::jump;
      d.places = {w.place("a mark")};
    } else if (w.take("acts")) {
      d.verb = Verb::act;
      d.text = w.word("a movement's file, as run.motion");
      if (w.take("here"))
        d.given = true;
      else if (w.take("at"))
        d.places = {w.place("a mark")};
    } else if (w.take("stands")) {
      d.verb = Verb::stand;
    } else if (w.take("appears")) {
      d.verb = Verb::appear;
      if (w.take("at")) d.places = {w.place("a mark")};
    } else if (w.take("leaves")) {
      d.verb = Verb::leave;
    } else if (face_verb(w, d) || facing_verb(w, d)) {
    } else if (w.take("says")) {
      d.verb = Verb::say;
      d.text = w.word("the words, in quotes");
    } else if (w.take("plays")) {
      d.verb = Verb::play;
      d.text = w.word("an animation");
    } else if (w.take("holds")) {
      d.verb = Verb::hold;
      d.text = w.word("what is held, or nothing");
    } else if (w.take("dies")) {
      dies(w, d);
    } else if (w.take("fires")) {
      d.verb = Verb::fire;
      if (w.take("at")) d.places = {w.place("who or what")};
    } else {
      w.refuse(
          w.found() +
          " where walks to, runs to, moves to, acts, stands, appears, shown at, leaves, looks at, "
          "looks "
          "ahead, looks up, turns to, says, plays, holds, fires, dies, a word for the face "
          "(smiles, "
          "grins, smirks, frowns, looks angry, squints, blinks, winks, stares, raises, lowers, "
          "eyes, face, relaxes) or bends may");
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
      while (true) {
        if (w.take("behind"))
          d.behind = w.num("how far");
        else if (w.take2("ahead", "of") || w.take("ahead"))
          d.behind = -w.num("how far");
        else if (w.take("up"))
          d.up = w.num("up");
        else if (w.take("side"))
          d.side = w.num("side");
        else if (w.take("lively"))
          d.lively = lively(w);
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
    } else if (w.take("lively")) {
      d.verb = Verb::lively;
      d.amount = w.take("off") ? 0 : lively(w);
    } else if (w.take("shakes")) {
      d.verb = Verb::shake;
      d.amount = w.number_next() ? w.positive("how hard (0 to 1)") : 0.6;
    } else {
      w.refuse(w.found() +
               " where pushes in, pulls back, slides, rises, sinks, pans, tilts, rolls, orbits, "
               "moves to, follows, looks at, zooms to, lens to, fov to, dolly zooms, focuses on, "
               "focuses at, aperture to, handheld, lively or shakes may");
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
    } else {
      when_lands(w, d);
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
    if (w.take("credits")) {
      d.verb = Verb::block;
      d.block.rolls = true;
      while (w.wrong.empty() && !w.done())
        if (!block_word(w, d.block) && !tail(w, d))
          w.refuse(w.found() + " where over, font, colour, size, at or meanwhile may");
      if (w.wrong.empty()) open.push_back(d);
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
      if (d.eyes && w.wrong.empty() && s.actors[static_cast<size_t>(s.actor(d.who))].flies)
        w.refuse("\"" + d.who + "\" has no eyes: camera nose ahead of " + d.who + " 20");
      if (!d.eyes && w.wrong.empty() && s.camera(d.who) < 0)
        w.refuse("there is no camera \"" + d.who + "\"");
    } else if (w.take2("fade", "out")) {
      d.verb = Verb::fade_out;
    } else if (w.take2("fade", "in")) {
      d.verb = Verb::fade_in;
    } else if (w.take("title") || w.take("picture")) {
      d.verb = Verb::block;
      if (first == "picture") {
        d.block.picture = w.word("a picture's file");
      } else {
        // Every quoted row; a word of its own ends them.
        d.block.rows.push_back({w.word("the words, in quotes"), ""});
        while (w.wrong.empty() && w.quoted()) d.block.rows.push_back({w.word("a row"), ""});
      }
      while (w.wrong.empty() && !w.done())
        if (!block_word(w, d.block) && !tail(w, d))
          w.refuse(w.found() +
                   " where for, at, size, font, colour, aligned, comes, goes or meanwhile may");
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
    } else if (w.take("shot")) {
      // `shot rocket by ada on 4:16 as shell`
      d.verb = Verb::shot;
      d.amount = -1;
      if (s.scenes.back().demo.empty())
        return w.refuse(
            "`shot` finds one in a recording, and this scene plays none: effect rocket "
            "from <mark> to <mark> as <name>");
      if (w.peek() != "by" && w.peek() != "on" && w.peek() != "as") d.text = w.word("what");
      if (w.take("by")) {
        d.places = {w.place("a player")};
        const int a = s.actor(d.places[0].name);
        if (w.wrong.empty() && (a < 0 || s.actors[static_cast<size_t>(a)].player.empty()))
          w.refuse("\"" + d.places[0].name + "\" is no player of the recording: player " +
                   d.places[0].name + " \"<name in it>\" above the scenes");
      }
      if (w.take("on")) d.amount = w.time("when in the recording");
      if (w.wrong.empty() && !w.take("as"))
        w.refuse("give it a name: shot rocket by <player> on <time> as shell");
      if (w.wrong.empty()) name_shot(w, d);
    } else if (w.take2("speed", "to")) {
      d.verb = Verb::speed;
      d.amount = w.positive("speed (1: as it was, 0.25: a quarter)");
      if (w.wrong.empty() && s.scenes.back().page)
        w.refuse("a page has no speed: `turning <degrees a second>` says how fast someone turns");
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
               "picture, credits, "
               "music, sound, effect, shot, trigger, speed to, together, in order)");
    }
    while (w.wrong.empty() && !w.done())
      if (!tail(w, d))
        w.refuse(w.found() +
                 " where over, for, via, at speed, high, homing, as, voice, volume, facing, and "
                 "stays, evenly, "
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

  // A row of the open credits: one to the middle, or a part and a name.
  bool credits_row(Words& w) {
    if (open.empty() || !open.back().block.rolls || w.w[0] == "end") return false;
    Direction& d = open.back();
    if (!w.quoted()) {
      w.refuse(w.found() + " where a row of the credits, in quotes, or `end` may");
      return true;
    }
    TextRow row{w.word("a row"), ""};
    if (!w.done()) row.right = w.word("a name");
    d.block.rows.push_back(std::move(row));
    return true;
  }

  void statement(Words& w) {
    if (credits_row(w)) return;
    if (w.take("scene")) {
      close_blocks();
      read_scene(w);
    } else if (w.take("page")) {
      close_blocks();
      read_page(w);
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
    } else if (w.take("font")) {
      read_font(w);
    } else if (w.w[0] == "titles" || w.w[0] == "subtitles") {
      TextStyle& style = w.word("") == "titles" ? s.titles : s.subtitles;
      while (w.wrong.empty() && !w.done())
        if (!style_word(w, style)) w.refuse(w.found() + " where font, colour or size may");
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
      w.refuse(
          "\"" + w.w[0] +
          "\" may not stand before the first `scene` or `page`: there come movie, by, game, map, "
          "picture, fov, sensor, config, set, font, titles, subtitles, demo, player, mark, "
          "actor, prop and camera");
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
  void check_font(int at, const std::string& name) {
    if (name.empty() || s.font(name) || charset::find_font(name)) return;
    std::string own;
    for (const charset::FontInfo& f : charset::fonts()) own += std::string(" ") + f.name;
    bad(at, "there is no font \"" + name + "\"; name a file above: font " + name +
                " <file>, or use one of" + own);
  }
  void check(const std::vector<Direction>& ds) {
    for (const Direction& d : ds) {
      check_font(d.line, d.block.style.font);
      for (const Place& p : d.places) check(d.line, p);
      for (const Place& p : d.via) check(d.line, p);
      if (d.verb == Verb::follow && s.actor(d.places[0].name) < 0)
        bad(d.line, "a camera follows an actor, a prop or something shot; \"" + d.places[0].name +
                        "\" is none of them");
      check(d.line, d.facing);
      check(d.inside);
    }
  }

  // Whether anything on the map has to do with him: then he needs a place there.
  static bool names(const std::vector<Direction>& ds, const std::string& who) {
    const auto is = [&](const Place& p) { return p.name == who; };
    return std::ranges::any_of(ds, [&](const Direction& d) {
      return d.who == who || std::ranges::any_of(d.places, is) || std::ranges::any_of(d.via, is) ||
             is(d.facing.toward) || names(d.inside, who);
    });
  }
  bool on_the_map(const std::string& who) const {
    const auto is = [&](const Place& p) { return p.name == who; };
    return std::ranges::any_of(
               s.scenes, [&](const auto& x) { return !x.page && names(x.directions, who); }) ||
           std::ranges::any_of(s.marks, [&](const auto& m) { return is(m.facing.toward); }) ||
           std::ranges::any_of(s.actors,
                               [&](const auto& a) { return is(a.at) || is(a.facing.toward); }) ||
           std::ranges::any_of(s.cameras, [&](const auto& c) {
             return c.follows == who || is(c.at) || is(c.facing.toward) ||
                    std::ranges::any_of(c.looks_at, is) || std::ranges::any_of(c.focus_on, is);
           });
  }

  // `only upright <line>`, `only wide <line>`: the line alone is left, and whether it counts.
  bool for_this_shape(Words& w) {
    if (!w.take("only")) return true;
    s.shaped = true;
    const bool upright = w.take("upright");
    if (!upright && !w.take("wide")) {
      w.refuse("`only` is followed by upright or wide, then the line: only upright cut to close");
      return false;
    }
    w.w.erase(w.w.begin(), w.w.begin() + 2);
    w.in_quotes.erase(w.in_quotes.begin(), w.in_quotes.begin() + 2);
    w.i = 0;
    if (w.w.empty()) {
      w.refuse("a line must follow `only upright`");
      return false;
    }
    for (size_t i = 0; i < w.w.size(); i++)
      for (const char* block : {"together", "credits", "end", "scene", "page"})
        if (!w.in_quotes[i] && w.w[i] == block && (i == 0 || w.w[0] == "at")) {
          w.refuse("`only` stands before a line that is whole by itself, not before `" + w.w[i] +
                   "`");
          return false;
        }
    return upright == s.upright;
  }

  void read(std::string_view text) {
    for (const auto& [n, raw] : input::text::lines(text)) {
      line = n;
      Words w = read_words(raw);
      if (w.w.empty()) continue;
      const bool here = for_this_shape(w);
      if (here) statement(w);
      if (here && w.wrong.empty() && !w.done())
        w.refuse("nothing more may follow, but " + w.found());
      if (!w.wrong.empty()) bad(line, w.wrong);
    }
    close_blocks();
    const bool staged =
        std::ranges::any_of(s.scenes, [](const auto& x) { return x.demo.empty() && !x.page; });
    check_font(1, s.titles.font);
    check_font(1, s.subtitles.font);
    if (s.map.empty() && staged) bad(1, "say which map it plays on: map <name>");
    if (s.cameras.empty() && staged) bad(1, "a film needs a camera: camera <name> at <x> <y> <z>");
    if (s.scenes.empty()) bad(1, "a film needs a scene: scene \"<name>\"");
    for (const MarkLine& m : s.marks) check(m.line, m.facing);
    for (const ActorLine& a : s.actors)
      if (a.player.empty()) check(a.line, a.at), check(a.line, a.facing);
    // Someone only pages show needs no place, and is in no scene.
    for (ActorLine& a : s.actors) {
      if (!a.player.empty() || a.flies || a.at.given) continue;
      a.hidden = true;
      if (on_the_map(a.name))
        bad(a.line, "say where \"" + a.name + "\" is: at <mark>, or at <x> <y> <z>");
    }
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

const FontLine* Script::font(std::string_view name) const {
  const int i = index_of(fonts, name);
  return i < 0 ? nullptr : &fonts[static_cast<size_t>(i)];
}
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

bool read_script(std::string_view text, Script& script, std::vector<Problem>& problems,
                 bool upright) {
  script = {};
  script.upright = upright;
  Reader r{script, problems, true, 0, {}};
  r.read(text);
  if (upright) {
    script.picture = capture::kPhoneShape;
    script.sensor *= capture::kTurned;
  }
  std::ranges::stable_sort(problems, {}, &Problem::line);
  return r.ok;
}

}  // namespace ge::movie
