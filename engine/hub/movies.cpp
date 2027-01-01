// The hub's movies, defined: the folder's look, the film's file read, the part of a file asked for,
// the pages and the JSON.
//
// ge:summary The hub's movies defined: the scan, the MP4 index read, ranges, the two pages, JSON
// ge:keywords hub movies scan moov mvhd tkhd stsd range content-range srt-to-vtt film page
// ge:skill net
// ge:test tests/hub_movies_test.cpp
#include "hub/movies.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>

#include "core/json_write.hpp"
#include "hub/film_page.hpp"
#include "hub/page_parts.hpp"
#include "hub/waiting.hpp"
#include "movie/pack.hpp"
#include "net/http_fetch.hpp"

namespace ge::hub {

namespace fs = std::filesystem;
namespace gc = ge::core;

namespace {

constexpr std::string_view kFiles = "/movie-files/", kPage = "/movie/";
constexpr std::string_view kPhone = "-phone";
constexpr int kMostEntries = 20000;         // a look stops after this many files
constexpr int64_t kMostIndex = 64ll << 20;  // an MP4's index larger than this is not read
constexpr int64_t kMostWords = 4ll << 20;   // ... nor a text beside a film
constexpr size_t kMoreMovies = 6;           // the others under a film

// File names are UTF-8 here whatever the system calls them.
std::string utf8(const fs::path& p) {
  const auto s = p.u8string();
  return std::string(s.begin(), s.end());
}
fs::path path_of(std::string_view s) { return fs::path(std::u8string(s.begin(), s.end())); }

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

int64_t seconds_of(fs::file_time_type t) {
  const auto sys = std::chrono::time_point_cast<std::chrono::seconds>(
      t - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
  return sys.time_since_epoch().count();
}

// A small text or picture, whole.
std::optional<std::string> read_small(const fs::path& p, int64_t most) {
  std::error_code ec;
  const auto size = fs::file_size(p, ec);
  if (ec || static_cast<int64_t>(size) > most) return std::nullopt;
  std::ifstream in(p, std::ios::binary);
  if (!in) return std::nullopt;
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// ---- an MP4's index ----

using Bytes = std::span<const uint8_t>;

uint64_t be(Bytes b, size_t at, size_t n) {
  uint64_t v = 0;
  for (size_t i = 0; i < n; i++) v = v << 8 | b[at + i];
  return v;
}

std::string_view fourcc(Bytes b, size_t at) {
  return {reinterpret_cast<const char*>(b.data()) + at, 4};
}

// Every box in `b`, in order: `fn(type, its body)`. Stops at one that does not fit.
template <class Fn>
void boxes(Bytes b, Fn fn) {
  while (b.size() >= 8) {
    uint64_t size = be(b, 0, 4);
    size_t head = 8;
    if (size == 1 && b.size() >= 16) {
      size = be(b, 8, 8);
      head = 16;
    } else if (size == 0) {
      size = b.size();
    }
    if (size < head || size > b.size()) return;
    fn(fourcc(b, 4), b.subspan(head, static_cast<size_t>(size) - head));
    b = b.subspan(static_cast<size_t>(size));
  }
}

std::string codec_word(std::string_view c) {
  if (c == "avc1" || c == "avc3") return "H.264";
  if (c == "hvc1" || c == "hev1") return "HEVC";
  if (c == "av01") return "AV1";
  if (c == "vp09") return "VP9";
  if (c == "mp4a") return "AAC";
  if (c == "rle ") return "QuickTime Animation";
  if (c.substr(0, 2) == "ap") return "ProRes";
  return std::string(c);
}

// A time and its scale out of an `mvhd`: version 0 counts in 4 bytes, version 1 in 8.
void read_mvhd(Bytes b, int64_t& scale, uint64_t& length) {
  if (b.empty()) return;
  const bool wide = b[0] == 1;
  if (b.size() < (wide ? size_t{32} : size_t{20})) return;
  scale = static_cast<int64_t>(be(b, wide ? 20 : 12, 4));
  const uint64_t v = be(b, wide ? 24 : 16, wide ? 8 : 4);
  if (v != (wide ? ~uint64_t{0} : uint64_t{0xffffffff})) length = v;
}

void read_track(Bytes trak, FilmProbe& out) {
  std::string kind, codec;
  int width = 0, height = 0;
  boxes(trak, [&](std::string_view type, Bytes b) {
    if (type == "tkhd" && b.size() >= 84) {
      width = static_cast<int>(be(b, b.size() - 8, 2));
      height = static_cast<int>(be(b, b.size() - 4, 2));
    }
    if (type != "mdia") return;
    boxes(b, [&](std::string_view t2, Bytes b2) {
      if (t2 == "hdlr" && b2.size() >= 12) kind = fourcc(b2, 8);
      if (t2 != "minf") return;
      boxes(b2, [&](std::string_view t3, Bytes b3) {
        if (t3 != "stbl") return;
        boxes(b3, [&](std::string_view t4, Bytes b4) {
          if (t4 == "stsd" && b4.size() >= 16) codec = fourcc(b4, 12);
        });
      });
    });
  });
  if (kind == "vide" && out.video.empty()) {
    out.video = codec_word(codec);
    out.width = width;
    out.height = height;
  } else if (kind == "soun" && out.audio.empty()) {
    out.audio = codec_word(codec);
  }
}

void read_moov(Bytes moov, FilmProbe& out) {
  int64_t scale = 0;
  uint64_t length = 0;
  boxes(moov, [&](std::string_view type, Bytes b) {
    if (type == "mvhd") read_mvhd(b, scale, length);
    if (type == "trak") read_track(b, out);
    if (type == "mvex")  // a film in fragments says its length here
      boxes(b, [&](std::string_view t2, Bytes b2) {
        if (t2 != "mehd" || b2.empty() || b2.size() < (b2[0] == 1 ? size_t{12} : size_t{8})) return;
        if (length == 0) length = be(b2, 4, b2[0] == 1 ? 8 : 4);
      });
  });
  // A length no film has is a damaged index's.
  if (scale > 0 && length > 0 && length / static_cast<uint64_t>(scale) < 864000)
    out.duration_ms = static_cast<int64_t>(length * 1000 / static_cast<uint64_t>(scale));
}

void probe_mp4(std::ifstream& in, int64_t size, FilmProbe& out) {
  int64_t at = 0;
  bool index = false, media = false;
  while (at + 8 <= size) {
    uint8_t h[16] = {};
    in.clear();
    in.seekg(at);
    in.read(reinterpret_cast<char*>(h),
            static_cast<std::streamsize>(std::min<int64_t>(16, size - at)));
    if (in.gcount() < 8) return;
    const Bytes head(h, sizeof h);
    uint64_t n = be(head, 0, 4);
    int64_t skip = 8;
    if (n == 1) {
      n = be(head, 8, 8);
      skip = 16;
    } else if (n == 0) {
      n = static_cast<uint64_t>(size - at);
    }
    if (n < static_cast<uint64_t>(skip) || n > static_cast<uint64_t>(size - at)) return;
    const int64_t body = static_cast<int64_t>(n) - skip;
    if (fourcc(head, 4) == "moov" && !index && body <= kMostIndex) {
      std::vector<uint8_t> moov(static_cast<size_t>(body));
      in.clear();
      in.seekg(at + skip);
      in.read(reinterpret_cast<char*>(moov.data()), static_cast<std::streamsize>(body));
      if (in.gcount() != body) return;
      read_moov(moov, out);
      index = true;
    }
    media = media || fourcc(head, 4) == "mdat";
    at += static_cast<int64_t>(n);
  }
  out.whole = index && media && at == size;
}

// ---- the folder ----

enum class Kind : uint8_t { none, live, film, poster, about, words };

Kind kind_of(const std::string& ending) {
  if (ending == ".mp4" || ending == ".m4v" || ending == ".mov" || ending == ".webm")
    return Kind::film;
  if (ending == ".ges" || ending == ".gesz") return Kind::live;
  if (ending == ".jpg" || ending == ".jpeg" || ending == ".png") return Kind::poster;
  if (ending == ".txt") return Kind::about;
  if (ending == ".srt" || ending == ".vtt") return Kind::words;
  return Kind::none;
}

std::string ending_of(std::string_view name) {
  const size_t dot = name.rfind('.');
  return dot == std::string_view::npos ? std::string() : lower(std::string(name.substr(dot)));
}

// `night_watch-2` as "Night watch 2".
std::string title_of(const std::string& name) {
  std::string t;
  for (const char c : name) {
    const char w = c == '-' || c == '_' ? ' ' : c;
    if (w != ' ' || (!t.empty() && t.back() != ' ')) t += w;
  }
  while (!t.empty() && t.back() == ' ') t.pop_back();
  if (!t.empty() && t[0] >= 'a' && t[0] <= 'z') t[0] = static_cast<char>(t[0] - 'a' + 'A');
  return t.empty() ? name : t;
}

std::string trimmed(std::string_view s) {
  const char* space = " \t\r\n";
  const size_t a = s.find_first_not_of(space);
  return a == std::string_view::npos ? std::string()
                                     : std::string(s.substr(a, s.find_last_not_of(space) - a + 1));
}

void read_about(const fs::path& file, Movie& m) {
  const std::optional<std::string> text = read_small(file, kMostWords);
  if (!text) return;
  std::string_view t = *text;
  if (t.substr(0, 3) == "\xef\xbb\xbf") t.remove_prefix(3);
  const size_t nl = t.find('\n');
  if (const std::string first = trimmed(t.substr(0, nl)); !first.empty()) m.title = first;
  if (nl != std::string_view::npos) m.about = trimmed(t.substr(nl + 1));
}

std::string phone_command(const std::string& name) {
  const std::string stem = name.substr(0, name.rfind('.'));
  return "ffmpeg -i \"" + name +
         "\" -c:v libx264 -crf 18 -pix_fmt yuv420p -c:a aac -movflags "
         "+faststart \"" +
         stem + std::string(kPhone) + ".mp4\"";
}

bool same(const std::vector<Movie>& a, const std::vector<Movie>& b) {
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const Movie& x, const Movie& y) {
    return x.name == y.name && x.title == y.title && x.about == y.about && x.time_s == y.time_s &&
           x.poster == y.poster && x.words == y.words && x.live.sha == y.live.sha &&
           std::equal(x.files.begin(), x.files.end(), y.files.begin(), y.files.end(),
                      [](const MovieFile& f, const MovieFile& g) {
                        return f.name == g.name && f.size == g.size && f.time_s == g.time_s;
                      });
  });
}

}  // namespace

FilmProbe probe_film(const std::string& path) {
  FilmProbe out;
  const fs::path p = path_of(path);
  std::error_code ec;
  const auto size = fs::file_size(p, ec);
  std::ifstream in(p, std::ios::binary);
  if (ec || !in) return out;
  if (ending_of(path) == ".webm") {
    // What a .webm holds is what browsers play (VP8, VP9 or AV1, with Opus or Vorbis).
    uint8_t h[4] = {};
    in.read(reinterpret_cast<char*>(h), 4);
    out.whole = out.plays = in.gcount() == 4 && be(h, 0, 4) == 0x1a45dfa3;
    return out;
  }
  probe_mp4(in, static_cast<int64_t>(size), out);
  const bool mpeg = out.video == "H.264" || out.video == "HEVC";
  out.plays = mpeg || out.video == "AV1" || out.video == "VP9";
  out.phone = mpeg && (out.audio.empty() || out.audio == "AAC");
  return out;
}

bool movies_scan(Movies& m, int64_t now_s) {
  std::vector<Movie> list;
  std::map<std::string, std::string> posters, abouts, words;  // by name
  std::map<std::string, std::vector<MovieFile>> films;
  std::vector<std::string> scripts;
  std::map<std::string, Movies::Seen> seen;
  std::error_code ec;
  const fs::path dir = path_of(m.dir);
  m.there = !m.dir.empty() && fs::is_directory(dir, ec);
  if (m.there) {
    int entries = 0;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    for (const fs::directory_iterator end; !ec && it != end && ++entries <= kMostEntries;
         it.increment(ec)) {
      std::error_code e2;
      const std::string name = utf8(it->path().filename());
      const std::string ending = ending_of(name);
      const Kind kind = kind_of(ending);
      if (kind == Kind::none || name[0] == '.' || !it->is_regular_file(e2)) continue;
      const int64_t size = static_cast<int64_t>(it->file_size(e2));
      const int64_t time_s = seconds_of(it->last_write_time(e2));
      if (e2) continue;
      const std::string stem = name.substr(0, name.size() - ending.size());
      if (stem.empty()) continue;
      if (kind == Kind::live) {
        scripts.push_back(name);
        continue;
      }
      if (kind != Kind::film) {
        auto& beside = kind == Kind::poster ? posters : kind == Kind::about ? abouts : words;
        std::string& kept = beside[stem];  // of two, the first by name, so a look is as the last
        if (kept.empty() || name < kept) kept = name;
        continue;
      }
      Movies::Seen s;
      if (const auto was = m.seen.find(name); was != m.seen.end()) s = was->second;
      if (s.size != size || s.time_s != time_s) {
        if (now_s - time_s < m.settle_s) continue;
        s = {size, time_s, probe_film(m.dir + "/" + name), false};
      }
      if (s.probe.whole && s.probe.plays) films[stem].push_back({name, size, time_s, s.probe});
      if (!s.said && !(s.probe.whole && s.probe.plays)) {
        s.said = true;
        m.said.push_back(
            "movies: " + name +
            (s.probe.whole
                 ? " is left out: no browser plays " +
                       (s.probe.video.empty() ? "it" : s.probe.video) +
                       "; next: " + phone_command(name)
                 : " is left out: it is not a whole video file; next: copy it here again, or save "
                   "it again"));
      }
      seen[name] = std::move(s);
    }
  }
  // `night-phone` is night's other file when there is a night.
  for (auto it = films.begin(); it != films.end();) {
    const std::string& stem = it->first;
    const size_t cut = stem.size() > kPhone.size() && stem.ends_with(kPhone)
                           ? stem.size() - kPhone.size()
                           : std::string::npos;
    const auto of = cut == std::string::npos ? films.end() : films.find(stem.substr(0, cut));
    if (of == films.end()) {
      ++it;
      continue;
    }
    std::move(it->second.begin(), it->second.end(), std::back_inserter(of->second));
    it = films.erase(it);
  }
  std::sort(scripts.begin(), scripts.end());
  const std::map<std::string, LiveFilm> live =
      live_films(m.live, dir, scripts, m.settle_s, now_s, m.said);
  for (const auto& [stem, film] : live) films.try_emplace(stem);  // a film with no video of it
  for (auto& [stem, files] : films) {
    Movie one;
    one.name = stem;
    one.title = title_of(stem);
    if (const auto l = live.find(stem); l != live.end()) {
      one.live = l->second;
      one.time_s = one.live.time_s;
      if (!one.live.title.empty()) one.title = one.live.title;
    }
    std::sort(files.begin(), files.end(), [](const MovieFile& a, const MovieFile& b) {
      return a.probe.phone != b.probe.phone ? a.probe.phone : a.name < b.name;
    });
    for (const MovieFile& f : files) one.time_s = std::max(one.time_s, f.time_s);
    if (const auto p = posters.find(stem); p != posters.end()) one.poster = p->second;
    if (const auto w = words.find(stem); w != words.end()) one.words = w->second;
    if (const auto a = abouts.find(stem); a != abouts.end())
      read_about(dir / path_of(a->second), one);
    if (!files.empty() && !files[0].probe.phone && !seen[files[0].name].said) {
      seen[files[0].name].said = true;
      m.said.push_back("movies: " + files[0].name +
                       " is shown, but not every phone plays it; next, for those: " +
                       phone_command(files[0].name));
    }
    one.files = std::move(files);
    list.push_back(std::move(one));
  }
  std::sort(list.begin(), list.end(), [](const Movie& a, const Movie& b) {
    return a.time_s != b.time_s ? a.time_s > b.time_s : a.name < b.name;
  });
  m.seen = std::move(seen);
  if (same(m.list, list)) return false;
  m.list = std::move(list);
  return true;
}

FilePart file_part(std::string_view range, int64_t size) {
  const FilePart whole{200, 0, size};
  constexpr std::string_view kUnit = "bytes=";
  if (range.substr(0, kUnit.size()) != kUnit) return whole;
  range.remove_prefix(kUnit.size());
  const size_t dash = range.find('-');
  if (dash == std::string_view::npos) return whole;
  const auto number = [](std::string_view s, int64_t& v) {
    const auto [end, bad] = std::from_chars(s.data(), s.data() + s.size(), v);
    return !s.empty() && bad == std::errc{} && end == s.data() + s.size() && v >= 0;
  };
  const std::string_view a = range.substr(0, dash), b = range.substr(dash + 1);
  int64_t from = 0, to = size - 1;
  if (a.empty()) {  // the last n bytes
    int64_t n = 0;
    if (!number(b, n)) return whole;
    if (n == 0) return {416, 0, 0};
    from = std::max<int64_t>(0, size - n);
  } else {
    if (!number(a, from) || (!b.empty() && !number(b, to)) || to < from) {
      if (!b.empty() || !number(a, from)) return whole;  // no range: words, or its end first
    }
    to = std::min(to, size - 1);
  }
  if (from >= size) return {416, 0, 0};
  return {206, from, to - from + 1};
}

std::string subtitles_vtt(std::string_view text) {
  if (text.substr(0, 3) == "\xef\xbb\xbf") text.remove_prefix(3);
  if (text.substr(0, 6) == "WEBVTT") return std::string(text);
  std::string out = "WEBVTT\n\n";
  while (!text.empty()) {
    const size_t nl = text.find('\n');
    std::string line(text.substr(0, nl));
    text.remove_prefix(nl == std::string_view::npos ? text.size() : nl + 1);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.find("-->") != std::string::npos) std::replace(line.begin(), line.end(), ',', '.');
    out += line + "\n";
  }
  return out;
}

