// LAB `console`: the drop-down console (engine/console/view.hpp) LOOKED AT, drawn on the CPU from
// the same model the game's 2D layer will draw: a scripted session (a server's messages, chat to
// all, the team and one player, a game event, commands typed and their output, a half-typed
// line) drawn by the 2D layer (ui/console.hpp) and pictured down, one wheel notch back, down in
// each charset `con_font` names, half-way through its slide and closed with the notify lines over
// the game, then autocomplete: the list under the input line, a row selected, and Enter on a cvar
// waiting for its value, the chat line a `messagemode3` opens (console/talk.hpp), and a `+` typed
// on a plain command (dropped) beside a button's, and undo and redo after a line of several
// settings, and `type` on a preset, a level of it and an alias. Each kind of line has its colour.
// Jobs running in the background stand at the top right (core/busy.hpp).
// The metrics count the lines by kind and the slide's frames.
//
// ge:summary Lab: the drop-down console pictured down, sliding and closed, lines coloured by kind
// ge:keywords lab console view drop-down picture scrollback chat notify slide tilde
// ge:keywords autocomplete suggestion hint con_font charset font chat-line messagemode say_near
// ge:keywords undo redo type preset busy background-jobs
// ge:skill console labs
// ge:test tests/console_view_test.cpp
#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

#include "charset/charset.hpp"
#include "console/preset.hpp"
#include "console/talk.hpp"
#include "console/type.hpp"
#include "console/view.hpp"
#include "lab/lab.hpp"
#include "ui/console.hpp"
#include "ui/raster.hpp"

