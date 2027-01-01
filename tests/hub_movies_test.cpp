// engine/hub/movies.hpp: an MP4's index read (length, size, codecs, whole or cut short), a folder
// of films with what lies beside them, what is left out, the part of a file a Range asks for, the
// pages and the JSON, and a film sent in parts over loopback.
//
// ge:summary Test: the hub's movies: the folder's scan, MP4 probe, ranges, pages, a film sent
// ge:keywords test hub movies films range 206 416 mp4-probe srt poster phone
// ge:skill net testing
#include "hub/movies.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "hub/http.hpp"
#include "temp_dir.hpp"

using namespace ge::hub;
namespace fs = std::filesystem;
namespace gn = ge::net;

namespace {

std::string be(uint64_t v, int n) {
  std::string s;
  for (int i = n - 1; i >= 0; i--) s += static_cast<char>(v >> (8 * i));
  return s;
}
std::string box(const std::string& type, const std::string& body) {
  return be(body.size() + 8, 4) + type + body;
}
std::string track(const std::string& kind, const std::string& codec, int w, int h) {
  const std::string z(4, '\0');
  return box(
      "trak",
      box("tkhd", std::string(76, '\0') + be(static_cast<uint64_t>(w) << 16, 4) +
                      be(static_cast<uint64_t>(h) << 16, 4)) +
          box("mdia",
              box("hdlr", z + z + kind + std::string(12, '\0')) +
                  box("minf",
                      box("stbl", box("stsd", z + be(1, 4) + box(codec, std::string(8, '\0')))))));
}
// An MP4 of `ms` with the index first, then `media` bytes of its samples.
std::string mp4(const std::string& video, const std::string& audio, int ms, size_t media = 64) {
  std::string samples(media, '\0');
  for (size_t i = 0; i < media; i++) samples[i] = static_cast<char>('a' + i % 26);
  const std::string mvhd = std::string(12, '\0') + be(1000, 4) + be(static_cast<uint64_t>(ms), 4) +
                           std::string(80, '\0');
  return box("ftyp", "isom") +
         box("moov", box("mvhd", mvhd) + track("vide", video, 1920, 1080) +
                         (audio.empty() ? "" : track("soun", audio, 0, 0))) +
         box("mdat", samples);
}

// A scratch folder; its files were written long ago unless said.
struct Folder {
  fs::path dir;
  explicit Folder(const char* name) : dir(fs::temp_directory_path() / name) {
    ge::test::clear_dir(dir);
    fs::create_directories(dir);
  }
  ~Folder() { ge::test::clear_dir(dir); }
  void put(const std::string& name, const std::string& bytes, int ago_s = 1000) const {
    std::ofstream(dir / name, std::ios::binary) << bytes;
    fs::last_write_time(dir / name, fs::file_time_type::clock::now() - std::chrono::seconds(ago_s));
  }
};

int64_t now_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

Answer ask(const Movies& m, const std::string& target, const MovieAsk& how = {}) {
  HubSpec spec;
  spec.game = "Test";
  Answer a;
  a.code = 0;
  movies_answer(spec, &m, target, how, a);
  return a;
}

}  // namespace

TEST(an_mp4_says_its_length_its_size_and_who_plays_it) {
  const Folder f("ge-hub-movies-probe");
  const auto probe = [&](const std::string& bytes) {
    f.put("x.mp4", bytes);
    return probe_film((f.dir / "x.mp4").string());
  };
  FilmProbe p = probe(mp4("avc1", "mp4a", 83500));
  CHECK(p.whole && p.plays && p.phone);
  CHECK(p.video == "H.264" && p.audio == "AAC");
  CHECK(p.duration_ms == 83500 && p.width == 1920 && p.height == 1080);
  p = probe(mp4("av01", "Opus", 1000));
  CHECK(p.whole && p.plays && !p.phone);
  p = probe(mp4("ap4h", "", 1000));
  CHECK(p.whole && !p.plays && p.video == "ProRes");
  // Every cut of one is a file still coming, and none reads past its end.
  const std::string whole = mp4("avc1", "mp4a", 1000);
  for (size_t n = 0; n < whole.size(); n++) CHECK(!probe(whole.substr(0, n)).whole);
  // A box that claims more than there is.
  std::string bad = whole;
  bad[bad.find("trak") - 4] = '\x7f';
  CHECK(!probe(bad).plays);
}

