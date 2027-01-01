// Tests an archive that a site lists by a page of its own, against a site of the test's: its list
// read and kept on disk, a zip in it that comes whole made a folder of its recordings, one without
// any refused with nothing left of it, and every site asked anew.
//
// ge:summary Tests archives listed by a site's page: fetched whole, unpacked, their lists kept
// ge:keywords test net-recordings tar list-cache view-archive zip-of-demos settled files_of
// ge:skill replay net testing
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "net/tcp_socket.hpp"
#include "replay/net_recordings.hpp"
#include "temp_dir.hpp"
#include "vfs/zip.hpp"

using namespace ge::replay;
namespace gn = ge::net;
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

// A site that answers each address as it is written, its '%' and last '/' too.
class Site {
 public:
  std::map<std::string, std::string> pages;  // filled before `open`

  bool open() {
    std::string why;
    if (!gn::tcp_listen(listener_, gn::loopback_v4(0), &why)) {
      ge::test::skip("no loopback TCP socket here: " + why);
      return false;
    }
    hand_ = std::thread([this] {
      while (!over_) {
        gn::TcpStream s;
        if (gn::tcp_accept(listener_, s)) answer(s);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    });
    return true;
  }
  std::string url() const { return "http://127.0.0.1:" + std::to_string(listener_.local.port); }
  size_t times(const std::string& page) {
    const std::lock_guard hold(lock_);
    return asked_[page];
  }
  ~Site() {
    over_ = true;
    if (hand_.joinable()) hand_.join();
    gn::tcp_close_listener(listener_);
  }

 private:
  void answer(gn::TcpStream& s) {
    std::vector<uint8_t> in;
    std::string head;
    while (!over_ && !s.closed && head.find("\r\n\r\n") == std::string::npos) {
      gn::tcp_pump(s);
      gn::tcp_take_bytes(s, in);
      head.assign(in.begin(), in.end());
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const size_t from = head.find(' ') + 1;
    const std::string page = head.substr(from, head.find(' ', from) - from);
    const auto p = pages.find(page);
    const bool has = p != pages.end();
    std::string out = has ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 404 Not Found\r\n";
    out += "Connection: close\r\nContent-Length: " + std::to_string(has ? p->second.size() : 0) +
           "\r\n\r\n";
    if (has) out += p->second;
    {
      const std::lock_guard hold(lock_);
      asked_[page]++;
    }
    gn::tcp_send_bytes(s, reinterpret_cast<const uint8_t*>(out.data()), out.size());
    gn::tcp_flush({&s});
    gn::tcp_close(s);
  }

  gn::TcpListener listener_;
  std::map<std::string, size_t> asked_;
  std::mutex lock_;
  std::atomic<bool> over_ = false;
  std::thread hand_;
};

std::string zip_of(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
  const std::vector<uint8_t> b = ge::vfs::write_stored_zip(files);
  return {b.begin(), b.end()};
}
std::string row(const std::string& name, size_t size) {
  return "<tr><td><a href=\"/\">" + name + "</a><td><td>1998-08-22 15:02:46<td>" +
         std::to_string(size) + "</tr>";
}

void begin(NetRecordings& net, const Site& site, const fs::path& folder) {
  NetRecordingsSetup s;
  s.folder = (folder / "demos").string();
  s.cache = (folder / "lists").string();
  s.reading.endings = {".rec"};
  s.reading.archive_org = site.url();
  net.set(std::move(s));
  net.open(0);
}
// Steps until `is`, ten seconds at most.
template <class T>
bool until(NetRecordings& net, const T& is) {
  for (int i = 0; i < 5000; i++) {
    net.step();
    if (is()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  return false;
}

}  // namespace

TEST(an_archives_page_is_kept_and_a_zip_in_it_comes_whole) {
  const std::string page = "/download/old/all.tar/";
  const std::string two =
      zip_of({{"../../b.rec", bytes_of("second")}, {"x/a.rec", bytes_of("first")}, {"n.txt", {1}}});
  const std::string none = zip_of({{"n.txt", {1}}});
  Site site;
  site.pages["/metadata/old"] = R"({"files":[{"name":"all.tar","size":"99"}]})";
  site.pages[page] = row("s/t/two.zip", two.size()) + row("s/t/none.zip", none.size()) +
                     row("s/t/cut.zip", two.size() + 1);
  site.pages[page + "s%2Ft%2Ftwo.zip"] = site.pages[page + "s%2Ft%2Fcut.zip"] = two;
  site.pages[page + "s%2Ft%2Fnone.zip"] = none;
  if (!site.open()) return;
  const fs::path folder = fs::temp_directory_path() / "ge_net_archive";
  ge::test::clear_dir(folder);
  const std::string at = site.url() + page + "s%2Ft%2F";
  const fs::path kept = folder / "demos" / "old" / "all.tar_t";
  {
    ge::console::Cvars cvars;
    NetRecordings net;
    net.add_settings(cvars);
    cvars.set("demo_sources", "archive:old", ge::console::Source::local);
    CHECK(!net.settled());  // the sites were not read yet
    begin(net, site, folder);
    CHECK(until(net, [&] { return net.settled(); }));
    CHECK(net.sites()[0].state == NetSite::State::listed && net.sites()[0].count == 3);
    CHECK(net.site_of(at + "two.zip") == 0 && site.times(page) == 1);

    net.fetch(at + "none.zip");
    net.fetch(at + "cut.zip");
    net.fetch(at + "two.zip");
    CHECK(until(net, [&] { return net.coming() == 0; }));
    CHECK(net.fetching(at + "none.zip").why == "there is no demo in it");
    CHECK(net.fetching(at + "cut.zip").state == NetFetch::State::failed);
    for (const char* left : {"none", "none.part", "cut", "two.part"})
      CHECK_MSG(!fs::exists(kept / left), left);
    const std::vector<std::string> files = net.files_of(at + "two.zip");
    CHECK(files.size() == 2 && fs::path(files[0]) == kept / "two" / "a.rec");
    CHECK(net.file_of(at + "two.zip") == files[0] && fs::file_size(files[1]) == 6);
  }
  // Started anew: the kept list answers, and what is here is no longer the site's.
  ge::console::Cvars cvars;
  NetRecordings net;
  net.add_settings(cvars);
  cvars.set("demo_sources", "archive:old", ge::console::Source::local);
  begin(net, site, folder);
  CHECK(until(net, [&] { return net.settled(); }));
  CHECK(site.times(page) == 1 && site.times("/metadata/old") == 1);
  CHECK(net.sites()[0].count == 3 && net.site_of(at + "two.zip") == -1);
  net.ask_again();
  CHECK(until(net, [&] { return net.settled(); }));
  CHECK(site.times(page) == 2 && site.times("/metadata/old") == 2);
  // A kept list past its day is asked for, and the old file goes.
  for (const auto& f : fs::directory_iterator(folder / "lists"))
    fs::last_write_time(f.path(), fs::file_time_type::clock::now() - std::chrono::hours(25));
  begin(net, site, folder);
  CHECK(until(net, [&] { return net.settled(); }) && site.times(page) == 3);
  ge::test::clear_dir(folder);
}