namespace {

namespace con = ge::console;
using ge::lab::Picture;
using ge::lab::Rgba;

// A stand-in for the game behind: a sky over a snow slope with a few trees.
Picture backdrop(int w, int h) {
  Picture p = ge::lab::create_picture(w, h, {0, 0, 0});
  for (int y = 0; y < h; ++y) {
    const double t = static_cast<double>(y) / h;
    const auto c = Rgba{static_cast<uint8_t>(70 + 90 * t), static_cast<uint8_t>(120 + 80 * t),
                        static_cast<uint8_t>(200 + 40 * t)};
    ge::lab::fill_rect(p, 0, y, w, 1, c);
  }
  for (int x = 0; x < w; ++x) {
    const double top = h * 0.45 + 0.25 * x;
    ge::lab::fill_rect(p, x, top, 1, h - top, {236, 240, 248});
  }
  for (int k = 0; k < 9; ++k) {
    const double x = 90 + 130.0 * k, base = h * 0.45 + 0.25 * x + 40 + 9 * (k % 3);
    for (int r = 0; r < 40; ++r)
      ge::lab::fill_rect(p, x - r * 0.45, base - 60 + r * 1.4, r * 0.9, 2, {30, 70, 45});
  }
  return p;
}

// The console over `p` as the view stands, drawn by the 2D layer (ui/console.hpp) through the
// CPU raster: the same draw list the GPU pass draws in the game.
void draw(Picture& p, const con::ConsoleView& v,
          const std::vector<ge::core::BusyRow>* busy = nullptr) {
  ge::ui::Image img;
  img.width = p.width, img.height = p.height;
  img.rgba = std::move(p.rgba);
  ge::ui::DrawList dl;
  dl.begin(img.width, img.height);
  ge::ui::ConsoleStyle style;
  style.busy = busy;
  ge::ui::draw_console(dl, v, style);
  ge::ui::render(dl, img);
  p.rgba = std::move(img.rgba);
}

std::string upper(std::string s) {
  for (char& ch : s) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  return s;
}

// The scripted session: what a multiplayer evening's console holds.
void play_session(con::Console& c, con::ConsoleView& v) {
  c.cvars().add({.name = "r_bloom",
                 .fallback = "0.04",
                 .flags = con::kArchive,
                 .help = "the share of the glow round bright light"});
  c.cvars().add({.name = "sv_maxclients",
                 .fallback = "16",
                 .flags = con::kServer | con::kServerInfo,
                 .help = "the most players the server takes"});
  for (const auto& [name, value] :
       {std::pair{"sv_deathmatch", "0"}, std::pair{"sv_maxspeed", "320"},
        std::pair{"sv_mapcycle", "maps.cfg"}, std::pair{"sv_hostname", "north bowl"}})
    c.cvars().add({.name = name,
                   .fallback = value,
                   .flags = con::kServer | con::kServerInfo,
                   .kind = value[0] >= 'a' ? con::CvarKind::text : con::CvarKind::number});
  c.execute("alias sv_dm \"exec dm.cfg\"");
  c.execute("name Niclas; con_chat 1; con_bgalpha 0.88");
  auto line = [&](con::LineKind k, const char* text) {
    v.frame(0.5);
    v.add(k, text);
  };
  line(con::LineKind::server, "hosting on lan:27500 (free ride, 6 of 16)");
  line(con::LineKind::server, "Ada entered the game");
  line(con::LineKind::chat, "Ada: anyone up for the north bowl?");
  v.type("on my way, meet at the lift top");
  v.key(con::EditKey::enter);
  line(con::LineKind::team, "(Bo): powder under the cliffs, go left");
  line(con::LineKind::whisper, "[from Ada]: race you down");
  c.execute("whisper Ada you are on");
  c.execute("say_near wait for me at the cornice");
  line(con::LineKind::event, "gate 12 missed: +2 s");
  v.type("/r_bloom 0.1");
  v.key(con::EditKey::enter);
  c.run();
  v.type("/help r_bloom");
  v.key(con::EditKey::enter);
  c.run();
  for (const char* typed : {"/sv_deathmatch 1", "/sv_deathmatch 1", "/sv_maxclients 12"}) {
    v.type(typed);
    v.key(con::EditKey::enter);
  }
  c.run();
  line(con::LineKind::server, "Bo left the game");
  line(con::LineKind::event, "a record: 1:42.37 on seed 38");
  v.type("/sv_dea");
}

void run(ge::lab::Lab& lab) {
  const int w = static_cast<int>(lab.arg_num("width"));
  const int h = static_cast<int>(lab.arg_num("height"));
  con::Console c;  // a listen game: the host sets the server's cvars
  con::ConsoleView v(c);
  con::Talk talk;  // a multiplayer game's chat (console/talk.hpp)
  con::add_talk(c, v, talk, {.whisper = true});
  play_session(c, v);

  // Down: the toggle, then frames until it rests.
  c.key("`", true);
  c.run();
  int frames = 0;
  while (v.drop() < 1 && frames < 1000) {
    v.frame(1.0 / 60);
    ++frames;
  }
  lab.metric("slide.frames_at_60hz", frames, "frames");
  Picture down = backdrop(w, h);
  draw(down, v);
  const std::vector<std::pair<std::string, std::string>> inputs = {
      {"size", std::to_string(w) + "x" + std::to_string(h)},
      {"con_height", "0.5"},
      {"con_speed", "3"},
      {"con_bgalpha", "0.88"}};
  lab.shot({"down", "THE CONSOLE DOWN",
            "The tilde pressed: the console covers con_height of the screen over the game on a "
            "panel at con_bgalpha, its scrollback above the input line, which "
            "holds a half-typed /sv_dea: Tab would take the dim rest of sv_deathmatch, the one "
            "listed under it.",
            "server lines yellow, chat green, team cyan, nearby pale green, whispers magenta, "
            "events orange, typed "
            "commands white after ], output grey; the newest line just over the input line",
            inputs},
           down);

  // The wheel turned one notch back over the open console: three lines up the scrollback, the
  // input line kept; Ctrl-End brings the newest lines back.
  v.wheel(1);
  Picture wheeled = backdrop(w, h);
  draw(wheeled, v);
  lab.shot({"wheel",
            "THE WHEEL: ONE NOTCH BACK",
            "The mouse wheel over the open console scrolls its lines three a notch (a page with "
            "Ctrl held, the typed lines with Shift); Ctrl-Home and Ctrl-End go to the oldest and "
            "the newest.",
            "the three newest lines of the shot before gone below the input line, three older "
            "ones shown at the top",
            {{"wheel", "1 notch up"}}},
           wheeled);
  lab.metric("wheel.scroll_lines", v.scroll(), "lines");
  v.key(con::EditKey::bottom);

  // Jobs running in the background, at the panel's top right.
  const std::vector<ge::core::BusyRow> jobs = {{"Upscaling HUD", 0.42}, {"Reading demos", -1}};
  Picture busy = backdrop(w, h);
  draw(busy, v, &jobs);
  lab.shot({"busy",
            "WHAT RUNS IN THE BACKGROUND",
            "Jobs that take seconds or minutes beside the game (core/busy.hpp) stand at the "
            "console's top right while it is down: a few words, a bar, the share done.",
            "Upscaling HUD with its bar 42% full, and Reading demos, which cannot say how far it "
            "is, with a piece of its bar lit",
            {{"jobs", "2"}}},
           busy);

  // The same console in every charset con_font names.
  for (const ge::charset::FontInfo& f : ge::charset::fonts()) {
    c.execute(std::string("con_font ") + f.name);
    Picture shot = backdrop(w, h);
    draw(shot, v);
    lab.shot({std::string("font-") + f.name,
              "CON_FONT " + upper(f.name),
              std::string("The console down in the ") + f.name + " charset: " + f.look + ".",
              f.pixel ? "a pixel font: every glyph whole blocks of its 8x16 grid, nothing blurred"
                      : "every glyph the same width, the input line's hint lined up under it",
              {{"con_font", f.name}}},
             shot);
  }
  c.execute("con_font mono");

  // Half-way through closing.
  v.toggle();
  v.frame(0.5 / 3 * 0.5);
  Picture mid = backdrop(w, h);
  draw(mid, v);
  lab.shot({"sliding", "THE CONSOLE SLIDING UP",
            "Escape or the tilde again: the panel slides up at con_speed screens a second; here "
            "half-way.",
            "the panel's bottom edge at about a quarter of the screen, the lines moving with it",
            inputs},
           mid);

  // Closed: a chat line and an event arrive, shown as the notify lines.
  for (int k = 0; k < 300; ++k) v.frame(1.0 / 60);
  v.add(con::LineKind::chat, "Ada: see you at the bottom");
  v.add(con::LineKind::event, "gate 14 taken, 0.8 s up");
  Picture closed = backdrop(w, h);
  draw(closed, v);
  lab.shot({"closed", "CLOSED: THE NOTIFY LINES",
            "The console up: the newest lines (at most con_notify_lines, younger than "
            "con_notify_time) show at the top of the game.",
            "two lines at the top left over a dark band, nothing else of the console", inputs},
           closed);

  // The chat line: U pressed in the game (messagemode3), a line to the players near half-typed.
  c.key("u", true);
  c.run();
  v.type("rope down on the left");
  v.key(con::EditKey::left);
  Picture chat_line = backdrop(w, h);
  draw(chat_line, v);
  lab.shot({"chat-line",
            "THE CHAT LINE: NEARBY",
            "U in the game opens the chat line for the players near (messagemode3; T everyone, Y "
            "the team): the console stays up, the line typed under the notify lines, Enter says "
            "it with say_near and Escape drops it.",
            "\"Nearby:\" in pale green, the typed text white, the cursor one letter from the end",
            {{"key", "u"}, {"command", "messagemode3"}}},
           chat_line);
  if (!v.chatting() || v.chat_to() != con::ChatTo::nearby)
    lab.fail("U did not open the chat line for the players near",
             "run tests/console_talk_test.cpp; skill: console");
  v.key(con::EditKey::escape);

  // Open again: the suggestions while a name is typed, the most submitted first.
  v.toggle();
  for (int k = 0; k < 60; ++k) v.frame(1.0 / 60);
  for (int k = 0; k < 4; ++k) v.key(con::EditKey::backspace);  // "/sv_dea" -> "/sv"
  v.type("_");
  const std::vector<std::pair<std::string, std::string>> typed = {
      {"typed", "/sv_"}, {"submitted", "sv_deathmatch twice, sv_maxclients once"}};
  Picture suggest = backdrop(w, h);
  draw(suggest, v);
  lab.shot({"suggest", "AUTOCOMPLETE: THE LIST",
            "/sv_ typed: every cvar, alias and command it starts is listed under the input line, "
            "the most submitted first (then the shortest), at most con_suggest of them, and the "
            "top one's rest is the dim hint Tab takes.",
            "sv_deathmatch first (2 uses), sv_maxclients second (1), then the rest shortest "
            "first; cvars show their value after =, the alias its body after :",
            typed},
           suggest);
  lab.metric("suggest.count", static_cast<double>(v.suggestions().size()), "names");

  v.key(con::EditKey::down);
  v.key(con::EditKey::down);
  Picture select = backdrop(w, h);
  draw(select, v);
  lab.shot({"select", "AUTOCOMPLETE: DOWN TWICE",
            "Down moves through the list and the hint follows the selected row; Enter on a cvar "
            "fills in its name for the value, Enter on a command or an alias runs it.",
            "the second row lit, the hint after /sv_ now its rest", typed},
           select);
  v.key(con::EditKey::enter);
  Picture value = backdrop(w, h);
  draw(value, v);
  lab.shot({"value", "AUTOCOMPLETE: ENTER ON A CVAR",
            "Enter on the selected cvar: its name is in the input line with a blank after it, "
            "waiting for the value; the list is gone.",
            "the input line reads ] /<name> with the cursor after the blank", typed},
           value);
  if (v.input().empty() || v.input().back() != ' ') {
    lab.fail("Enter on a selected cvar did not fill in its name for a value",
             "run tests/console_view_test.cpp; skill: console");
  }

  // A setting of a few values offers them once its name is typed; a game's spelling says whose.
  c.cvars().add({.name = "r_tone",
                 .fallback = "modern",
                 .help = "How the world is drawn.",
                 .kind = con::CvarKind::text,
                 .values = "classic: the original look; modern: lit and shaded (the default)"});
  c.cvars().add_synonym("gl_tone", "r_tone");
  for (v.key(con::EditKey::end); !v.input().empty();) v.key(con::EditKey::backspace);
  v.type("/r_tone ");
  Picture choices = backdrop(w, h);
  draw(choices, v);
  lab.shot({"choices",
            "AUTOCOMPLETE: A SETTING'S VALUES",
            "A setting with a few values, typed with a blank after it: its values are the list, "
            "each with what it does, the one it has now marked; Tab or Enter takes one.",
            "classic and modern under the blank, modern's row ending (now)",
            {{"typed", "/r_tone "}}},
           choices);
  for (v.key(con::EditKey::end); !v.input().empty();) v.key(con::EditKey::backspace);
  v.type("/gl_t");
  Picture spelling = backdrop(w, h);
  draw(spelling, v);
  lab.shot({"spelling",
            "AUTOCOMPLETE: A GAME'S SPELLING",
            "A game's own name for one of the engine's settings is listed too, with the setting's "
            "value, its few values and the name it stands for; the engine's name lists the "
            "game's.",
            "gl_tone = modern (classic, modern) alias of r_tone",
            {{"typed", "/gl_t"}}},
           spelling);
  lab.metric("suggest.choices", static_cast<double>(v.suggestions().size()), "names");

  // A word that starts few names: the wider steps' names under them.
  const auto named = [&c](const char* name, const char* now, const char* help) {
    c.cvars().add({.name = name, .fallback = now, .help = help});
  };
  named("breath", "0", "Whether players' breath shows in cold air.");
  named("breath_size", "1", "How large each puff is.");
  named("r_breath", "1", "How thick the puffs are drawn.");
  named("r_burn_heat_height", "24", "How far the air shimmers over a fire.");
  named("s_swim", "1", "How loud a swimmer is. The last gasps of breath are never quieter.");
  for (v.key(con::EditKey::end); !v.input().empty();) v.key(con::EditKey::backspace);
  v.type("/breath");
  Picture wider = backdrop(w, h);
  draw(wider, v);
  lab.shot({"wider",
            "AUTOCOMPLETE: FOUND MORE WIDELY",
            "Under the names the word starts come those that contain it, then those with its "
            "letters in that order, then those whose help says it, each name once.",
            "breath, breath_size, r_breath, r_burn_heat_height, then s_swim with its help's words",
            {{"typed", "/breath"}}},
           wider);
  lab.metric("suggest.wider", static_cast<double>(v.suggestions().size()), "names");

  // Joining a game in remote mode: the foot shows the file coming over the input line's `#`.
  c.add_command("rcon", "rcon <line>: a line for the server's console",
                [](con::Console&, const con::Args&) {});
  c.execute("remotemode");
  c.run();
  for (v.key(con::EditKey::end); !v.input().empty();) v.key(con::EditKey::backspace);
  v.type("status");
  v.set_foot("maps/dm2.bsp", 0.4);
  Picture joining = backdrop(w, h);
  draw(joining, v);
  lab.shot({"joining",
            "JOINING: THE FOOT AND REMOTE MODE",
            "A game being joined shows the file coming on the console's foot, a bar and its "
            "share; remotemode sends what is typed to the server's console, its prompt #.",
            "maps/dm2.bsp, a bar 40% full and 40% over the input line, which reads # status",
            {{"remotemode", "on"}, {"foot", "maps/dm2.bsp"}}},
           joining);
  v.set_foot("");
  c.execute("remotemode");
  c.run();
  for (v.key(con::EditKey::end); !v.input().empty();) v.key(con::EditKey::backspace);

  // Only a button takes a `+`: a command typed bare, then with a `+` (dropped, so it runs the
  // same), a button pressed, and a `+` on a name nothing knows.
  {
    con::Console pc;
    con::ConsoleView pv(pc);
    int runs = 0;
    pc.add_command("coopgame", "coopgame [bots] [skill]: a new coop game",
                   [&runs](con::Console& cc, const con::Args& a) {
                     ++runs;
                     cc.print("coop game: " + (a.size() > 1 ? a[1] : std::string("1")) +
                              " companion bots, " + (a.size() > 2 ? a[2] : std::string("average")));
                   });
    con::Button& attack = pc.add_button("attack", "fire while held");
    pc.execute("con_bgalpha 0.88");
    for (const char* entry : {"coopgame 2 expert", "+coopgame 1 novice", "+attack", "+nothing"}) {
      pv.type(entry);
      pv.key(con::EditKey::enter);
      pc.run();
    }
    pc.print(std::string("attack held: ") + (attack.down() ? "yes" : "no"));
    pc.key("`", true);
    pc.run();
    for (int k = 0; k < 120 && pv.drop() < 1; ++k) pv.frame(1.0 / 60);
    Picture plus = backdrop(w, h);
    draw(plus, pv);
    lab.shot({"plus",
              "ONLY A BUTTON TAKES A +",
              "coopgame typed bare runs; typed with a + it runs the same, the + dropped since "
              "coopgame is not a button; +attack presses the attack button; +nothing is unknown "
              "with or without its +.",
              "two coop game lines, attack held: yes, one unknown command '+nothing' line",
              {{"typed", "coopgame 2 expert, +coopgame 1 novice, +attack, +nothing"}}},
             plus);
    lab.metric("plus.coopgame_runs", runs, "runs");
    if (runs != 2 || !attack.down()) {
      lab.fail("a + on a plain command did not run it, or +attack did not press the button",
               "run tests/console_console_test.cpp (a_plus_on_a_plain_command_is_dropped); skill: "
               "console");
    }
  }

  // Undo and redo: one typed line that changed several settings (a preset) put back and changed
  // again, each setting printed.
  {
    con::Console uc;
    con::ConsoleView uv(uc);
    uc.cvars().add({.name = "r_shadows", .fallback = "1", .kind = con::CvarKind::boolean});
    uc.cvars().add({.name = "r_scale", .fallback = "1", .min = 0.25, .max = 1});
    uc.cvars().add({.name = "r_water", .fallback = "high", .kind = con::CvarKind::text});
    uc.execute("alias low \"r_shadows 0; r_scale 0.5; r_water low\"");
    uc.cvars().set("con_bgalpha", "0.88", con::Source::code);  // the game's own: no step
    for (const char* entry : {"low", "r_scale 1", "undo", "undo", "undo", "redo"}) {
      uv.type(entry);
      uv.key(con::EditKey::enter);
      uc.run();
    }
    uc.key("`", true);
    uc.run();
    for (int k = 0; k < 120 && uv.drop() < 1; ++k) uv.frame(1.0 / 60);
    Picture undo = backdrop(w, h);
    draw(undo, uv);
    lab.shot({"undo",
              "UNDO AND REDO: A LINE IS A STEP",
              "low (an alias) changes three settings in one line, r_scale 1 one more; undo puts "
              "back the last line's, again the line before, each setting printed with the value it "
              "leaves and the one it had; a third undo finds nothing; redo changes low's three "
              "again.",
              "Undid r_scale 1: 1 setting, Undid low: 3 settings, Nothing to undo., Redid low: 3 "
              "settings, each with its settings under it",
              {{"typed", "low, r_scale 1, undo, undo, undo, redo"}}},
             undo);
    lab.metric("undo.steps_left", static_cast<double>(uc.undo_steps().size()), "steps");
    if (uc.undo_steps().size() != 1 || uc.cvars().find("r_water")->value != "low") {
      lab.fail("undo and redo did not leave low's step done and one step to undo",
               "run tests/console_undo_test.cpp; skill: console");
    }
  }

  // Type: what a preset sets, level by level, what one level would change, and an alias opened
  // down to the preset it calls.
  {
    static constexpr con::PresetRow kRows[] = {
        {"r_tone", "classic classic modern modern"}, {"r_scale", "1       1       0.75   1"},
        {"r_shadows", "0       0       1      1"},   {"r_water", "low     low     medium high"},
        {"r_bloom", "0       0       0      1"},
    };
    static constexpr con::PresetTable kTable{"r_quality", 4, kRows};
    con::Console tc;
    con::ConsoleView tv(tc);
    tc.cvars().add({.name = "r_tone", .fallback = "modern", .kind = con::CvarKind::text});
    tc.cvars().add({.name = "r_scale", .fallback = "1", .min = 0.25, .max = 1});
    tc.cvars().add({.name = "r_shadows", .fallback = "1", .kind = con::CvarKind::boolean});
    tc.cvars().add({.name = "r_water", .fallback = "high", .kind = con::CvarKind::text});
    tc.cvars().add({.name = "r_bloom", .fallback = "1", .kind = con::CvarKind::boolean});
    con::add_preset_command(tc, kTable, "r_quality <level>: The picture's quality.");
    for (const auto& [cvar, setting] :
         {std::pair{"con_bgalpha", "0.88"}, std::pair{"con_height", "0.9"}})
      tc.cvars().set(cvar, setting, con::Source::code);
    tc.execute("alias racemode \"r_quality 1; echo race mode\"");
    tc.execute("r_quality 2");
    for (const char* entry : {"type r_quality", "type r_quality 3", "type racemode"}) {
      tv.type(entry);
      tv.key(con::EditKey::enter);
      tc.run();
    }
    tc.key("`", true);
    tc.run();
    for (int k = 0; k < 120 && tv.drop() < 1; ++k) tv.frame(1.0 / 60);
    Picture answered = backdrop(w, h);
    draw(answered, tv);
    lab.shot({"type",
              "TYPE: WHAT A NAME IS AND WHAT IT SETS",
              "type r_quality shows the preset as a grid, a row a setting and a column a level, "
              "with the value each has now; type r_quality 3 lists what level 3 would change, from "
              "now to then, and sets nothing; type racemode opens the alias and the preset it "
              "calls.",
              "the grid with now, the 3 settings level 3 would change, the alias opened",
              {{"typed", "type r_quality, type r_quality 3, type racemode"}}},
             answered);
    const std::vector<std::string> would = con::type_answer(tc, "r_quality", "3");
    lab.metric("type.would_change", static_cast<double>(would.size() - 1), "lines");
    if (tc.cvars().find("r_bloom")->value != "0" ||
        would.front() != "r_quality 3 would change 3 of its 5 settings, from now to then:") {
      lab.fail("type changed a setting, or level 3's changes are not the three expected",
               "run tests/console_type_test.cpp; skill: console");
    }
  }

  int counts[8] = {};
  for (const con::ViewLine& l : v.lines()) ++counts[static_cast<int>(l.kind)];
  for (int k = 0; k < 8; ++k)
    lab.metric("lines." + std::string(con::line_kind_name(static_cast<con::LineKind>(k))),
               counts[k], "lines");
  if (counts[static_cast<int>(con::LineKind::whisper)] != 2) {
    lab.fail("the session's whispers did not both reach the scrollback",
             "run tests/console_view_test.cpp; skill: console");
  }
}

const ge::lab::LabSpec kSpec{
    "console",
    ge::lab::LabKind::picture,
    "engine",
    "engine/console/view.hpp",
    "console",
    "What does the drop-down console look like down, sliding and closed, with every kind of line?",
    {
        {"width", "1280", "the picture's width, px"},
        {"height", "720", "the picture's height, px"},
    },
    "--width=640 --height=360",
    run,
};

GE_LAB(kSpec);

}  // namespace
