// THE MICROPHONE'S ROWS ON AN AUDIO PAGE, the same in every game: Microphone (each one the system
// has, and its default), Hear Yourself (the test: your own voice as the others get it) and, while
// it is on, a line that says what is wrong when something is. Beside the test, and beside the
// sensitivity's own row when the page has one, a live meter: the voice's level, the level it has
// to pass to be sent, lit while it does.
//
// The rows know no device: the game's `MicDesk` does (platform/microphone.hpp is one). Use: `add`
// the rows to the page once, `refresh` each frame before the menu's input, `handle` its events.
// The test ends when its page is left.
//
// ge:summary The audio page's microphone rows: the device, hear yourself, its meter and its words
// ge:keywords mic-rows audio-page microphone-choice mic-test hear-yourself level-meter sensitivity
// ge:keywords voice_device voice_test voice_threshold mic-desk input-device
// ge:skill ui audio
// ge:test tests/ui_mic_rows_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "ui/menu.hpp"

namespace ge::ui {

struct MicMeter {
  float level_db = -120;
  float opens_db = -120;  // the level that is sent; -120: every level is
  bool open = false;      // it is being sent now
};

// The game's microphone, as the rows ask it.
class MicDesk {
 public:
  virtual ~MicDesk() = default;
  virtual const std::vector<std::string>& devices() = 0;  // without the system's default
  virtual std::string device() const = 0;                 // the one chosen; "": the default
  virtual void choose(const std::string& name) = 0;
  virtual bool testing() const = 0;
  virtual void test(bool on) = 0;
  virtual MicMeter meter() const = 0;
  virtual std::string words() const = 0;  // what is wrong, for the player; "": nothing
};

// The words, each replaceable by a game's own strings.
struct MicWords {
  std::string device = "Microphone", usual = "System Default", gone = " (not connected)";
  std::string test = "Hear Yourself",
              hint = "Your voice as the others hear it. Nobody else hears the test.";
};

class MicRows {
 public:
  static constexpr std::string_view kDevice = "mic_device", kTest = "mic_test", kSays = "mic_says";

  // Both references outlive this. `add` puts the rows on `page` after the item `after` ("": at the
  // page's end); `sensitivity` names the page's own row that the meter is shown beside too.
  MicRows(Menu& menu, MicDesk& desk, MicWords words = {});
  bool add(std::string_view page, std::string_view after = {},
           std::string_view sensitivity = "voice_threshold");
  void refresh();
  void handle(const std::vector<MenuEvent>& events);

 private:
  Menu& menu_;
  MicDesk& desk_;
  MicWords words_;
  std::string page_, sensitivity_;
  std::vector<std::string> listed_;  // the device behind each choice; "" the default
};

// The meter in `place`: -60 dB at its left, 0 at its right.
void draw_mic_meter(DrawList& dl, const Rect& place, const MicMeter& m, float opacity);

}  // namespace ge::ui
