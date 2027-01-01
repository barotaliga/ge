// The pictures inside a recording: which, and the file written with them (demo_own_pictures.hpp).
//
// ge:summary Picks a match's best moments, has them drawn, writes them into the .ged or .geds
// ge:keywords own-pictures embed_pictures plan_pictures series rebuild atomic rename file-time
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_own_pictures_test.cpp
#include "shooters_edge/client/demos/demo_own_pictures.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>

#include "core/read_file.hpp"
#include "lab/png.hpp"
#include "replay/metadata_index.hpp"
#include "replay/pictures.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/client/demos/demo_facts.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/demos/video_save.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace rp = ge::replay;
namespace md = ge::replay::metadata;

namespace {

double last_beat(const rp::Highlight& h) { return h.beats.empty() ? h.at_s : h.beats.back(); }

// A file of its own for a recording out of a series, gone with this.
struct Aside {
  fs::path at;
  explicit Aside(std::span<const uint8_t> bytes) {
    static int count = 0;
    std::error_code ec;
    at = fs::temp_directory_path(ec) /
         ("se-pictures-" + std::to_string(this_process()) + "-" + std::to_string(++count) + ".ged");
    if (!ge::lab::write_file(at.string(), bytes)) at.clear();
  }
  ~Aside() {
    std::error_code ec;
    if (!at.empty()) fs::remove(at, ec);
  }
  Aside(const Aside&) = delete;
  Aside& operator=(const Aside&) = delete;
};

void note(std::string& why, const std::string& line) {
  if (!why.empty()) why += "; ";
  why += line;
}

// One recording's pictures put into `bytes`, which stand at `file`. What went in; `why`: what did
// not. Negative: nothing could be done with it.
int put_into(std::vector<uint8_t>& bytes, const fs::path& file, const std::string& name,
             const PictureHands& hands, std::string& why) {
  md::Demo told;
  if (md::read_demo(std::vector<uint8_t>(bytes), name, demo_metadata_readers(), told) ==
      md::Told::unknown) {
    note(why, "it is no recording of a game played here");
    return -1;
  }
  const std::vector<rp::RecordingFacts> matches = match_facts(told);
  if (matches.empty()) return 0;
  const std::vector<PlannedPicture> plan =
      plan_pictures(told, hands.find ? hands.find(file, matches.front()) : rp::Highlights{});
  std::vector<rp::Picture> pictures;
  for (const PlannedPicture& p : plan) {
    const rp::RecordingFacts& f = matches[static_cast<size_t>(p.match)];
    ge::lab::Picture drawn;
    std::string error;
    const bool ok =
        p.result ? hands.result(f, drawn, error) : hands.moment(file, f, p, drawn, error);
    if (!ok) {
      if (!error.empty()) note(why, error);
      continue;
    }
    pictures.push_back(rp::make_picture(drawn, std::llround(p.at_s * 1000), p.match,
                                        p.result ? rp::kPictureResult : rp::kPictureMoment,
                                        p.text));
  }
  if (pictures.size() > rp::kMostPictures) pictures.resize(rp::kMostPictures);
  if (pictures.empty()) return 0;
  std::string error;
  if (!rp::put_pictures(bytes, pictures, error)) {
    note(why, error);
    return -1;
  }
  return static_cast<int>(pictures.size());
}

// `bytes` in place of `file`, whose day stays: a list goes by it where a recording tells none.
bool replace(const fs::path& file, std::span<const uint8_t> bytes, std::string& why) {
  std::error_code ec, none;
  const fs::file_time_type day = fs::last_write_time(file, ec);
  const fs::path part = file.string() + ".part";
  if (ge::lab::write_file(part.string(), bytes)) {
    if (!ec) fs::last_write_time(part, day, none);
    fs::rename(part, file, ec);
    if (!ec) return true;
  }
  fs::remove(part, none);
  note(why, "it could not be written to " + file.string());
  return false;
}

bool has_pictures(std::span<const uint8_t> recording) {
  return !rp::pictures_of(recording).empty();
}

}  // namespace