TEST(a_folder_of_films_is_listed_with_what_lies_beside_them) {
  const Folder f("ge-hub-movies-scan");
  f.put("night-watch.mp4", mp4("av01", "Opus", 60000), 500);
  f.put("night-watch-phone.mp4", mp4("avc1", "mp4a", 60000), 400);
  f.put("night-watch.jpg", "jpeg");
  f.put("night-watch.txt", "The Night Watch\r\n\r\nA film <b>by</b> nobody.\n");
  f.put("night-watch.srt", "1\r\n00:00:01,500 --> 00:00:02,000\r\nWho goes, there?\r\n");
  f.put("older_one.webm", "\x1a\x45\xdf\xa3 and so on", 9000);
  f.put("edit.mov", mp4("ap4h", "", 1000));
  f.put("cut.mp4", mp4("avc1", "", 1000).substr(0, 200));
  f.put("coming.mp4", mp4("avc1", "", 1000), 2);
  f.put("notes.txt", "of no film");
  f.put("night.ges", "a film's text");
  Movies m;
  m.dir = f.dir.string();
  CHECK(movies_scan(m, now_s()));
  CHECK(m.there && m.list.size() == 2);
  if (m.list.size() != 2) return;
  const Movie& n = m.list[0];
  CHECK(n.name == "night-watch" && n.title == "The Night Watch");
  CHECK(n.about == "A film <b>by</b> nobody.");
  CHECK(n.poster == "night-watch.jpg" && n.words == "night-watch.srt");
  // Both files are one film's, the one every phone plays first.
  CHECK(n.files.size() == 2 && n.files[0].name == "night-watch-phone.mp4");
  CHECK(m.list[1].title == "Older one");
  // What is left out is said once, with what to do.
  CHECK(m.said.size() == 2 || m.said.size() == 3);
  std::string said;
  for (const std::string& s : m.said) said += s + "\n";
  CHECK(has(said, "edit.mov is left out: no browser plays ProRes; next: ffmpeg"));
  CHECK(has(said, "cut.mp4 is left out"));
  CHECK(!has(said, "coming.mp4"));
  m.said.clear();
  CHECK(!movies_scan(m, now_s()) && m.said.empty());
  // The file still being written comes in once it has been left alone.
  CHECK(movies_scan(m, now_s() + 60) && m.list.size() == 3);
  // A film taken away goes.
  fs::remove(f.dir / "coming.mp4");
  CHECK(movies_scan(m, now_s() + 60) && m.list.size() == 2);

  const Answer page = ask(m, "/movies");
  CHECK(page.code == 200 && has(page.body, "The Night Watch") && has(page.body, "1:00"));
  CHECK(has(page.body, "href=\"/movie/night-watch\""));
  const Answer one = ask(m, "/movie/night-watch");
  CHECK(one.code == 200 && has(one.body, "A film &lt;b&gt;by&lt;/b&gt; nobody."));
  CHECK(one.body.find("night-watch-phone.mp4") < one.body.find("night-watch.mp4"));
  CHECK(has(one.body, "playsinline") && has(one.body, "<track"));
  CHECK(has(ask(m, "/v1/movies").body, "\"total\":2"));
  CHECK(has(ask(m, "/movie-files/night-watch.srt").body,
            "00:00:01.500 --> 00:00:02.000\nWho goes, there?"));
  // Nothing but the films' own files is ever sent.
  for (const char* no : {"/movie/none", "/movie-files/notes.txt", "/movie-files/night-watch.txt",
                         "/movie-files/../x", "/movie-files/%2e%2e%2fx", "/movie-files/edit.mov"})
    CHECK(ask(m, no).code == 404 && ask(m, no).file.empty());
  CHECK(ask(m, "/demos").code == 0);
  Movies none;
  none.dir = (f.dir / "not-there").string();
  movies_scan(none, now_s());
  CHECK(!none.there && ask(none, "/movies").code == 0);
}

