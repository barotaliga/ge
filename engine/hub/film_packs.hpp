// THE FILMS' FILES MADE READY OFF THE PAGES' THREAD (docs/hub.md § Movies): what a film draws from
// (content.hpp's `film_content`) takes its game seconds to work out and pack, so it is done here,
// one film at a time, while its page waits and every other page is answered. Asked once a film
// file: what was made is read back from then on. One that failed is tried again a minute later.
//
//   packs.ask(site, spec, film, out, why)   made, being made, or not (the reason)
//   packs.again(site, film)                 made anew on the next ask (a map it lacked has come)
//
// ge:summary The films' content packs made on a worker thread, one at a time, once a film
// ge:keywords hub movies film-packs film_content worker thread queue live-film
// ge:skill net movie
// ge:test tests/hub_live_films_test.cpp
#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include "hub/content.hpp"
#include "hub/live_films.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

enum class FilmState : uint8_t { made, making, failed };

class FilmPacks {
 public:
  FilmPacks() = default;
  ~FilmPacks();  // waits for the one being made
  FilmPacks(const FilmPacks&) = delete;
  FilmPacks& operator=(const FilmPacks&) = delete;

  // `spec` and what `site` points at outlive this.
  FilmState ask(const Site& site, const HubSpec& spec, const LiveFilm& film, FilmContent& out,
                std::string& why);
  void again(const Site& site, const LiveFilm& film);

 private:
  struct Job {
    Site site;
    const HubSpec* spec = nullptr;
    std::string sha, file;
  };
  struct Failed {
    std::string why;
    int64_t at_s = 0;
  };
  void work();

  std::mutex lock_;
  std::condition_variable wake_;
  std::deque<Job> jobs_;  // the first is the one being made
  std::map<std::string, Failed> failed_;
  std::thread worker_;
  bool stop_ = false;
};

}  // namespace ge::hub