std::vector<PlannedPicture> plan_pictures(const md::Demo& told, const rp::Highlights& found) {
  std::vector<PlannedPicture> out;
  const std::vector<md::Match>& matches = md::known(told.matches);
  for (size_t i = 0; i < matches.size(); i++) {
    const md::Match& m = matches[i];
    const double from = static_cast<double>(m.start_ms.value_or(0)) / 1000;
    double to = std::numeric_limits<double>::infinity();
    if (m.end_ms)
      to = static_cast<double>(*m.end_ms) / 1000;
    else if (m.duration_ms)
      to = from + static_cast<double>(*m.duration_ms) / 1000;
    std::vector<const rp::Highlight*> best;
    for (const rp::Highlight& h : found.list)
      if (last_beat(h) >= from && last_beat(h) <= to) best.push_back(&h);
    std::ranges::stable_sort(best, std::ranges::greater{}, &rp::Highlight::score);
    std::vector<PlannedPicture> moments;
    for (const rp::Highlight* h : best) {
      if (moments.size() == kMomentsAMatch) break;
      const double at = last_beat(*h);
      if (std::ranges::any_of(moments, [at](const PlannedPicture& p) {
            return std::abs(p.at_s - at) < kMomentsApartS;
          }))
        continue;
      moments.push_back({.match = static_cast<int>(i),
                         .result = false,
                         .at_s = at,
                         .slot = h->subject,
                         .text = h->text});
    }
    std::ranges::sort(moments, {}, &PlannedPicture::at_s);
    out.insert(out.end(), moments.begin(), moments.end());
    double end = to;
    if (!std::isfinite(end)) end = static_cast<double>(told.duration_ms.value_or(0)) / 1000;
    out.push_back({.match = static_cast<int>(i), .result = true, .at_s = std::max(from, end)});
  }
  return out;
}

EmbedResult embed_pictures(const fs::path& file, bool again, const PictureHands& hands) {
  using State = EmbedResult::State;
  EmbedResult r;
  std::vector<uint8_t> bytes;
  if (!ge::core::read_file(file.string(), bytes)) {
    r.why = "it can't be opened";
    return r;
  }
  const std::string name = file.filename().generic_string();
  if (rp::is_stream(bytes)) {
    if (!again && has_pictures(bytes)) {
      r.state = State::kept;
      return r;
    }
    const int n = put_into(bytes, file, name, hands, r.why);
    if (n < 0) return r;
    r.pictures = static_cast<size_t>(n);
  } else if (rp::is_series(bytes)) {
    rp::SeriesView series;
    if (!rp::read_series(bytes, series, r.why)) return r;
    if (!series.cut.empty()) {  // written anew it would lose what was not read
      r.why = series.cut;
      return r;
    }
    std::vector<std::vector<uint8_t>> recordings;
    std::vector<rp::SeriesPart> parts;
    bool had = false;
    for (const rp::SeriesEntry& e : series.entries) {
      std::vector<uint8_t>& one = recordings.emplace_back(e.bytes.begin(), e.bytes.end());
      if (!again && has_pictures(one)) {
        had = true;
        continue;
      }
      const Aside aside(one);
      if (aside.at.empty()) {
        r.why = "there is no room for its recordings in the temporary folder";
        return r;
      }
      std::string why;
      const int n = put_into(one, aside.at, e.name + ".ged", hands, why);
      if (!why.empty()) note(r.why, e.name + ": " + why);
      if (n > 0) r.pictures += static_cast<size_t>(n);
    }
    if (r.pictures == 0) {
      r.state = had ? State::kept : State::nothing;
      return r;
    }
    for (size_t i = 0; i < recordings.size(); i++)
      parts.push_back({series.entries[i].name, recordings[i]});
    std::vector<uint8_t> whole;
    std::string why;
    if (!rp::series_merge(parts, series.meta, whole, why)) {
      r.why = why;
      return r;
    }
    bytes = std::move(whole);
  } else {
    r.state = State::other;
    return r;
  }
  if (r.pictures == 0) {
    r.state = State::nothing;
    return r;
  }
  if (replace(file, bytes, r.why)) r.state = State::made;
  return r;
}

}  // namespace shooters_edge::client
