// A PROGRAM KEPT RUNNING BY THE SYSTEM, as the files and commands it takes (docs/gamecli.md § A
// service): what each system needs to start a program again after a crash and a reboot, worked out
// and nothing done, so `service add --dry-run` shows it, a test reads every system's on any
// machine, and service.cpp carries it out.
//
//   systemd (Linux)         a unit: the user's own (`~/.config/systemd/user`), or the machine's
//   launchd (macOS)         a LaunchAgent (`~/Library/LaunchAgents`), or a LaunchDaemon
//   the Task Scheduler      a task at log on, or at start. A task neither keeps a log nor starts a
//   (Windows)               failed program again, so it runs `<cli> service run <name>`, which does
//
// ENDED AND FAILED. A program that ends by itself with exit code 0 (`quit`, a stop signal) stays
// ended; one that fails is started again after `kRestartSeconds`.
//
// WHOSE. By default everything is the user's own and needs no administrator. A machine's service
// (`system`) is written into `staged`, a file of the user's, and its commands (`admin`) are the
// administrator's to run: the CLI itself never runs as one. Either way the program runs as the
// user, never as the administrator.
//
// ge:summary A program as a system service: systemd, launchd and Task Scheduler files and commands
// ge:keywords service service_plan systemd unit launchd launchagent plist task-scheduler schtasks
// ge:keywords reboot autostart keep-running restart-on-failure secret_word
// ge:skill agent-interface
// ge:test tests/gamecli_service_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ge::gamecli {

enum class ServiceOs : uint8_t { systemd, launchd, tasks };
ServiceOs this_service_os();

inline constexpr int kRestartSeconds = 5;

struct ServiceAsk {
  std::string cli, title;         // the CLI's name (every service's begins with it), the game's
  std::string name;               // as the player named it (service_name)
  std::vector<std::string> argv;  // the program's whole path, then its arguments
  std::string folder;             // the folder it runs in
  std::string log;                // where its output goes, added to
  std::string home;               // the user's home folder
  std::string config;             // systemd: the user's config folder (`~/.config`)
  std::string user;               // who it runs as (Windows: `MACHINE\name`)
  long uid = 0;                   // launchd: that user's number
  std::string state;              // the CLI's state folder, where `staged` goes
  std::string cli_path;           // Windows: the CLI's own path
  std::string logs;               // Windows: the CLI's logs folder
  bool system = false;            // the machine's, started before anyone logs in
};

using ServiceCommands = std::vector<std::vector<std::string>>;

struct ServicePlan {
  std::string id;      // as the system knows it
  std::string file;    // the file the system reads ("": it keeps its own copy of `staged`)
  std::string staged;  // where the CLI writes it first ("": straight into `file`)
  std::string text;    // what it says, UTF-8
  bool utf16 = false;  // written as UTF-16 (the Task Scheduler's)
  ServiceCommands add, start, stop, restart;
  ServiceCommands remove, removed;  // before its file is deleted, and after
  std::vector<std::string> ask;     // prints its state (service_pid reads it; empty: none)
};

// 1 to 40 of a-z, 0-9 and dashes, a letter or a digit first.
bool service_name(std::string_view name);
ServicePlan service_plan(const ServiceAsk& ask, ServiceOs os);
// The process `ask` printed; 0 when it does not run.
long service_pid(std::string_view printed, ServiceOs os);
// The word of `args` that sets a password or another secret ("" none): a service's file and its
// command line can be read by others. A flag (`--password=x`), a setting (`+set rcon_password x`,
// `+rcon_password x`) or a name and password in an address.
std::string secret_word(const std::vector<std::string>& args);
// `text` as UTF-16, little end first, with its mark.
std::string utf16_file(std::string_view text);

}  // namespace ge::gamecli
