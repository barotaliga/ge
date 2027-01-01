// The films' content packs made on a thread of their own (film_packs.hpp).
//
// ge:summary FilmPacks defined: the queue, the worker, a failed film tried again later
// ge:keywords hub movies film-packs worker queue retry
// ge:skill net movie
// ge:test tests/hub_live_films_test.cpp
#include "hub/film_packs.hpp"

#include <algorithm>
#include <utility>

namespace ge::hub {

namespace {
constexpr int64_t kAgainS = 60;
}

FilmPacks::~FilmPacks() {
  {
    const std::lock_guard<std::mutex> hold(lock_);
    stop_ = true;
  }
  wake_.notify_all();
  if (worker_.joinable()) worker_.join();
}

FilmState FilmPacks::ask(const Site& site, const HubSpec& spec, const LiveFilm& film,
                         FilmContent& out, std::string& why) {
  const std::lock_guard<std::mutex> hold(lock_);
  const bool queued = std::ranges::any_of(jobs_, [&](const Job& j) { return j.sha == film.sha; });
  if (queued) return FilmState::making;
  if (film_content_kept(site, film.sha, out)) return FilmState::made;
  if (const auto f = failed_.find(film.sha); f != failed_.end()) {
    if (site.unix_s - f->second.at_s < kAgainS) {
      why = f->second.why;
      return FilmState::failed;
    }
    failed_.erase(f);
  }
  jobs_.push_back({site, &spec, film.sha, film.file});
  if (!worker_.joinable()) worker_ = std::thread([this] { work(); });
  wake_.notify_all();
  return FilmState::making;
}

void FilmPacks::again(const Site& site, const LiveFilm& film) {
  const std::lock_guard<std::mutex> hold(lock_);
  content_forget_film(site, film.sha);
}

void FilmPacks::work() {
  std::unique_lock<std::mutex> hold(lock_);
  for (;;) {
    wake_.wait(hold, [this] { return stop_ || !jobs_.empty(); });
    if (stop_) return;
    const Job job = jobs_.front();
    hold.unlock();
    FilmContent made;
    std::string why;
    const bool ok = film_content(job.site, *job.spec, job.sha, job.file, made, why);
    hold.lock();
    // One whose game's files are still being opened is asked for again by its waiting page.
    if (!ok && !made.opening) failed_[job.sha] = {why, job.site.unix_s};
    jobs_.pop_front();
  }
}

}  // namespace ge::hub
