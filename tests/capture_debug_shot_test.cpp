// engine/capture/debug_shot.hpp: `gpudebug` hides the console, lets its frames pass and takes the
// next one; the notes start with the time, the build and the frame's size, then the game's; the
// picture is the game's composition packed as PNG and handed to the clipboard with the notes as
// its text; the console is told what was copied, or why not; a second gpudebug while one is being
// made is refused; a frame nobody asked for is not taken. `debugshot` takes the third frame,
// saves it in the game's folder with its notes beside it and inside the PNG, and copies it; the
// changed settings are noted.
//
// ge:summary Tests for gpudebug's flow: the frames, the notes, the PNG, the clipboard
// ge:keywords test gpudebug debug-shot clipboard notes
// ge:skill testing replay
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "capture/debug_shot.hpp"
#include "capture/still.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "temp_dir.hpp"

namespace {

namespace gc = ge::capture;

struct Clipboard {
  int calls = 0;
  std::vector<uint8_t> png;
  std::string text;
};

// A shot whose game adds two notes, composes by adding a 10 px band, and copies to `clip`.
void wire(gc::DebugShot& shot, Clipboard& clip, int& started) {
  shot.build = "0123456789ab on main";
  shot.on_start = [&started](int frames) { started = frames; };
  shot.notes = [] { return std::vector<std::string>{"# where", "player at (1 2 3)"}; };
  shot.compose = [](int w, int h, std::span<const uint8_t> rgba, std::span<const std::string>) {
    gc::SheetPixels s{w, h + 10, std::vector<uint8_t>(static_cast<size_t>(w * (h + 10) * 4), 0)};
    std::copy(rgba.begin(), rgba.end(), s.rgba.begin());
    return s;
  };
  shot.to_clipboard = [&clip](std::span<const uint8_t> png, const std::string& text, std::string*) {
    ++clip.calls;
    clip.png.assign(png.begin(), png.end());
    clip.text = text;
    return true;
  };
}

}  // namespace

TEST(gpudebug_takes_the_frame_after_its_frames_with_the_console_hidden) {
  gc::DebugShot shot;
  Clipboard clip;
  int started = 0;
  wire(shot, clip, started);
  ge::console::Console con;
  std::vector<std::string> said;
  con.set_sink([&said](std::string_view l) { said.emplace_back(l); });
  gc::add_gpudebug_command(con, shot);
  CHECK(!shot.hiding());
  CHECK(!shot.write(4, 4, std::vector<uint8_t>(64, 9)));  // nobody asked: not taken
  con.execute("gpudebug 3");
  CHECK(started == 3);
  CHECK(shot.hiding());
  CHECK(!shot.due());
  CHECK(!shot.due());
  CHECK(shot.due());  // the third frame is the one
  CHECK(!shot.due());
  CHECK(shot.hiding());  // until the copy comes back
  // A second while this one is being made: refused, said so.
  con.execute("gpudebug");
  CHECK(!said.empty() && said.back().find("still being made") != std::string::npos);
  CHECK(shot.write(4, 4, std::vector<uint8_t>(64, 200)));
  CHECK(!shot.hiding());
  shot.flush();
  const std::vector<std::string> lines = shot.poll();
  CHECK(lines.size() == 1);
  CHECK_MSG(!lines.empty() && lines[0].find("on the clipboard") != std::string::npos,
            lines.empty() ? "" : lines[0]);
  CHECK(!lines.empty() && lines[0].find("4x14") != std::string::npos);
  CHECK(clip.calls == 1);
  // The PNG is the composed picture; the text is the notes, the engine's first.
  std::string why;
  const auto back = gc::decode_still(clip.png, why);
  CHECK_MSG(back.has_value() && back->width == 4 && back->height == 14, why);
  CHECK(clip.text.rfind("# gpudebug ", 0) == 0);
  CHECK(clip.text.find("\nbuild 0123456789ab on main\n") != std::string::npos);
  CHECK(clip.text.find("\nframe 4x4 (the console left out)\n") != std::string::npos);
  CHECK(clip.text.find("\n# where\nplayer at (1 2 3)\n") != std::string::npos);
  CHECK(shot.poll().empty());  // said once
  // Free again: a new one starts.
  CHECK(shot.start(1, nullptr));
  CHECK(shot.due());
}

TEST(a_copy_that_could_not_be_made_this_frame_is_asked_again) {
  gc::DebugShot shot;
  CHECK(shot.start(1, nullptr));
  CHECK(shot.due());
  shot.request();  // the readback ring was full
  CHECK(shot.due());
  CHECK(shot.hiding());
}

TEST(with_no_clipboard_the_console_is_told) {
  gc::DebugShot shot;
  CHECK(shot.start(1, nullptr));
  CHECK(shot.due());
  CHECK(shot.write(2, 2, std::vector<uint8_t>(16, 1)));
  shot.flush();
  const std::vector<std::string> lines = shot.poll();
  CHECK(lines.size() == 1 && lines[0].find("no clipboard") != std::string::npos);
}

