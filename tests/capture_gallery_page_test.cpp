// Tests the gallery's menu page: the cuts, the grid told to the gallery, the cells and the reveal
// words hit, the title row's words, the empty folder, the question's fault line, the slots.
//
// ge:summary Tests the gallery page: cuts, grid, hits, title words, empty folder, question, slots
// ge:keywords test gallery-page screenshots-page cut_right cut_left thumbnails reveal-button
// ge:skill replay ui testing

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "capture/gallery_page.hpp"
#include "capture/still.hpp"
#include "check.hpp"
#include "lab/png.hpp"

namespace fs = std::filesystem;
namespace gc = ge::capture;
namespace gu = ge::ui;

namespace {

fs::path empty_dir(const char* name) {
  const fs::path dir = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  return dir;
}

void shot(const fs::path& dir, const std::string& name) {
  constexpr int kW = 32, kH = 18;
  std::vector<uint8_t> rgba(static_cast<size_t>(kW) * kH * 4, 200);
  gc::StillOptions o;
  o.format = gc::StillFormat::kPng;
  std::vector<uint8_t> bytes;
  gc::StillFormat used{};
  std::string note;
  CHECK(gc::encode_still(o, kW, kH, rgba, bytes, used, note));
  CHECK(ge::lab::write_file((dir / name).string(), bytes));
}

fs::path with_shots(const char* name, int n) {
  const fs::path dir = empty_dir(name);
  for (int i = 0; i < n; ++i)
    shot(dir,
         "game-2026-12-0" + std::to_string(1 + i % 9) + "-1000" + std::to_string(i % 10) + "0.png");
  return dir;
}

bool drew(const gu::DrawList& out, std::string_view words) {
  for (const gu::Cmd& c : out.cmds())
    if (c.kind == gu::CmdKind::text && c.text.text == words) return true;
  return false;
}

}  // namespace

TEST(texts_are_cut_on_either_side) {
  const gu::Font& f = gu::ui_font(gu::Weight::medium);
  CHECK(gc::cut_right(f, 20, "short", 500) == "short");
  const std::string r = gc::cut_right(f, 20, "a long name of a screenshot file.png", 80);
  CHECK(r.ends_with("..."));
  CHECK(f.advance(r, 20) <= 80);
  const std::string l = gc::cut_left(f, 20, "/home/someone/pictures/screenshots", 90);
  CHECK(l.starts_with("..."));
  CHECK(l.ends_with("shots"));
  CHECK(gc::cut_left(f, 20, "abcdef", 1) == "...");
}

TEST(the_grid_fits_the_frame_and_its_cells_are_hit) {
  gc::Gallery g(with_shots("ge_gallery_page_grid", 5).string());
  g.scan();
  g.settle();
  gc::ScreenshotGallery page;
  page.desktop = gc::Desktop::mac;
  gu::DrawList out;
  out.begin(1280, 720);
  page.draw(out, g, gu::MenuStyle{});
  CHECK(g.columns() >= 2);
  CHECK(drew(out, "SCREENSHOTS"));
  CHECK(drew(out, "5 SCREENSHOTS"));
  CHECK(drew(out, "O SHOW IN FINDER"));
  CHECK(drew(out, "ENTER VIEW   DEL DELETE   ESC BACK"));
  bool hit_first = false;
  for (float y = 0; y < 720 && !hit_first; y += 4)
    for (float x = 0; x < 1280 && !hit_first; x += 4)
      if (const auto at = page.hit_entry(x, y)) hit_first = *at == 0;
  CHECK(hit_first);
  CHECK(page.hit_reveal(1280 - 50, 720 - 48 - 5));
  CHECK(page.problems().empty());
}

TEST(the_viewer_counts_and_hides_the_grid) {
  gc::Gallery g(with_shots("ge_gallery_page_view", 3).string());
  g.scan();
  g.settle();
  gc::GalleryInput in;
  in.accept = true;
  g.input(in);
  CHECK(g.mode() == gc::GalleryMode::viewer);
  g.settle();
  gc::ScreenshotGallery page;
  gu::DrawList out;
  out.begin(800, 600);
  page.draw(out, g, gu::MenuStyle{});
  CHECK(drew(out, "1 / 3"));
  CHECK(drew(out, "LEFT/RIGHT PREVIOUS/NEXT   DEL DELETE   ESC BACK"));
  CHECK(!page.hit_entry(400, 300).has_value());
}

TEST(an_empty_folder_offers_to_open_it) {
  gc::Gallery g(empty_dir("ge_gallery_page_empty").string());
  g.scan();
  gc::ScreenshotGallery page;
  page.desktop = gc::Desktop::windows;
  gu::DrawList out;
  out.begin(720, 1280);
  page.draw(out, g, gu::MenuStyle{});
  CHECK(drew(out, "NO SCREENSHOTS YET"));
  CHECK(drew(out, "F12 takes one. They are kept in:"));
  CHECK(drew(out, "O OPEN IN EXPLORER"));
  CHECK(drew(out, "ESC BACK"));  // the whole keys line: nothing here to view or delete
  CHECK(page.hit_reveal(360, 640 + 3.6f * 19 * 1.6f - 5));
  CHECK(!page.hit_entry(360, 300).has_value());
}

TEST(the_question_reports_a_box_too_narrow) {
  gc::Gallery g(with_shots("ge_gallery_page_ask", 2).string());
  g.scan();
  g.settle();
  gc::GalleryInput in;
  in.del = true;
  g.input(in);
  CHECK(g.mode() == gc::GalleryMode::confirm);
  gc::ScreenshotGallery page;
  gu::MenuStyle wide_words;
  wide_words.title_size = 120;
  gu::DrawList out;
  out.begin(640, 480);
  page.draw(out, g, wide_words);
  CHECK(drew(out, "DELETE THIS SCREENSHOT?"));
  CHECK(page.problems().size() == 1);
  CHECK(page.problems()[0] == "the delete's question is wider than its box at 640x480");
}

TEST(a_thumbnail_slot_is_refilled_only_on_a_new_stamp) {
  gc::Gallery g(with_shots("ge_gallery_page_slots", 1).string());
  g.scan();
  g.settle();
  gc::ScreenshotGallery page;
  const gu::Image* first = nullptr;
  uint64_t revision = 0;
  for (int frame = 0; frame < 2; ++frame) {
    gu::DrawList out;
    out.begin(1280, 720);
    page.draw(out, g, gu::MenuStyle{});
    for (const gu::Cmd& c : out.cmds())
      if (c.kind == gu::CmdKind::box && c.box.image) {
        if (frame == 0) {
          first = c.box.image;
          revision = first->revision;
        } else {
          CHECK(c.box.image == first);
          CHECK(c.box.image->revision == revision);
        }
      }
  }
  CHECK(first != nullptr);
}
