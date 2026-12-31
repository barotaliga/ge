// Tests: the small pictures inside a `.ged`: put in and read off the end with everything else kept
// byte for byte, before the description; stepped over when only the description is asked; what a
// stranger's file may claim refused; made small in their own shape; moved by a trim, not copied
// into a series' words; and every kept recording of the metadata standard played and read with them
// in.
//
// ge:summary Tests: pictures in a .ged: written, read, limits, damage, downscale, trim, series
// ge:keywords test pictures ged closing-word limits untrusted trim series downscale jpeg golden
// ge:skill replay testing
// ge:test tests/replay_pictures_test.cpp
#include "replay/pictures.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include "capture/jpeg.hpp"
#include "check.hpp"
#include "replay/metadata_own.hpp"
#include "replay/metadata_stream.hpp"
#include "replay/series.hpp"
#include "replay/trim.hpp"
#include "replay_sample_format.hpp"

namespace fs = std::filesystem;
namespace gr = ge::replay;
namespace md = ge::replay::metadata;
using ge::lab::Picture;

namespace {

Picture drawn(int w, int h) {
  Picture p;
  p.width = w;
  p.height = h;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      for (const int v : {x * 255 / w, y * 255 / h, (x / 8 + y / 8) % 2 * 200, 255})
        p.rgba.push_back(static_cast<uint8_t>(v));
  return p;
}

fs::path put(const std::string& name, const std::vector<uint8_t>& b) {
  const fs::path p = fs::temp_directory_path() / ("ge_pictures_" + name);
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  return p;
}

// One track, a keyframe a second.
std::vector<uint8_t> recording(int seconds, bool closed, const gr::Meta& words = {}) {
  gr::StreamHeader h;
  h.game = "sample";
  h.tracks = {{1, gr::TrackKind::messages, gr::TrackCodec::stored, "frames"}};
  std::vector<uint8_t> file;
  gr::StreamWriter w;
  gr::stream_begin(w, h, file);
  for (int i = 0; i <= seconds; i++) {
    gr::stream_add(w, 1, int64_t{1000} * i, std::vector<uint8_t>(16, 7));
    gr::stream_end_block(w, true);
  }
  if (closed) gr::stream_finish(w, words);
  return file;
}

md::Demo two_matches() {
  md::Demo d;
  d.game = "sample";
  d.duration_ms = 20'000;
  for (int i = 0; i < 2; i++) {
    md::Match m;
    m.map = i ? "two" : "one";
    m.start_ms = i * 10'000;
    m.end_ms = *m.start_ms + 9'000;
    d.matches ? d.matches->push_back(m) : d.matches.emplace().push_back(m);
  }
  return d;
}

std::vector<gr::Picture> four() {
  const Picture p = drawn(1280, 720);
  return {gr::make_picture(p, 9'000, 0, gr::kPictureResult, "one: 20 to 11"),
          gr::make_picture(p, 5'000, 0, gr::kPictureMoment, "three in a row"),
          gr::make_picture(p, 19'000, 1, gr::kPictureResult, ""),
          gr::make_picture(p, 12'000, 1, gr::kPictureMoment, "")};
}

}  // namespace

TEST(pictures_go_in_and_come_off_the_end) {
  std::vector<uint8_t> file = recording(20, true, {{"duration_ms", "20000"}});
  std::string error;
  CHECK_MSG(md::write_own(file, two_matches(), error), error);
  const std::vector<uint8_t> before = file;
  const std::vector<gr::Picture> all = four();
  CHECK_MSG(gr::put_pictures(file, all, error), error);
  CHECK(file.size() > before.size() + (64 << 10));  // the description is past the first read
  const fs::path path = put("four.ged", file);
  const std::vector<gr::Picture> back = gr::pictures_of_file(path);
  CHECK(back.size() == 4 && back[0].bytes == all[0].bytes && back[0].text == "one: 20 to 11");
  CHECK(back[2].match == 1 && back[2].time_ms == 19'000 && back[2].kind == "result");
  CHECK(back[0].width == 480 && back[0].height == 270);
  CHECK(gr::pictures_of(file).size() == 4);
  const auto seen = gr::picture_pixels(back[0], error);
  CHECK_MSG(seen && seen->width == 480 && seen->height == 270, error);
  // The description has its place at the end, and is read with the pictures stepped over.
  const auto t = gr::read_trailer(file);
  CHECK(t && t->meta.size() == 3 && t->meta[1].first == "pictures" &&
        t->meta[2].first == "metadata");
  md::Demo d;
  CHECK(md::own_of_file(path, d) && md::known(d.matches).size() == 2);
  // Written again with one, described again, then taken out: the file it was, byte for byte.
  CHECK(gr::put_pictures(file, std::span(all).first(1), error) && md::write_own(file, d, error));
  CHECK(gr::pictures_of(file).size() == 1);
  CHECK(gr::put_pictures(file, {}, error) && file == before);
}

TEST(a_recording_cut_short_is_closed_when_it_gets_pictures) {
  std::vector<uint8_t> file = recording(5, false);
  file.resize(file.size() - 3);
  std::string error;
  CHECK_MSG(gr::put_pictures(file, four(), error), error);
  const auto t = gr::read_trailer(file);
  CHECK(t && t->index.size() == 5 && gr::pictures_of(file).size() == 4);
  md::Demo d;
  CHECK(md::demo_of_stream(file, d, error) && d.recording && d.recording->complete == false);
  CHECK(d.duration_ms == 4000);
  std::vector<uint8_t> none(40, 1);
  CHECK(!gr::put_pictures(none, four(), error) && !error.empty());
}

TEST(a_strangers_pictures_are_held_to_the_limits) {
  const std::vector<gr::Picture> good = four();
  std::vector<uint8_t> file = recording(1, true);
  const std::vector<uint8_t> was = file;
  std::string error;
  const auto refused = [&](auto change) {
    std::vector<gr::Picture> bad = good;
    change(bad);
    const bool no = !gr::put_pictures(file, bad, error) && file == was && !error.empty();
    // The same claims in a file somebody else wrote: that picture is passed over, the rest read.
    std::vector<gr::Picture> back;
    std::string why;
    gr::unpack_pictures(gr::pack_pictures(bad), back, why);
    return no && back.size() == 3;
  };
  CHECK(refused([](auto& p) { p[1].width = 40'000; }));
  CHECK(refused([](auto& p) { p[1].width = p[1].height = 2000; }));
  CHECK(refused([](auto& p) { p[1].height = 0; }));
  CHECK(refused([](auto& p) { p[1].bytes.clear(); }));
  CHECK(refused([](auto& p) { p[1].bytes.resize(gr::kMostPictureBytes + 1); }));
  CHECK(refused([](auto& p) { p[1].kind = "holiday"; }));
  CHECK(refused([](auto& p) { p[1].encoding = "gif"; }));
  CHECK(refused([](auto& p) { p[1].text = std::string(500, 'x'); }));
  // More than four is no fault; more than the most is.
  std::vector<gr::Picture> many(gr::kMostPictures, good[0]);
  many.resize(10);
  CHECK(gr::put_pictures(file, many, error) && gr::pictures_of(file).size() == 10);
  many.resize(gr::kMostPictures + 1, good[0]);
  CHECK(!gr::put_pictures(file, many, error));
  std::vector<gr::Picture> back;
  std::string why;
  CHECK(gr::unpack_pictures(gr::pack_pictures(many), back, why));
  CHECK(back.size() == gr::kMostPictures);

  // The size in the encoded picture is not the size told.
  gr::Picture lies = good[0];
  lies.width = 100;
  CHECK(!gr::picture_pixels(lies, error) && !error.empty());
  lies = good[0];
  lies.bytes.resize(lies.bytes.size() / 3);
  CHECK(!gr::picture_pixels(lies, error));

  // A later format is not read and not written over.
  std::string later = gr::pack_pictures(good);
  later[0] = 2;
  CHECK(!gr::unpack_pictures(later, back, why) && back.empty() && !why.empty());
  std::vector<uint8_t> next = recording(1, true, {{"pictures", later}});
  const std::vector<uint8_t> kept = next;
  CHECK(!gr::put_pictures(next, good, error) && next == kept);

  // Damage anywhere is an answer, never a fault: every cut, and bytes turned over.
  const std::string whole = gr::pack_pictures(std::span(good).first(2));
  for (size_t n = 0; n < whole.size(); n += n < 200 ? 1 : 997)
    gr::unpack_pictures(std::string_view(whole).substr(0, n), back, why);
  for (size_t n = 0; n < 120; n++) {
    std::string turned = whole;
    turned[n] = static_cast<char>(turned[n] ^ 0xFF);
    gr::unpack_pictures(turned, back, why);
    for (const gr::Picture& p : back) (void)gr::picture_pixels(p, error);
  }
  for (size_t n = 0; n < 60; n++) {  // the closing part's own lengths, on disk
    std::vector<uint8_t> turned = file;
    const auto at = gr::trailer_offset(turned, static_cast<int64_t>(turned.size()));
    CHECK(at.has_value());
    if (!at) return;
    turned[static_cast<size_t>(*at) + n] ^= 0xFF;
    (void)gr::pictures_of_file(put("turned.ged", turned));
    md::Demo d;
    (void)md::own_of_file(put("turned.ged", turned), d);
  }
}

TEST(a_field_added_later_is_passed_over) {
  std::string value = gr::pack_pictures(std::vector<gr::Picture>{four().front()});
  // The first picture's length is two or three bytes at 2: one byte more at its end, and counted.
  size_t at = 2, length = 0;
  for (int shift = 0;; shift += 7) {
    const auto c = static_cast<uint8_t>(value[at++]);
    length |= static_cast<size_t>(c & 0x7F) << shift;
    if (c < 0x80) break;
  }
  CHECK((length & 0x7F) != 0x7F && at + length == value.size());
  value[2] = static_cast<char>(value[2] + 1);
  value += 'n';
  std::vector<gr::Picture> back;
  std::string why;
  CHECK_MSG(gr::unpack_pictures(value, back, why) && back.size() == 1, why);
}

TEST(a_picture_keeps_its_shape) {
  const auto size = [](int w, int h) {
    const Picture p = gr::small_picture(drawn(w, h));
    return std::pair{p.width, p.height};
  };
  CHECK(size(1920, 1080) == std::pair(480, 270));
  CHECK(size(640, 480) == std::pair(416, 312));
  CHECK(size(3440, 1440) == std::pair(556, 233));
  CHECK(size(320, 200) == std::pair(320, 200));  // never larger than it was
  // Light is averaged, not values: black and white stripes come out as bright as they were.
  Picture stripes = drawn(960, 540);
  for (size_t i = 0; i < stripes.rgba.size(); i++)
    if (i % 4 < 3) stripes.rgba[i] = (i / 4) % 2 ? 255 : 0;
  const Picture s = gr::small_picture(stripes);
  CHECK(s.rgba[0] == 180 && s.rgba[3] == 255);
}

TEST(a_trim_moves_the_pictures_and_a_series_leaves_them) {
  std::vector<uint8_t> file = recording(20, true), out;
  std::string error;
  CHECK(md::write_own(file, two_matches(), error) && gr::put_pictures(file, four(), error));
  gr::TrimCut cut;
  CHECK_MSG(gr::trim_stream(file, 10'000, 15'000, out, cut, error), error);
  const std::vector<gr::Picture> left = gr::pictures_of(out);
  CHECK(left.size() == 1 && left[0].time_ms == 2'000 && left[0].match == 0);  // was the second
  md::Demo d;
  CHECK(md::demo_of_stream(out, d, error) && md::known(d.matches).size() == 1);

  std::vector<uint8_t> series;
  gr::series_begin(series, {});
  CHECK(gr::series_add(series, "one", file, error));
  gr::SeriesView view;
  CHECK(gr::read_series(series, view, error) && view.entries.size() == 1);
  CHECK(gr::meta_get(view.entries[0].meta, "pictures").empty());
  CHECK(!gr::meta_get(view.entries[0].meta, "metadata").empty());
  CHECK(gr::pictures_of(view.entries[0].bytes).size() == 4);
}

TEST(every_kept_recording_reads_the_same_with_pictures_in) {
  size_t seen = 0;
  for (const auto& f :
       fs::recursive_directory_iterator(ge::test::root_path("tests/golden/demo_metadata"))) {
    if (f.path().filename() != "ged.hex") continue;
    std::ifstream in(f.path());
    std::vector<uint8_t> file;
    char a = 0, b = 0;
    while (in >> a >> b)
      file.push_back(static_cast<uint8_t>(std::stoi(std::string{a, b}, nullptr, 16)));
    if (!gr::is_stream(file)) continue;
    seen++;
    md::Demo was, now;
    std::string error;
    CHECK(md::demo_of_stream(file, was, error));
    const std::vector<uint8_t> before = file;
    CHECK_MSG(gr::put_pictures(file, four(), error), error);
    const auto at = static_cast<size_t>(
        gr::trailer_offset(before, static_cast<int64_t>(before.size())).value_or(0));
    CHECK(at > 0 &&
          std::equal(before.begin(), before.begin() + static_cast<long>(at), file.begin()));
    CHECK(md::demo_of_stream(file, now, error));
    CHECK(md::write_metadata(was) == md::write_metadata(now));
    CHECK(gr::put_pictures(file, {}, error) && file == before);
  }
  CHECK(seen > 0);
}
