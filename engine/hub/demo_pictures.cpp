// The hub's demo pictures, defined: the row's list, the served JPEG, the pages' figures.
//
// ge:summary The pictures inside the hub's demos: read, re-encoded, drawn on the pages
// ge:keywords hub demo pictures jpeg re-encode figure moments result
// ge:skill net
// ge:test tests/hub_demo_pictures_test.cpp
#include "hub/demo_pictures.hpp"

#include <charconv>
#include <cstdio>
#include <filesystem>
#include <optional>

#include "capture/jpeg.hpp"
#include "hub/pages.hpp"
#include "replay/pictures.hpp"

namespace ge::hub {

namespace gr = ge::replay;

namespace {

constexpr int kQuality = 80;

std::string match_clock(int64_t ms) {
  const int64_t s = ms / 1000;
  char out[32];
  std::snprintf(out, sizeof out, "%lld:%02lld", static_cast<long long>(s / 60),
                static_cast<long long>(s % 60));
  return out;
}

std::string figure(const DemoRow& r, size_t n, const std::string& words) {
  const DemoPicture& p = r.pictures[n];
  return "<figure><img loading=\"lazy\" src=\"" + picture_path(r, n) + "\" width=\"" +
         std::to_string(p.width) + "\" height=\"" + std::to_string(p.height) + "\" alt=\"" + words +
         "\"><figcaption>" + words + "</figcaption></figure>";
}

}  // namespace

std::vector<DemoPicture> demo_pictures(std::span<const uint8_t> file) {
  std::vector<DemoPicture> out;
  for (gr::Picture& p : gr::pictures_of(file))
    out.push_back({p.time_ms, p.width, p.height, p.kind == gr::kPictureResult, std::move(p.text)});
  return out;
}

std::string picture_path(const DemoRow& r, size_t n) {
  return "/d/" + r.sha.substr(0, 3) + "/" + r.sha + "-" + std::to_string(n) + ".jpg";
}

bool picture_answer(const Archive& a, std::string_view name, Answer& out) {
  constexpr size_t kSha = 64;
  if (name.size() < kSha + 2 || name.size() > kSha + 4 || name[kSha] != '-') return false;
  const std::string_view digits = name.substr(kSha + 1);
  size_t n = 0;
  const auto [end, bad] = std::from_chars(digits.data(), digits.data() + digits.size(), n);
  if (bad != std::errc{} || end != digits.data() + digits.size()) return false;
  const DemoRow* r = archive_find(a, std::string(name.substr(0, kSha)));
  if (r == nullptr || n >= r->pictures.size()) return false;
  const std::vector<gr::Picture> all =
      gr::pictures_of_file(std::filesystem::path(a.dir) / row_path(*r));
  if (n >= all.size()) return false;
  std::string error;
  const std::optional<lab::Picture> drawn = gr::picture_pixels(all[n], error);
  if (!drawn) return false;
  const std::vector<uint8_t> jpeg =
      capture::encode_jpeg(drawn->width, drawn->height, drawn->rgba, kQuality, true);
  out = Answer{};
  out.code = 200;
  out.type = "image/jpeg";
  out.body.assign(jpeg.begin(), jpeg.end());
  out.max_age_s = 31536000;  // a year: the demo is named by its bytes, so its pictures never change
  return true;
}

std::string pictures_html(const DemoRow& r) {
  std::string moments, scores;
  for (size_t i = 0; i < r.pictures.size(); i++) {
    const DemoPicture& p = r.pictures[i];
    const std::string text = html_escape(p.text);
    if (p.result)
      scores += figure(r, i, text.empty() ? "The closing scores" : text);
    else
      moments += figure(r, i, match_clock(p.time_ms) + (text.empty() ? "" : " · " + text));
  }
  std::string h;
  if (!moments.empty()) h += "<div class=\"shots\">" + moments + "</div>";
  if (!scores.empty())
    h += "<details><summary>closing scores</summary><div class=\"shots\">" + scores +
         "</div></details>";
  return h;
}

}  // namespace ge::hub