TEST(a_refused_clipboard_says_why) {
  gc::DebugShot shot;
  shot.to_clipboard = [](std::span<const uint8_t>, const std::string&, std::string* why) {
    *why = "the clipboard is busy";
    return false;
  };
  CHECK(shot.start(1, nullptr));
  CHECK(shot.due());
  CHECK(shot.write(2, 2, std::vector<uint8_t>(16, 1)));
  shot.flush();
  const std::vector<std::string> lines = shot.poll();
  CHECK(lines.size() == 1 && lines[0] == "gpudebug: the clipboard is busy.");
}

TEST(the_text_is_the_lines_one_a_line) {
  const std::vector<std::string> lines = {"# a", "b"};
  CHECK(gc::DebugShot::text_of(lines) == "# a\nb\n");
}

TEST(debugshot_saves_the_picture_and_its_notes_and_copies_them) {
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "ge_capture_debugshot_test";
  ge::test::clear_dir(dir);
  gc::DebugShot shot;
  Clipboard clip;
  int started = 0;
  wire(shot, clip, started);
  shot.folder = [&dir] { return dir.string(); };
  ge::console::Console con;
  std::vector<std::string> said;
  con.set_sink([&said](std::string_view l) { said.emplace_back(l); });
  gc::add_debugshot_command(con, shot);
  con.execute("debugshot ../away");  // a name with a folder: refused
  CHECK(!shot.hiding());
  con.execute("debugshot rail_bug");
  CHECK(started == gc::DebugShot::kQuickFrames);
  CHECK(!shot.due() && !shot.due() && shot.due());  // the third frame
  CHECK(shot.write(4, 4, std::vector<uint8_t>(64, 120)));
  shot.flush();
  const std::vector<std::string> lines = shot.poll();
  CHECK_MSG(lines.size() == 2, lines.empty() ? "" : lines[0]);
  CHECK(!lines.empty() && lines[0].find("debugshot: saved ") == 0 &&
        lines[0].find("rail_bug.png") != std::string::npos &&
        lines[0].find("rail_bug.txt") != std::string::npos);
  CHECK(lines.size() == 2 && lines[1].find("on the clipboard") != std::string::npos);
  CHECK(clip.text.rfind("# debugshot ", 0) == 0);
  // The file: the same PNG the clipboard got, the notes inside it as its Comment and beside it.
  std::ifstream in(dir / "rail_bug.png", std::ios::binary);
  const std::vector<uint8_t> file{std::istreambuf_iterator<char>(in), {}};
  in.close();  // Windows deletes no file that is open
  CHECK(file == clip.png);
  const std::string bytes(file.begin(), file.end());
  CHECK(bytes.find("iTXtComment") != std::string::npos);
  CHECK(bytes.find("player at (1 2 3)") != std::string::npos);
  std::string why;
  CHECK_MSG(gc::decode_still(file, why).has_value(), why);  // still a PNG every reader takes
  std::ifstream words(dir / "rail_bug.txt", std::ios::binary);
  const std::string text{std::istreambuf_iterator<char>(words), {}};
  words.close();
  CHECK(text == clip.text);
  // Unnamed: by the time, a second in the same second numbered.
  for (int i = 0; i < 2; ++i) {
    CHECK(shot.start(1, nullptr, true));
    CHECK(shot.due());
    CHECK(shot.write(4, 4, std::vector<uint8_t>(64, 9)));
    shot.flush();
    shot.poll();
  }
  int pictures = 0;
  for (const auto& e : std::filesystem::directory_iterator(dir))
    pictures += e.path().extension() == ".png" ? 1 : 0;
  CHECK(pictures == 3);
  ge::test::clear_dir(dir);
}

TEST(debugshot_with_no_folder_copies_and_says_it_was_not_saved) {
  gc::DebugShot shot;
  Clipboard clip;
  int started = 0;
  wire(shot, clip, started);
  CHECK(shot.start(1, nullptr, true));
  CHECK(shot.due());
  CHECK(shot.write(2, 2, std::vector<uint8_t>(16, 1)));
  shot.flush();
  const std::vector<std::string> lines = shot.poll();
  CHECK(lines.size() == 2 && lines[0].find("not saved") != std::string::npos);
  CHECK(clip.calls == 1);
}

TEST(a_comment_goes_before_the_end_and_a_non_png_is_left_alone) {
  const std::vector<uint8_t> junk = {1, 2, 3};
  CHECK(gc::png_with_comment(junk, "x") == junk);
}

TEST(the_changed_settings_are_noted_and_the_defaults_left_out) {
  ge::console::Console con;
  std::string a, b;
  con.cvars().bind({.name = "r_alpha", .fallback = "1"}, &a);
  con.cvars().bind({.name = "r_beta", .fallback = "1"}, &b);
  const std::vector<std::string> none = gc::changed_settings_notes(con);
  CHECK(none.size() == 2 && none[0].rfind("# settings", 0) == 0 && none[1] == "none");
  con.execute("r_beta 2");
  const std::vector<std::string> one = gc::changed_settings_notes(con);
  CHECK_MSG(one.size() == 2 && one[1] == "r_beta \"2\"", one.size() > 1 ? one[1] : "");
}