namespace {

std::string file_path(const std::string& name) {
  return std::string(kFiles) + ge::net::url_escape(name);
}
std::string page_path(const Movie& m) { return std::string(kPage) + ge::net::url_escape(m.name); }

// What a phone and a desktop take the file for; a QuickTime film of these codecs is an MP4 to them.
std::string type_of(const std::string& name) {
  const std::string e = ending_of(name);
  return e == ".webm"                  ? "video/webm"
         : e == ".gesz"                ? "application/zip"
         : e == ".png"                 ? "image/png"
         : e == ".jpg" || e == ".jpeg" ? "image/jpeg"
                                       : "video/mp4";
}

std::string length_text(int64_t ms) {
  if (ms < 0) return "";
  const int64_t s = (ms + 500) / 1000;
  char out[32];
  if (s >= 3600)
    std::snprintf(out, sizeof out, "%lld:%02lld:%02lld", static_cast<long long>(s / 3600),
                  static_cast<long long>(s / 60 % 60), static_cast<long long>(s % 60));
  else
    std::snprintf(out, sizeof out, "%lld:%02lld", static_cast<long long>(s / 60),
                  static_cast<long long>(s % 60));
  return out;
}

std::string size_text(int64_t bytes) {
  char out[32];
  if (bytes >= 1000000000)
    std::snprintf(out, sizeof out, "%.1f GB", static_cast<double>(bytes) / 1e9);
  else if (bytes >= 1000000)
    std::snprintf(out, sizeof out, "%.0f MB", static_cast<double>(bytes) / 1e6);
  else
    std::snprintf(out, sizeof out, "%.0f KB", std::max(1.0, static_cast<double>(bytes) / 1e3));
  return out;
}

std::string shown(std::string_view s) { return html_escape(plain_text(s)); }

std::string day(int64_t unix_s) { return utc_text(unix_s).substr(0, 10); }

int64_t length_of(const Movie& m) {
  for (const MovieFile& f : m.files)
    if (f.probe.duration_ms >= 0) return f.probe.duration_ms;
  return -1;
}

// The film's pack as this hub names it.
std::string live_name(const Movie& m) { return m.name + std::string(movie::kPackEnding); }

std::string card(const Movie& m) {
  // With no poster the browser shows a moment of the video; it reads the video's index for it. A
  // film with neither shows its title.
  const std::string picture =
      m.poster.empty() && m.files.empty()
          ? "<div class=\"shot plate\"><span>" + shown(m.title) + "</span></div>"
      : m.poster.empty()
          ? "<video class=\"shot\" muted playsinline preload=\"metadata\" tabindex=\"-1\" src=\"" +
                file_path(m.files[0].name) + "#t=" + (length_of(m) > 20000 ? "8" : "1") +
                "\"></video>"
          : "<img class=\"shot\" loading=\"lazy\" alt=\"\" src=\"" + file_path(m.poster) + "\">";
  const std::string length = length_text(length_of(m));
  return "<article class=\"card film\"><div class=\"still\">" + picture +
         (length.empty() ? "" : "<span class=\"phase\">" + length + "</span>") +
         "</div><h2><a class=\"open\" href=\"" + page_path(m) + "\">" + shown(m.title) +
         "</a></h2><p class=\"meta\">" + day(m.time_s) + "</p></article>\n";
}

std::string movies_page(const HubSpec& spec, const Movies& m) {
  std::string h = head(spec, "Movies", false) + nav(spec, "Movies") +
                  "<main><p class=\"sum\"><span><b>" + std::to_string(m.list.size()) + "</b>" +
                  (m.list.size() == 1 ? "movie" : "movies") + "</span></p>";
  if (m.list.empty()) h += "<p class=\"none\">No movies here yet.</p>";
  h += "<div class=\"cards films\">";
  for (const Movie& one : m.list) h += card(one);
  return h + "</div></main>" + foot();
}

// The video on its page, and the line for a browser that cannot play it.
std::string video_html(const Movie& m) {
  const FilmProbe& p = m.files[0].probe;
  std::string h = "<video id=\"film\" controls playsinline preload=\"metadata\"";
  if (!m.poster.empty()) h += " poster=\"" + file_path(m.poster) + "\"";
  if (p.width > 0 && p.height > 0)  // the page keeps its shape while the video comes
    h += " style=\"aspect-ratio:" + std::to_string(p.width) + "/" + std::to_string(p.height) + "\"";
  h += ">";
  for (const MovieFile& f : m.files)
    h += "<source src=\"" + file_path(f.name) + "\" type=\"" + type_of(f.name) + "\">";
  if (!m.words.empty())
    h += "<track kind=\"captions\" label=\"Subtitles\" src=\"" + file_path(m.words) + "\">";
  std::string made = p.video;
  if (!p.video.empty() && !p.audio.empty()) made += " with " + p.audio + " sound";
  return h + "</video><p class=\"warn\" id=\"nofilm\" hidden>This browser cannot play this film" +
         (made.empty() ? std::string() : " (" + html_escape(made) + ")") +
         ". Save it and open it in a video player, or try another browser.</p>"
         "<script>document.querySelector(\"#film source:last-of-type\").addEventListener(\"error\","
         "function(){document.getElementById(\"nofilm\").hidden=false;});</script>";
}

// The film's page: drawn live, or its video when it has only that, when the page cannot draw it,
// or when the visitor asks for it (`?video`).
Answer movie_page(const HubSpec& spec, const Movies& all, const Movie& m, bool video,
                  const Site& site) {
  const std::string title = plain_text(m.title), top = head(spec, title, false);
  const bool has_live = !m.live.file.empty(), has_video = !m.files.empty();
  FilmStage stage;
  if (has_live && !(video && has_video))
    stage = film_stage(site, spec, m.live, file_path(live_name(m)), *all.packs);
  const bool live = has_live && (stage.draws || !has_video) && !(video && has_video);
  std::string h = top + nav(spec, "Movies");
  h += "<main class=\"filmpage\">";
  if (!live)
    h += video_html(m);
  else if (stage.draws)
    h += "<section class=\"stage\">" + stage.html + "</section>";
  else
    h += (m.poster.empty() ? "<div class=\"shot plate\"><span>" + shown(m.title) + "</span></div>"
                           : "<img class=\"shot\" alt=\"\" src=\"" + file_path(m.poster) + "\">") +
         "<p class=\"warn\">" + stage.why + "</p>";
  h += "<h2>" + shown(m.title) + "</h2><p class=\"meta\">";
  if (!m.live.by.empty()) h += shown(m.live.by) + " · ";
  if (!live) {
    const FilmProbe& p = m.files[0].probe;
    if (const std::string length = length_text(length_of(m)); !length.empty()) h += length + " · ";
    if (p.width > 0) h += std::to_string(p.width) + " × " + std::to_string(p.height) + " · ";
  }
  h += day(m.time_s) + "</p>";
  if (!m.about.empty()) h += "<p class=\"about\">" + shown(m.about) + "</p>";
  h += "<div class=\"act\">";
  if (live && has_video)
    h += "<a class=\"btn watch\" href=\"" + page_path(m) + "?video\">Watch as a video</a>";
  else if (has_live && video)
    h += "<a class=\"btn watch\" href=\"" + page_path(m) + "\">Watch it drawn live</a>";
  if (has_live)
    h += "<a class=\"btn\" download href=\"" + file_path(live_name(m)) + "\">Save the film (" +
         size_text(m.live.size) + ")</a>";
  for (size_t i = 0; i < m.files.size(); i++) {
    const MovieFile& f = m.files[i];
    h += "<a class=\"btn\" download href=\"" + file_path(f.name) + "\">" +
         (i == 0 ? std::string(has_live ? "Save the video" : "Save the film")
                 : "Save as " + (f.probe.video.empty() ? ending_of(f.name).substr(1)
                                                       : html_escape(f.probe.video))) +
         " (" + size_text(f.size) + ")</a>";
  }
  h += "</div>";
  if (has_live)
    h += "<p class=\"meta\">In the game: put the saved film in its movies folder and type <code>"
         "movie_play " +
         shown(m.name) + "</code> in the console.</p>";
  std::string more;
  size_t n = 0;
  for (const Movie& o : all.list) {
    if (&o == &m || n == kMoreMovies) continue;
    more += card(o);
    n++;
  }
  if (!more.empty()) h += "<h3>More movies</h3><div class=\"cards films\">" + more + "</div>";
  h += "</main>" + foot();
  if (live && stage.refresh_s > 0)
    return loading_page(spec, title, top, std::move(h), stage.refresh_s);
  return html(200, std::move(h), live ? 0 : 10);
}

std::string movies_json(const Movies& m) {
  std::vector<std::string> rows;
  for (const Movie& one : m.list) {
    std::vector<std::string> files;
    files.reserve(one.files.size());
    for (const MovieFile& f : one.files)
      files.push_back(gc::json_obj({{"file", gc::json_str(file_path(f.name))},
                                    {"type", gc::json_str(type_of(f.name))},
                                    {"size", std::to_string(f.size)},
                                    {"video", gc::json_str(f.probe.video)},
                                    {"audio", gc::json_str(f.probe.audio)},
                                    {"width", std::to_string(f.probe.width)},
                                    {"height", std::to_string(f.probe.height)}}));
    rows.push_back(gc::json_obj(
        {{"title", gc::json_str(plain_text(one.title))},
         {"about", gc::json_str(plain_text(one.about))},
         {"time", std::to_string(one.time_s)},
         {"duration_ms", std::to_string(length_of(one))},
         {"page", gc::json_str(page_path(one))},
         {"poster", gc::json_str(one.poster.empty() ? "" : file_path(one.poster))},
         {"subtitles", gc::json_str(one.words.empty() ? "" : file_path(one.words))},
         {"film", gc::json_str(one.live.file.empty() ? "" : file_path(live_name(one)))},
         {"film_size", std::to_string(one.live.size)},
         {"film_sha256", gc::json_str(one.live.sha)},
         {"by", gc::json_str(plain_text(one.live.by))},
         {"game", gc::json_str(plain_text(one.live.game))},
         {"map", gc::json_str(plain_text(one.live.map))},
         {"files", gc::json_arr(files)}}));
  }
  return gc::json_obj({{"total", std::to_string(m.list.size())}, {"movies", gc::json_arr(rows)}});
}

void missing(const HubSpec& spec, Answer& out) {
  out = html(404,
             head(spec, "No such movie", false) + nav(spec, "Movies") +
                 "<main><h2>No such movie</h2><p>It is not here any more. The others are on <a "
                 "href=\"/movies\">the Movies page</a>.</p></main>" +
                 foot(),
             0);
}

// The answer that is `file` off the disk, in the part asked for, as `name`.
void file_answer(const std::string& file, const std::string& name, const MovieAsk& ask,
                 Answer& out) {
  std::error_code ec;
  const fs::path p = path_of(file);
  const int64_t size = static_cast<int64_t>(fs::file_size(p, ec));
  const int64_t time_s = ec ? 0 : seconds_of(fs::last_write_time(p, ec));
  out = Answer{};
  if (ec) {
    out.code = 404;
    return;
  }
  out.etag = "\"" + std::to_string(size) + "-" + std::to_string(time_s) + "\"";
  if (ask.have == out.etag) {
    out.code = 304;
    return;
  }
  // A part of a file that has changed since the reader's first part would spoil it: all of it.
  const bool stale = !ask.if_range.empty() && ask.if_range != out.etag;
  const FilePart part = stale ? FilePart{200, 0, size} : file_part(ask.range, size);
  out.code = part.code;
  out.type = type_of(name);
  out.file = part.code == 416 ? "" : file;
  out.file_at = part.at;
  out.file_size = part.size;
  out.ranges = true;
  if (part.code == 206)
    out.content_range = "bytes " + std::to_string(part.at) + "-" +
                        std::to_string(part.at + part.size - 1) + "/" + std::to_string(size);
  if (part.code == 416) out.content_range = "bytes */" + std::to_string(size);
}

}  // namespace

