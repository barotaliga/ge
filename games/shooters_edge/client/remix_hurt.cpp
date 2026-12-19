// Classic remix's blood on the view and hit beep (remix_hurt.hpp), by Quake III Arena's rules.
//
// ge:summary Classic remix's blood on the view and hit beep: blows judged, the splash drawn
// ge:keywords cr_hurt cr_hitsound remix_hurt_frame draw_remix_hurt remix_hit_frame
// ge:skill shooter ui audio
// ge:test tests/shooters_edge_remix_voice_test.cpp
#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q3  // the blood and the beep are Quake III Arena's: none in a build without it
#include "shooters_edge/client/remix_hurt.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/q3/defs/q3_view.hpp"

namespace shooters_edge::client {
namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;

constexpr float kAwayU = 8;                    // the splash hangs this far before the eye
constexpr float kRadiusPerKick = 3;            // its half width, units, by the blow's kick
constexpr float kShownMost = 200.0F / 255.0F;  // its opacity as it lands

void splash(RemixHurt& h, const VoiceStanding& now, int32_t cost, bool placed) {
  h.since_ms = std::max(1, now.time_ms);
  h.kick = gc::q3_blow_kick(cost, now.health);
  h.side = h.up = 0;
  if (!placed) return;
  int32_t yaw = 0, pitch = 0;
  gc::q3_blow_bytes(now.eye - now.blow_from, yaw, pitch);  // the way the blow went
  const gc::Q3BlowPlace at = gc::q3_blow_place(yaw, pitch, now.view_angles);
  h.side = at.side;
  h.up = at.up;
}

}  // namespace

void remix_hurt_frame(RemixHurt& h, const VoiceStanding& now) {
  if (!now.seen || (h.heard && now.level != h.before.level) ||
      (h.heard && now.time_ms < h.before.time_ms)) {
    h.since_ms = 0;
    h.heard = false;
  }
  h.time_ms = now.time_ms;
  if (!now.seen) return;
  if (!h.heard) {
    h.before = now;
    h.heard = true;
    return;
  }
  const VoiceStanding& was = h.before;
  if (now.blows > was.blows && now.blow_cost > 0 && !now.dead) {
    splash(h, now, now.blow_cost, true);
    h.told_ms = now.time_ms;
  } else if (now.health < was.health && !now.dead && !was.dead &&
             now.time_ms - h.told_ms > kHurtToldAfterMs) {
    splash(h, now, was.health - now.health, false);  // no way told: the middle
  }
  h.before = now;
}

void draw_remix_hurt(ge::ui::DrawList& dl, int w, int h, const RemixHurt& hurt) {
  const int32_t since = hurt.time_ms - hurt.since_ms;
  if (hurt.since_ms == 0 || hurt.kick <= 0 || since < 0 || since >= kHurtShownMs ||
      hurt.picture.empty())
    return;
  // A 90 degree view: the eye's half width across at the splash's distance.
  const float per_unit = static_cast<float>(w) / 2 / kAwayU;
  const float x = static_cast<float>(w) / 2 + hurt.side * kAwayU * per_unit;
  const float y = static_cast<float>(h) / 2 - hurt.up * kAwayU * per_unit;
  const float half = hurt.kick * kRadiusPerKick * per_unit;
  ge::ui::Box b;
  b.rect = {x - half, y - half, 2 * half, 2 * half};
  b.image = &hurt.picture;
  b.uv = {0, 0, static_cast<float>(hurt.picture.width), static_cast<float>(hurt.picture.height)};
  b.feather = 0;
  b.opacity = kShownMost * (1 - static_cast<float>(since) / kHurtShownMs);
  dl.box(b);
}

void read_hurt_picture(RemixHurt& h, const SearchPath& files) {
  h.picture = {};
  std::optional<ge::assets::Image> file =
      gc::content::open_picture(files, "gfx/damage/blood_screen");
  if (!file) return;
  h.picture.width = file->width;
  h.picture.height = file->height;
  h.picture.rgba = std::move(file->rgba);
}

bool remix_hit_frame(RemixHits& h, int level, int64_t reported, int64_t blood) {
  if (level != h.level || reported < h.reported || blood < h.blood) {
    h = {reported, blood, reported > 0, level};
    return false;
  }
  const bool by_report = reported > h.reported;
  const bool by_blood = blood > h.blood;
  h.told = h.told || reported > 0;
  h.reported = reported;
  h.blood = blood;
  return by_report || (!h.told && by_blood);
}

}  // namespace shooters_edge::client
#endif  // SE_BUILT_Q3
