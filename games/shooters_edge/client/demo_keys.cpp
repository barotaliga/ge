// The keys shown over a demo (demo_keys.hpp).
//
// ge:summary The keys shown over a demo: the input read off a recording, a player's at a time,
// ge:summary drawn
// ge:keywords demo_keys keys-overlay keycaps mouse-path
// ge:skill replay ui shooter
// ge:test tests/shooters_edge_demo_keys_test.cpp
#include "shooters_edge/client/demo_keys.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

#include "hud/face.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/client/demo_commands.hpp"
#include "shooters_edge/client/demo_v2.hpp"

namespace shooters_edge::client {

namespace gr = ge::replay;
namespace gu = ge::ui;

namespace {

// A client recording's own commands as the track would hold them.
bool from_recording(std::span<const uint8_t> recording, DemoKeys& keys) {
  std::vector<CommandFrame> frames;
  if (!demo_commands(recording, keys.layout, frames)) return false;
  keys.commands.clear();
  for (const CommandFrame& f : frames)
    for (const gr::PlayerCommand& c : f.commands) keys.commands.push_back({f.time_ms, c});
  return !keys.commands.empty();
}

// The turn from `a` to `b`, degrees, the short way round.
float turn(float a, float b) {
  float d = b - a;
  d -= 360.0f * std::round(d / 360.0f);
  return d;
}

}  // namespace

namespace {

DemoKeys& sorted(DemoKeys& keys) {
  std::stable_sort(
      keys.commands.begin(), keys.commands.end(),
      [](const gr::TimedCommand& a, const gr::TimedCommand& b) { return a.time_ms < b.time_ms; });
  for (const gr::TimedCommand& c : keys.commands) {
    keys.ducks = keys.ducks || c.command.move[2] < 0;
    keys.held |= c.command.buttons;
  }
  return keys;
}

}  // namespace

bool track_keys(std::span<const uint8_t> file, DemoKeys& keys) {
  keys = {};
  std::string error;
  if (!gr::is_stream(file) || !gr::stream_commands(file, keys.layout, keys.commands, error) ||
      keys.commands.empty()) {
    keys = {};
    return false;
  }
  sorted(keys);
  return true;
}

bool recording_keys(std::span<const uint8_t> recording, DemoKeys& keys) {
  keys = {};
  if (!from_recording(recording, keys)) {
    keys = {};
    return false;
  }
  sorted(keys);
  return true;
}

bool demo_keys_of(std::span<const uint8_t> file, DemoKeys& keys, std::string& why) {
  if (track_keys(file, keys)) return true;
  if (gr::is_stream(file)) {
    std::vector<uint8_t> plain;
    std::string cut;
    if (unpack_demo(file, plain, cut) && recording_keys(plain, keys)) return true;
    why =
        "This recording keeps no player's keys: its server had sv_demo_inputs 0, or it was "
        "recorded before recordings kept them.";
    return false;
  }
  if (recording_keys(file, keys)) return true;
  why =
      "This recording keeps no player's keys: only a player's own recording and a server's "
      "recording with sv_demo_inputs 1 have them.";
  return false;
}

KeysNow keys_now(const DemoKeys& keys, uint32_t player, double time_s, double trail_s) {
  KeysNow now;
  const int64_t t = std::llround(time_s * 1000.0);
  const auto end =
      std::upper_bound(keys.commands.begin(), keys.commands.end(), t,
                       [](int64_t v, const gr::TimedCommand& c) { return v < c.time_ms; });
  // The player's commands from `trail_s` before the last one up to it, oldest first.
  std::vector<const gr::PlayerCommand*> trail;
  int64_t last_ms = 0;
  for (auto it = end; it != keys.commands.begin();) {
    --it;
    if (it->command.player != player) continue;
    if (trail.empty()) last_ms = it->time_ms;
    if (last_ms - it->time_ms > std::llround(trail_s * 1000.0)) break;
    trail.push_back(&it->command);
  }
  if (trail.empty()) return now;
  std::reverse(trail.begin(), trail.end());
  const gr::PlayerCommand& c = *trail.back();
  now.any = true;
  now.buttons = c.buttons;
  for (int k = 0; k < 3; k++) now.move[k] = c.move[k];
  now.select = c.select;
  for (const gr::PlayerCommand* p : trail)
    now.path_counts = now.path_counts || p->mouse[0] != 0 || p->mouse[1] != 0;
  gu::Vec2 at{};
  now.path.push_back(at);
  for (size_t i = 0; i < trail.size(); i++) {
    if (now.path_counts) {
      at.x += static_cast<float>(trail[i]->mouse[0]);
      at.y += static_cast<float>(trail[i]->mouse[1]);
    } else if (i > 0) {  // a turn left is a move left; the pitch grows looking down
      at.x -= turn(trail[i - 1]->view[1], trail[i]->view[1]);
      at.y += turn(trail[i - 1]->view[0], trail[i]->view[0]);
    } else {
      continue;
    }
    now.path.push_back(at);
  }
  return now;
}

namespace {

// A keycap: lit, a filled cap with dark letters; unlit, a dim plate with pale ones.
void cap(gu::DrawList& dl, const ge::hud::Style& style, gu::Rect r, std::string_view word, bool lit,
         float size) {
  dl.rect(r, lit ? style.ink : style.plate, size * 0.18f);
  const float text = size * 0.55f;
  const float baseline = r.y + (r.h + ge::hud::ascent(style.caption_face, text)) * 0.5f;
  ge::hud::draw_text(dl, style.caption_face, text, r.x + r.w * 0.5f, baseline, word,
                     lit ? style.shadow : style.caption, gu::Align::center);
}

}  // namespace

float draw_demo_keys(gu::DrawList& dl, const KeysNow& now, const DemoKeys& keys, float x, float y,
                     float size, const ge::hud::Style& style) {
  const gr::CommandLayout& layout = keys.layout;
  const float gap = size * 0.12f, step = size + gap;
  const auto named = [&](std::string_view name) {
    for (int b = 0; b < 32; b++)
      if (gr::button_name(layout, b) == name) return ((now.buttons >> b) & 1U) != 0;
    return false;
  };
  // The move keys: the way the command moved.
  cap(dl, style, {x + step, y, size, size}, "W", now.move[0] > 0, size);
  cap(dl, style, {x, y + step, size, size}, "A", now.move[1] < 0, size);
  cap(dl, style, {x + step, y + step, size, size}, "S", now.move[0] < 0, size);
  cap(dl, style, {x + 2 * step, y + step, size, size}, "D", now.move[1] > 0, size);
  float row = y + 2 * step;
  const float wide = 1.5f * size + gap * 0.5f;
  cap(dl, style, {x, row, wide, size}, "JUMP", named("jump") || now.move[2] > 0, size);
  cap(dl, style, {x + wide + gap, row, wide, size}, "FIRE", named("attack"), size);
  row += step;
  // Every other button the header names that someone holds in the recording, and the crouch a
  // move down is.
  std::vector<std::pair<std::string, bool>> more;
  for (int b = 0; b < 32; b++) {
    const std::string name = gr::button_name(layout, b);
    if (name.empty() || name == "attack" || name == "jump" || ((keys.held >> b) & 1U) == 0)
      continue;
    more.emplace_back(name, ((now.buttons >> b) & 1U) != 0);
  }
  if (keys.ducks) more.emplace_back("duck", now.move[2] < 0);
  float mx = x;
  for (const auto& [name, lit] : more) {
    std::string word = name;
    std::transform(word.begin(), word.end(), word.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    const float w =
        std::max(size, ge::hud::text_width(style.caption_face, size * 0.55f, word) + size * 0.4f);
    if (mx + w > x + 3 * step + 3 * step && mx > x) {  // wraps under the keys and the box
      mx = x;
      row += step;
    }
    cap(dl, style, {mx, row, w, size}, word, lit, size);
    mx += w + gap;
  }
  if (!more.empty()) row += step;
  // The pointer's path, in a box beside the keys: the newest point marked.
  const gu::Rect box{x + 3 * step + gap, y, 2 * step + size, 2 * step + size};
  dl.rect(box, style.plate, size * 0.18f);
  if (now.path.size() >= 2) {
    float extent = now.path_counts ? 40.0f : 8.0f;  // small moves stay small
    for (const gu::Vec2& p : now.path) extent = std::max({extent, std::abs(p.x), std::abs(p.y)});
    const float scale = (box.w * 0.5f - size * 0.3f) / extent;
    const gu::Vec2 centre{box.x + box.w * 0.5f, box.y + box.h * 0.5f};
    const gu::Vec2 last = now.path.back();
    std::vector<gu::Vec2> pts;
    pts.reserve(now.path.size());
    for (const gu::Vec2& p : now.path)  // the newest point at the centre
      pts.push_back({centre.x + (p.x - last.x) * scale, centre.y + (p.y - last.y) * scale});
    dl.polyline(pts, std::max(1.5f, size * 0.08f), style.caption);
  }
  dl.rect({box.x + box.w * 0.5f - size * 0.1f, box.y + box.h * 0.5f - size * 0.1f, size * 0.2f,
           size * 0.2f},
          style.accent, size * 0.1f);
  const float label = size * 0.4f;
  ge::hud::draw_text(dl, style.caption_face, label, box.x + box.w * 0.5f,
                     box.bottom() - label * 0.4f, now.path_counts ? "MOUSE" : "VIEW", style.caption,
                     gu::Align::center);
  return std::max(row, box.bottom()) - y;
}

}  // namespace shooters_edge::client
