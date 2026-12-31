// Classic remix's medals (remix_medals.hpp): Quake III Arena's medal pictures read and drawn.
//
// ge:summary Classic remix's medals: the pictures read, the medal on show drawn
// ge:keywords cr_awards remix-medals draw_remix_medal read_medal_pictures
// ge:skill shooter ui
// ge:test tests/shooters_edge_remix_voice_test.cpp
#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q3  // the medals are Quake III Arena's: none in a build without it
#include "shooters_edge/client/remix/remix_medals.hpp"

#include <optional>
#include <string>
#include <utility>

#include "shooters_edge/classic/content/open.hpp"

namespace shooters_edge::client {
namespace {

namespace gc = ge::classic;

ge::ui::Image read_picture(const SearchPath& files, const std::string& name) {
  ge::ui::Image out;
  std::optional<ge::assets::Image> file = gc::content::open_picture(files, name);
  if (!file) return out;
  out.width = file->width;
  out.height = file->height;
  out.rgba = std::move(file->rgba);
  return out;
}

}  // namespace

void read_medal_pictures(RemixMedals& m, const SearchPath& files) {
  for (int a = 0; a < gc::kQ3Awards; a++)
    m.pictures[size_t(a)] =
        read_picture(files, "menu/medals/medal_" + std::string(gc::q3_award_name(gc::Q3Award(a))));
  m.letters = read_picture(files, "gfx/2d/bigchars");
}

void remix_medals_frame(RemixMedals& m, const gc::Q3AwardCounts& before,
                        const gc::Q3AwardCounts& now, int32_t time_ms) {
  gc::q3_medal_frame(m.show, before, now, time_ms);
  m.time_ms = time_ms;
}

void draw_remix_medal(ge::ui::DrawList& dl, int w, int h, const RemixMedals& m) {
  const float alpha = gc::q3_medal_alpha(m.show, m.time_ms);
  if (alpha <= 0) return;
  const ge::ui::Image& medal = m.pictures[size_t(m.show.award)];
  const float sx = static_cast<float>(w) / 640.0F, sy = static_cast<float>(h) / 480.0F;
  const auto put = [&](const ge::ui::Image& img, ge::ui::Rect uv, float x, float y, float bw,
                       float bh) {
    if (img.empty()) return;
    ge::ui::Box b;
    b.rect = {x * sx, y * sy, bw * sx, bh * sy};
    b.image = &img;
    b.uv = uv;
    b.feather = 0;
    b.opacity = alpha;
    dl.box(b);
  };
  const std::string count = std::to_string(m.show.count);
  const gc::Q3MedalLayout l = gc::q3_medal_layout(m.show.count, static_cast<int>(count.size()));
  const ge::ui::Rect whole = {0, 0, static_cast<float>(medal.width),
                              static_cast<float>(medal.height)};
  for (int i = 0; i < l.medals; i++)
    put(medal, whole, l.x + l.step * static_cast<float>(i), l.top, l.size, l.size);
  if (!l.count_shown || m.letters.empty()) return;
  const float cw = static_cast<float>(m.letters.width) / 16;
  const float ch = static_cast<float>(m.letters.height) / 16;
  float x = l.count_x;
  for (const char c : count) {
    const int code = static_cast<unsigned char>(c), row = code / 16, column = code % 16;
    put(m.letters, {static_cast<float>(column) * cw, static_cast<float>(row) * ch, cw, ch}, x,
        l.count_y, l.letter_w, l.letter_h);
    x += l.letter_w;
  }
}

}  // namespace shooters_edge::client
#endif  // SE_BUILT_Q3