TEST(a_range_names_the_part_of_a_file) {
  const auto is = [](const char* range, int code, int64_t at, int64_t size) {
    const FilePart p = file_part(range, 1000);
    return p.code == code && p.at == at && p.size == size;
  };
  CHECK(is("", 200, 0, 1000));
  CHECK(is("bytes=0-1", 206, 0, 2));  // what an iPhone asks first
  CHECK(is("bytes=0-", 206, 0, 1000));
  CHECK(is("bytes=900-5000", 206, 900, 100));
  CHECK(is("bytes=-100", 206, 900, 100));
  CHECK(is("bytes=-5000", 206, 0, 1000));
  CHECK(is("bytes=999-", 206, 999, 1));
  CHECK(is("bytes=1000-", 416, 0, 0));
  CHECK(is("bytes=-0", 416, 0, 0));
  for (const char* whole : {"bytes=", "bytes=-", "bytes=5-2", "bytes=a-b", "bytes=0-1,5-6",
                            "lines=0-1", "bytes=99999999999999999999-"})
    CHECK(is(whole, 200, 0, 1000));
}

TEST(a_film_is_sent_in_the_part_asked_for) {
  HttpServer s;
  std::string err;
  if (!http_open(s, gn::loopback_v4(0), err)) {
    ge::test::skip("no loopback TCP socket here: " + err);
    return;
  }
  const Folder f("ge-hub-movies-http");
  const std::string film = mp4("avc1", "mp4a", 1000, gn::kStreamBacklog * 5 + 17);
  f.put("film.mp4", film);
  Movies m;
  m.dir = f.dir.string();
  movies_scan(m, now_s());
  s.movies = &m;
  HubSpec spec;
  spec.game = "Test";
  const Poller p;
  int64_t now = 0;
  const auto get = [&](const std::string& more, const char* method = "GET") {
    gn::TcpStream c;
    CHECK(gn::tcp_connect(c, s.listener.local, &err));
    const std::string req =
        std::string(method) + " /movie-files/film.mp4 HTTP/1.1\r\nHost: hub\r\n" + more + "\r\n";
    gn::tcp_send_bytes(c, reinterpret_cast<const uint8_t*>(req.data()), req.size());
    std::string got;
    for (int i = 0; i < 20000 && !c.closed; i++) {
      http_update(s, p, spec, now += 1000);
      gn::tcp_pump(c);
      std::vector<uint8_t> bytes;
      gn::tcp_take_bytes(c, bytes);
      got.append(bytes.begin(), bytes.end());
    }
    gn::tcp_close(c);
    return got;
  };
  const auto body = [](const std::string& got) { return got.substr(got.find("\r\n\r\n") + 4); };
  const std::string all = get("");
  CHECK(all.starts_with("HTTP/1.1 200 OK\r\n") && has(all, "Accept-Ranges: bytes\r\n"));
  CHECK(has(all, "Content-Type: video/mp4\r\n"));
  CHECK(body(all) == film);
  const std::string part = get("Range: bytes=300000-900000\r\n");
  CHECK(part.starts_with("HTTP/1.1 206 Partial Content\r\n"));
  CHECK(has(part, "Content-Range: bytes 300000-900000/" + std::to_string(film.size()) + "\r\n"));
  CHECK(has(part, "Content-Length: 600001\r\n"));
  CHECK(body(part) == film.substr(300000, 600001));
  CHECK(has(get("Range: bytes=99999999-\r\n"), "416 Range Not Satisfiable"));
  // A part asked for of a film that is not that one any more: all of it.
  CHECK(get("Range: bytes=5-6\r\nIf-Range: \"1-1\"\r\n").starts_with("HTTP/1.1 200 OK"));
  const std::string head = get("", "HEAD");
  CHECK(has(head, "Content-Length: " + std::to_string(film.size())) && body(head).empty());
  const size_t at = all.find("ETag: ") + 6;
  const std::string tag = all.substr(at, all.find("\r\n", at) - at);
  CHECK(get("If-None-Match: " + tag + "\r\n").starts_with("HTTP/1.1 304"));
  http_close(s);
}
