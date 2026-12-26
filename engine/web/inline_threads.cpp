// THREADS ON A PAGE THAT HAS NONE. A web build is one thread (a hub page is not isolated, so the
// browser gives it no shared memory), and there the C library refuses every new thread, which the
// C++ library turns into an exception and a web build, which has none, into an abort: one
// `std::async` anywhere in a map's load ended the whole game with no word on the page. So a web
// viewer brings its own `pthread_create`: the new thread's work runs at once, whole, on the page's
// thread, and is over when the call returns. Work handed out and waited for (a solve's rows, a
// level's bake beside the frames) gives the same bits, only later.
//
// A worker that sleeps until it is given work can never be woken here: its wait says which rule it
// broke and stops the game with those words, as a loop that never ends would say nothing.
//
// ge:summary The web build's threads: a new thread's work runs at once on the page's own thread
// ge:keywords web pthread_create std-thread std-async single-thread wasm abort inline-threads
// ge:keywords condition-variable worker-loop emscripten
// ge:skill net perf
#include <pthread.h>

#include <cstdio>
#include <cstdlib>

namespace {

int inside = 0;            // how many handed-out works are running, one within another
unsigned long made = 0;    // each one's number, so no two compare equal
constexpr int kDeep = 64;  // works that start works: past this it is a loop, not a job

}  // namespace

extern "C" {

int pthread_create(pthread_t* thread, const pthread_attr_t*, void* (*work)(void*), void* with) {
  if (inside >= kDeep) return 11;  // EAGAIN: refused, as a system out of threads would
  *thread = reinterpret_cast<pthread_t>(++made);
  inside++;
  work(with);
  inside--;
  return 0;
}

// Over since it was made; nobody here reads what a thread returned.
int pthread_join(pthread_t, void** result) {
  if (result != nullptr) *result = nullptr;
  return 0;
}

int pthread_detach(pthread_t) { return 0; }

int __wrap_pthread_cond_wait(pthread_cond_t*, pthread_mutex_t*) {
  std::fprintf(
      stderr,
      "a thread's work waits to be woken, and a web build has one thread: give it its work "
      "before it starts, or leave it out of the web build\n");
  std::abort();
}

}  // extern "C"
