// The files and commands of a service on each system (service_plan.hpp), pure.
//
// ge:summary Service files and commands per system, defined: unit, plist, task, quoting, secrets
// ge:keywords service_plan systemd-unit launchd-plist task-xml exec-start quoting utf16_file
// ge:skill agent-interface
// ge:test tests/gamecli_service_test.cpp
#include "cli/game/service_plan.hpp"

#include <algorithm>
#include <cstdlib>

namespace ge::gamecli {

namespace {

bool is_name(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
         c == '-';
}

std::string with_slash(const std::string& dir, const char* rest) {
  return dir + (dir.empty() || dir.back() == '/' ? "" : "/") + rest;
}

void replace_all(std::string& s, std::string_view from, std::string_view to) {
  for (size_t at = s.find(from); at != s.npos; at = s.find(from, at + to.size()))
    s.replace(at, from.size(), to);
}

// systemd reads `%` as the start of one of its own words everywhere in a unit.
std::string unit_text(std::string s) {
  replace_all(s, "%", "%%");
  return s;
}

// A word of ExecStart. `$` names a variable in the arguments, never in the program's path.
std::string unit_word(const std::string& word, bool program) {
  std::string s = unit_text(word);
  replace_all(s, "\\", "\\\\");
  replace_all(s, "\"", "\\\"");
  if (!program) replace_all(s, "$", "$$");
  const bool plain = !s.empty() && std::ranges::all_of(s, [](char c) {
    return is_name(c) || c == '/' || c == '.' || c == ',' || c == ':' || c == '=' || c == '+';
  });
  return plain ? s : "\"" + s + "\"";
}

std::string xml(std::string s) {
  replace_all(s, "&", "&amp;");
  replace_all(s, "<", "&lt;");
  replace_all(s, ">", "&gt;");
  replace_all(s, "\"", "&quot;");
  return s;
}

// A word as Windows' programs read it back from their command line.
std::string windows_word(const std::string& word) {
  if (!word.empty() && word.find_first_of(" \t\"") == word.npos) return word;
  std::string out = "\"";
  size_t slashes = 0;
  for (const char c : word) {
    if (c == '\\') {
      slashes++;
      continue;
    }
    out.append(c == '"' ? slashes * 2 + 1 : slashes, '\\');
    slashes = 0;
    out += c;
  }
  out.append(slashes * 2, '\\');
  return out + "\"";
}

void systemd(const ServiceAsk& a, ServicePlan& p) {
  p.id += ".service";
  std::string& t = p.text;
  t = "# Written by `" + a.cli + " service add " + a.name + "`; taken out by `" + a.cli +
      " service remove " + a.name +
      "`.\n[Unit]\nDescription=" + unit_text(a.title + ": " + a.name) + "\n";
  if (a.system) t += "Wants=network-online.target\nAfter=network-online.target\n";
  t += "\n[Service]\n";
  if (a.system) t += "User=" + unit_text(a.user) + "\n";
  t += "ExecStart=";
  for (size_t i = 0; i < a.argv.size(); i++) t += (i ? " " : "") + unit_word(a.argv[i], i == 0);
  t += "\nWorkingDirectory=" + unit_text(a.folder) + "\nStandardOutput=append:" + unit_text(a.log) +
       "\nStandardError=append:" + unit_text(a.log) +
       "\nRestart=on-failure\nRestartSec=" + std::to_string(kRestartSeconds) +
       "\nNoNewPrivileges=true\n\n[Install]\nWantedBy=" +
       (a.system ? "multi-user.target" : "default.target") + "\n";

  const auto ctl = [&](std::vector<std::string> words) {
    std::vector<std::string> c = a.system ? std::vector<std::string>{"sudo", "systemctl"}
                                          : std::vector<std::string>{"systemctl", "--user"};
    c.insert(c.end(), words.begin(), words.end());
    return c;
  };
  if (a.system) {
    p.file = "/etc/systemd/system/" + p.id;
    p.staged = with_slash(a.state, p.id.c_str());
    p.add.push_back({"sudo", "install", "-m", "600", "-o", "root", p.staged, p.file});
  } else {
    p.file = with_slash(a.config, "systemd/user/") + p.id;
  }
  p.add.push_back(ctl({"daemon-reload"}));
  p.add.push_back(ctl({"enable", "--now", p.id}));
  p.start = {ctl({"start", p.id})};
  p.stop = {ctl({"stop", p.id})};
  p.restart = {ctl({"restart", p.id})};
  p.remove = {ctl({"disable", "--now", p.id})};
  if (a.system) p.remove.push_back({"sudo", "rm", p.file});
  p.removed = {ctl({"daemon-reload"})};
  p.ask = {"systemctl", "show", p.id, "--property=MainPID"};
  if (!a.system) p.ask.insert(p.ask.begin() + 1, "--user");
}

void launchd(const ServiceAsk& a, ServicePlan& p) {
  const auto key = [](const char* k, const std::string& v) {
    return std::string("  <key>") + k + "</key>\n  <string>" + xml(v) + "</string>\n";
  };
  std::string& t = p.text;
  t = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
      "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\">\n<dict>\n";
  t += key("Label", p.id);
  if (a.system) t += key("UserName", a.user);
  t += "  <key>ProgramArguments</key>\n  <array>\n";
  for (const std::string& w : a.argv) t += "    <string>" + xml(w) + "</string>\n";
  t += "  </array>\n" + key("WorkingDirectory", a.folder) + key("StandardOutPath", a.log) +
       key("StandardErrorPath", a.log);
  // A background job's clock and processor are held back; a game's server must keep time.
  t += key("ProcessType", "Interactive");
  t += "  <key>RunAtLoad</key>\n  <true/>\n"
       "  <key>KeepAlive</key>\n  <dict>\n    <key>SuccessfulExit</key>\n    <false/>\n  </dict>\n"
       "  <key>ThrottleInterval</key>\n  <integer>" +
       std::to_string(kRestartSeconds) + "</integer>\n</dict>\n</plist>\n";

  const std::string domain = a.system ? "system" : "gui/" + std::to_string(a.uid);
  const auto ctl = [&](std::vector<std::string> words) {
    std::vector<std::string> c = {"launchctl"};
    if (a.system) c.insert(c.begin(), "sudo");
    c.insert(c.end(), words.begin(), words.end());
    return c;
  };
  const std::string plist = p.id + ".plist";
  if (a.system) {
    p.file = "/Library/LaunchDaemons/" + plist;
    p.staged = with_slash(a.state, plist.c_str());
    p.add.push_back(
        {"sudo", "install", "-m", "600", "-o", "root", "-g", "wheel", p.staged, p.file});
  } else {
    p.file = with_slash(a.home, "Library/LaunchAgents/") + plist;
  }
  p.start = {ctl({"bootstrap", domain, p.file})};
  p.add.push_back(p.start[0]);
  p.stop = {ctl({"bootout", domain + "/" + p.id})};
  p.restart = {ctl({"kickstart", "-k", domain + "/" + p.id})};
  p.remove = p.stop;
  if (a.system) p.remove.push_back({"sudo", "rm", p.file});
  p.ask = {"launchctl", "print", domain + "/" + p.id};
}

void tasks(const ServiceAsk& a, ServicePlan& p) {
  p.utf16 = true;
  p.staged = a.state + "\\" + p.id + ".xml";
  const std::string runs = "--headless " + windows_word(a.cli_path) + " service run " + a.name +
                           " " + windows_word("--state=" + a.state) + " " +
                           windows_word("--logs=" + a.logs);
  const char* trigger = a.system ? "BootTrigger" : "LogonTrigger";
  std::string& t = p.text;
  t = "<?xml version=\"1.0\" encoding=\"UTF-16\"?>\n"
      "<Task version=\"1.3\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\n"
      "  <RegistrationInfo>\n    <Description>" +
      xml(a.title + ": " + a.name) + "</Description>\n  </RegistrationInfo>\n  <Triggers>\n    <" +
      trigger + ">\n      <Enabled>true</Enabled>\n" +
      (a.system ? "" : "      <UserId>" + xml(a.user) + "</UserId>\n") + "    </" + trigger +
      ">\n  </Triggers>\n  <Principals>\n    <Principal id=\"Author\">\n      <UserId>" +
      xml(a.user) + "</UserId>\n      <LogonType>" + (a.system ? "S4U" : "InteractiveToken") +
      "</LogonType>\n      <RunLevel>LeastPrivilege</RunLevel>\n    </Principal>\n"
      "  </Principals>\n  <Settings>\n"
      "    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\n"
      "    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>\n"
      "    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\n"
      "    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>\n    <Priority>5</Priority>\n"
      "  </Settings>\n  <Actions Context=\"Author\">\n    <Exec>\n"
      // A console program run by a task opens a window of its own; this host gives it none.
      "      <Command>conhost.exe</Command>\n      <Arguments>" +
      xml(runs) + "</Arguments>\n      <WorkingDirectory>" + xml(a.folder) +
      "</WorkingDirectory>\n    </Exec>\n  </Actions>\n</Task>\n";
  p.start = {{"schtasks", "/run", "/tn", p.id}};
  p.add = {{"schtasks", "/create", "/tn", p.id, "/xml", p.staged, "/f"}, p.start[0]};
  // The program is ended first (service.cpp), so what is left to end is a runner between tries.
  p.stop = {{"schtasks", "/end", "/tn", p.id}};
  p.restart = {p.stop[0], p.start[0]};
  p.remove = {{"schtasks", "/delete", "/tn", p.id, "/f"}};
}

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

bool secret_name(std::string_view name) {
  const std::string n = lower(name);
  if (n.ends_with("rate")) return false;  // how often one may be tried
  for (const char* part : {"password", "passwd", "secret", "token"})
    if (n.find(part) != n.npos) return true;
  return false;
}

}  // namespace

ServiceOs this_service_os() {
#ifdef _WIN32
  return ServiceOs::tasks;
#elif defined(__APPLE__)
  return ServiceOs::launchd;
#else
  return ServiceOs::systemd;
#endif
}

bool service_name(std::string_view name) {
  return !name.empty() && name.size() <= 40 && name[0] != '-' &&
         std::ranges::all_of(name, [](char c) {
           return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
         });
}

ServicePlan service_plan(const ServiceAsk& ask, ServiceOs os) {
  ServicePlan p;
  p.id = ask.cli + "-" + ask.name;
  switch (os) {
    case ServiceOs::systemd:
      systemd(ask, p);
      break;
    case ServiceOs::launchd:
      launchd(ask, p);
      break;
    case ServiceOs::tasks:
      tasks(ask, p);
      break;
  }
  return p;
}

long service_pid(std::string_view printed, ServiceOs os) {
  const std::string_view key = os == ServiceOs::systemd ? "MainPID=" : "\tpid = ";
  const size_t at = printed.find(key);
  if (at == printed.npos) return 0;
  return std::atol(std::string(printed.substr(at + key.size(), 20)).c_str());
}

std::string secret_word(const std::vector<std::string>& args) {
  for (const std::string& a : args) {
    const size_t eq = a.find('=');
    if (a.starts_with("--") && secret_name(a.substr(0, eq))) return a.substr(0, eq);
    const size_t scheme = a.find("://");
    if (scheme != a.npos) {
      const std::string host = a.substr(scheme + 3, a.find('/', scheme + 3) - scheme - 3);
      if (host.find('@') != host.npos && host.find(':') < host.find('@')) return "the address";
    }
  }
  // The console's lines: a setting's name follows `+` or a word that sets one.
  std::string last;
  for (const std::string& a : args) {
    for (size_t at = 0; at < a.size();) {
      const size_t from = a.find_first_not_of(" \t;\"", at);
      if (from == a.npos) break;
      const size_t to = std::min(a.find_first_of(" \t;\"", from), a.size());
      const std::string word = a.substr(from, to - from);
      const bool named = word[0] == '+' || last == "set" || last == "seta" || last == "sets" ||
                         last == "setu" || a.find(';', at) < from;
      if (named && secret_name(word)) return word[0] == '+' ? word.substr(1) : word;
      last = lower(word[0] == '+' ? word.substr(1) : word);
      at = to;
    }
  }
  return "";
}

std::string utf16_file(std::string_view text) {
  std::string out = "\xff\xfe";
  const auto put = [&](uint32_t unit) {
    out += static_cast<char>(unit & 0xff);
    out += static_cast<char>(unit >> 8);
  };
  for (size_t i = 0; i < text.size();) {
    const auto b = static_cast<unsigned char>(text[i]);
    const size_t n = b < 0x80 ? 1 : b < 0xe0 ? 2 : b < 0xf0 ? 3 : 4;
    uint32_t c = n == 1 ? b : b & (0xffu >> (n + 1));
    for (size_t k = 1; k < n && i + k < text.size(); k++)
      c = c << 6 | (static_cast<unsigned char>(text[i + k]) & 0x3fu);
    i += n;
    if (c < 0x10000) {
      put(c);
    } else {
      put(0xd800 + ((c - 0x10000) >> 10));
      put(0xdc00 + ((c - 0x10000) & 0x3ff));
    }
  }
  return out;
}

}  // namespace ge::gamecli
