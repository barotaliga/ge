// What a watcher of a live match types, presses and sees (live_view.hpp): the keys, the words
// and settings, and the tag over a replay.
//
// ge:summary The live view's keys, console words and settings, and the REPLAY tag
// ge:keywords replay live tv keys words demo_live demo_replay demo_replays demo_replay_speed tag
// ge:skill replay console
// ge:test tests/replay_live_view_test.cpp
#include <string>

#include "replay/live_view.hpp"
#include "ui/font.hpp"

namespace ge::replay {

bool press_live_key(const LiveView& view, ViewerFace& face, bool live, uint16_t usage,
                    double length_s, double now) {
  constexpr uint16_t kB = 5, kR = 21, kS = 22;
  if (usage == kS && view.mode == LiveMode::replay) {
    face.asks.leave = true;
  } else if (usage == kR) {
    face.asks.replay = true;
  } else if (usage == kB && live) {
    face.asks.live = true;
  } else {
    return press_key(face, usage, length_s, now);
  }
  linger(face, now);
  return true;
}

void add_live_words(console::Console& con, LiveView& view, ViewerFace& face) {
  using Args = console::Args;
  con.add_command("demo_live", "demo_live: Goes back to live in a match you watch live.",
                  [&face](console::Console&, const Args&) { face.asks.live = true; });
  con.add_command("demo_replay", "demo_replay: Shows the last big moment again.",
                  [&face, &view](console::Console& c, const Args&) {
                    if (!view.latest) c.print("Nothing to replay yet.");
                    face.asks.replay = view.latest.has_value();
                  });
  con.add_command("demo_replay_skip", "demo_replay_skip: Skips the action replay on the screen.",
                  [&face](console::Console&, const Args&) { face.asks.leave = true; });
  con.cvars().bind(
      {.name = "demo_replays",
       .fallback = "1",
       .flags = console::kArchive,
       .help = "Big moments of a match you watch, live or recorded, are shown again in "
               "slow motion when the match is quiet.",
       .kind = console::CvarKind::boolean,
       .min = 0,
       .max = 1,
       .values = "0: only when you ask for one; 1: by themselves too (the default)",
       .related = "demo_replay demo_replay_skip demo_replay_length demo_replay_speed"},
      &view.settings.replays);
  con.cvars().bind({.name = "demo_replay_speed",
                    .fallback = "0.35",
                    .flags = console::kArchive,
                    .help = "How fast a replay runs at its big moment, as a share of the match's "
                            "own pace.",
                    .kind = console::CvarKind::number,
                    .min = 0.1,
                    .max = 1,
                    .values = "0.1 very slow; 0.35 the default; 1 no slow motion",
                    .related = "demo_replays demo_replay_length"},
                   &view.settings.replay.slow_rate);
  con.cvars().bind(
      {.name = "demo_replay_length",
       .fallback = "12",
       .flags = console::kArchive,
       .help = "The longest an action replay stays on the screen, in seconds. A longer "
               "one starts later and still ends with its big moment.",
       .kind = console::CvarKind::number,
       .min = 0,
       .max = 60,
       .values = "0: no limit; 12 the default",
       .related = "demo_replays demo_replay_speed"},
      &view.settings.replay.most_s);
}

void draw_replay_tag(ui::DrawList& list, const LiveView& view, std::string_view words, float x,
                     float y, float scale) {
  if (view.mode != LiveMode::replay) return;
  constexpr std::string_view kTag = "REPLAY";
  const ui::Font& font = ui::ui_font();
  const float size = 22 * scale, pad = 10 * scale, h = 34 * scale, base = y + 25 * scale;
  const float tag_w = font.advance(kTag, size) + 2 * pad;
  if (!words.empty()) {
    const float words_w = font.advance(words, size) + 2 * pad;
    list.rect({x + tag_w, y, words_w, h}, ui::hex(0x101010, 0.8f));
    list.text(font, size, x + tag_w + pad, base, words, ui::hex(0xffffff));
  }
  list.rect({x, y, tag_w, h}, ui::hex(0xe5322d));
  list.text(font, size, x + pad, base, kTag, ui::hex(0xffffff));
}

}  // namespace ge::replay