bool movies_answer(const HubSpec& spec, const Movies* m, std::string_view target,
                   const MovieAsk& ask, const Site& site, Answer& out) {
  if (m == nullptr || !m->there) return false;
  std::string path = target_path(target);
  while (path.size() > 1 && path.back() == '/') path.pop_back();
  if (path == "/movies") {
    out = html(200, movies_page(spec, *m), 10);
    return true;
  }
  if (path == "/v1/movies") {
    out = Answer{};
    out.body = movies_json(*m);
    out.max_age_s = 10;
    return true;
  }
  if (path.starts_with(kPage)) {
    const std::string name = path.substr(kPage.size());
    for (const Movie& one : m->list)
      if (one.name == name) {
        out = movie_page(spec, *m, one, target.ends_with("?video"), site);
        return true;
      }
    missing(spec, out);
    return true;
  }
  if (!path.starts_with(kFiles)) return false;
  const std::string name = path.substr(kFiles.size());
  for (const Movie& one : m->list) {
    if (!one.live.file.empty() && name == live_name(one)) {
      file_answer(one.live.file, name, ask, out);
      return true;
    }
    const bool film = std::any_of(one.files.begin(), one.files.end(),
                                  [&](const MovieFile& f) { return f.name == name; });
    if (film || (name == one.poster && !name.empty())) {
      file_answer(m->dir + "/" + name, name, ask, out);
      return true;
    }
    if (name == one.words && !name.empty()) {
      const std::optional<std::string> text = read_small(path_of(m->dir + "/" + name), kMostWords);
      out = Answer{};
      out.code = text ? 200 : 404;
      out.type = "text/vtt";
      if (text) out.body = subtitles_vtt(*text);
      out.max_age_s = 60;
      return true;
    }
  }
  missing(spec, out);
  return true;
}

}  // namespace ge::hub
