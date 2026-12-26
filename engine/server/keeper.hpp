// PROGRAMS THAT END WITH THIS ONE (docs/hub.md § Watching in a browser): a process that starts
// helpers of its own (the hub's TV nodes) and must leave none behind, however it ends: closed,
// Ctrl-C, killed outright. Code that runs at the end does not run for a process that is killed, so
// somebody else holds the list.
//
// On Linux and macOS that is a small second process, the watcher, at the far end of a pipe: it is
// told each helper's id as it starts and as it stops, and when the pipe closes (the system closes
// it however this process ends) it asks those still on the list to stop, then makes them. On
// Windows it is a job object, which ends its processes when its last handle goes.
//
//   keeper_open(k, error)   before the first helper (the watcher keeps no other file of ours)
//   keeper_add(k, pid)      a helper started (spawn_detached)
//   keeper_drop(k, pid)     it was stopped or ended: its id may be another program's soon
//   keeper_close(k)         every helper still added is stopped
//
// ge:summary Helper programs that end with the one that started them, killed or not
// ge:keywords server process keeper orphan child parent-death killed watcher pipe job-object
// ge:keywords helper leftover
// ge:skill net
// ge:test tests/server_keeper_test.cpp
#pragma once

#include <cstdint>
#include <string>

namespace ge::server {

struct Keeper {
  intptr_t handle = -1;  // the pipe's end, or the job object
  long watcher = 0;      // the watcher's process id (0 on Windows)
};

// False with `error` when the system gives no watcher: helpers then run unkept.
bool keeper_open(Keeper& k, std::string& error);
void keeper_add(Keeper& k, long pid);
void keeper_drop(Keeper& k, long pid);
void keeper_close(Keeper& k);

}  // namespace ge::server
