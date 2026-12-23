// A map learnt beside the game (bot/squad/nav_job.hpp).
//
// ge:summary Runs a squad's nav build, on its own thread or the caller's, and stops it
// ge:keywords nav-job nav_job_start build_map_nav thread stop join exception
// ge:skill bots shooterbots
#include "bot/squad/nav_job.hpp"

#include <exception>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/map_nav.hpp"
#include "core/thread_name.hpp"

namespace shooters_edge::net {

namespace {

void build(NavJob& job) {
  try {
    job.built = bt::build_map_nav(ge::shooterbots::BotView(job.rest->s), job.loaded->spec,
                                  *job.book, job.start_class, job.nav->nav, job.error, job.set);
  } catch (const std::exception& e) {  // off the main thread nobody else would catch it
    job.built = false;
    job.error = e.what();
  }
  job.done = true;
}

}  // namespace

NavJob::~NavJob() {
  stop = true;
  if (worker.joinable()) worker.join();
}

void nav_job_start(NavJob& job, bool beside) {
  job.set.stop = &job.stop;
  if (!beside) {
    build(job);
    return;
  }
  job.worker = std::thread([&job] {
    ge::core::name_this_thread("nav");
    build(job);
  });
}

}  // namespace shooters_edge::net
